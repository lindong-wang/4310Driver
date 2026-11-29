# -*- coding: utf-8 -*-
r"""
在 Altium SchDoc 副本中追加元件（电容/电阻）+ 网络标签。
做法：克隆已有元件的完整记录块 -> 改标号/值/坐标 -> 追加到 FileHeader 流末尾，
      再在 OLE 文件尾部追加扇区并重链接 FAT。原文件已备份。
"""
import os
import random
import struct
import sys

SS = 512
ENDCHAIN = 0xFFFFFFFE
FREESECT = 0xFFFFFFFF


def u32(b, o):
    return struct.unpack_from("<I", b, o)[0]


class OLE:
    def __init__(self, path):
        self.path = path
        self.d = bytearray(open(path, "rb").read())
        assert self.d[:8] == b"\xd0\xcf\x11\xe0\xa1\xb1\x1a\xe1"
        self.num_fat = u32(self.d, 44)
        self.dir_start = u32(self.d, 48)
        self.difat = list(struct.unpack_from("<109I", self.d, 76))[: self.num_fat]
        self.fat = []
        for s in self.difat:
            if s == FREESECT:
                continue
            blk = self.d[(s + 1) * SS:(s + 1) * SS + SS]
            self.fat.extend(struct.unpack("<%dI" % (SS // 4), blk))

    def chain(self, start):
        out = []
        s = start
        while s not in (ENDCHAIN, FREESECT) and len(out) < 500000:
            out.append(s)
            s = self.fat[s] if s < len(self.fat) else ENDCHAIN
        return out

    def read(self, start, size):
        ch = self.chain(start)
        b = b"".join(bytes(self.d[(x + 1) * SS:(x + 1) * SS + SS]) for x in ch)
        return b[:size]

    def dirent(self):
        ch = self.chain(self.dir_start)
        b = b"".join(bytes(self.d[(x + 1) * SS:(x + 1) * SS + SS]) for x in ch)
        ents = []
        for i in range(0, len(b), 128):
            e = b[i:i + 128]
            if len(e) < 128:
                break
            nl = struct.unpack_from("<H", e, 64)[0]
            nm = e[:max(0, nl - 2)].decode("utf-16-le", errors="ignore")
            ents.append({
                "name": nm, "type": e[66],
                "start": u32(e, 116),
                "size": struct.unpack_from("<Q", e, 120)[0],
                "off": i,
            })
        return ents

    def entry(self, name, typ=2):
        for e in self.dirent():
            if e["name"] == name and e["type"] == typ:
                return e
        return None

    def _ensure_fat(self, need_sector):
        """确保 FAT 覆盖到 need_sector；不够就追加一个 FAT 扇区并登记到 DIFAT"""
        while len(self.fat) <= need_sector:
            new_fat_sector = len(self.d) // SS - 1
            self.d.extend(b"\x00" * SS)
            slot = self.num_fat
            assert slot < 109, "DIFAT 头槽位用尽"
            struct.pack_into("<I", self.d, 76 + 4 * slot, new_fat_sector)
            self.num_fat += 1
            struct.pack_into("<I", self.d, 44, self.num_fat)
            self.difat.append(new_fat_sector)
            self.fat.extend([FREESECT] * (SS // 4))
            self.fat[new_fat_sector] = ENDCHAIN

    def append_to_stream(self, entry, extra: bytes):
        """把 extra 追加到流的末尾，必要时在文件尾部新增扇区"""
        start, size = entry["start"], entry["size"]
        ch = self.chain(start)
        last = ch[-1]
        used = size - (len(ch) - 1) * SS          # 最后一个扇区已用字节
        last_off = (last + 1) * SS
        room = SS - used

        if len(extra) <= room:
            self.d[last_off + used: last_off + used + len(extra)] = extra
            new_size = size + len(extra)
            self._set_size(entry, new_size)
            return new_size

        n = len(extra) - room
        need = (n + SS - 1) // SS
        if len(self.d) % SS:
            self.d.extend(b"\x00" * (SS - len(self.d) % SS))
        first_new = len(self.d) // SS - 1      # 下一个空闲扇区号（sector0 在 offset 512）
        # 追加 need 个扇区
        for i in range(need):
            self.d.extend(b"\x00" * SS)
        self._ensure_fat(first_new + need - 1)
        # 写数据
        self.d[last_off + used: last_off + SS] = extra[:room]
        pos = room
        for i in range(need):
            s = first_new + i
            blk = extra[pos:pos + SS]
            self.d[(s + 1) * SS:(s + 1) * SS + len(blk)] = blk
            pos += SS
        # 重链接
        self.fat[last] = first_new
        for i in range(need):
            s = first_new + i
            self.fat[s] = first_new + i + 1 if i < need - 1 else ENDCHAIN
        self._write_fat()
        self._set_size(entry, size + len(extra))
        return size + len(extra)

    def _write_fat(self):
        per = SS // 4
        for i, s in enumerate(self.difat):
            if s == FREESECT:
                continue
            blk = self.fat[i * per:(i + 1) * per]
            if not blk:
                continue
            blk = blk + [FREESECT] * (per - len(blk))
            struct.pack_into("<%dI" % per, self.d, (s + 1) * SS, *blk)

    def _set_size(self, entry, size):
        off = self.dir_start
        # 目录项在目录链里的绝对偏移
        ch = self.chain(self.dir_start)
        idx = entry["off"] // SS
        sec = ch[idx]
        o = (sec + 1) * SS + (entry["off"] % SS) + 120
        struct.pack_into("<Q", self.d, o, size)

    def save(self, path):
        open(path, "wb").write(self.d)


# ---------------- SchDoc 记录层 ----------------
def parse_records(stream: bytes):
    """返回 [(text, len_prefix_offset)]；记录格式 [u32 len][text][\\0]"""
    out = []
    i = 0
    n = len(stream)
    while i + 4 <= n:
        ln = u32(stream, i)
        if ln == 0 or ln > 65536 or i + 4 + ln > n:
            break
        txt = stream[i + 4:i + 4 + ln - 1]      # 去掉结尾 \0
        out.append((i, ln, txt))
        i += 4 + ln
    return out


def kv_split(txt: bytes):
    parts = txt.split(b"|")
    return parts


def kv_get(txt: bytes, key: bytes):
    for p in txt.split(b"|"):
        if p.startswith(key + b"="):
            return p[len(key) + 1:]
    return None


def kv_set(txt: bytes, key: bytes, val: bytes):
    parts = txt.split(b"|")
    for i, p in enumerate(parts):
        if p.startswith(key + b"="):
            parts[i] = key + b"=" + val
            return b"|".join(parts)
    return txt


def gen_uid():
    return "".join(random.choice("ABCDEFGHIJKLMNOPQRSTUVWXYZ") for _ in range(8)).encode()


def shift_coords(txt: bytes, dx: int, dy: int):
    parts = txt.split(b"|")
    out = []
    for p in parts:
        if b"=" not in p:
            out.append(p)
            continue
        k, v = p.split(b"=", 1)
        ks = k.decode("latin-1")
        try:
            iv = int(v)
        except ValueError:
            out.append(p)
            continue
        if ks.endswith(".X") or (len(ks) > 1 and ks[0] == "X" and ks[1:].isdigit()):
            out.append(k + b"=" + str(iv + dx).encode())
        elif ks.endswith(".Y") or (len(ks) > 1 and ks[0] == "Y" and ks[1:].isdigit()):
            out.append(k + b"=" + str(iv + dy).encode())
        else:
            out.append(p)
    return b"|".join(out)


def main(src, dst, src_idx, parts, nl_idx):
    ole = OLE(src)
    e = ole.entry("FileHeader")
    stream = ole.read(e["start"], e["size"])
    recs = parse_records(stream)
    print("记录数", len(recs), "流大小", len(stream))

    # 源元件块：从 src_idx 到下一个 RECORD=1
    base = src_idx
    end = base + 1
    while end < len(recs):
        if kv_get(recs[end][2], b"RECORD") == b"1":
            break
        end += 1
    block = [recs[i][2] for i in range(base, end)]
    print("克隆块记录数", len(block))

    nl_rec = recs[nl_idx][2]

    extra = b""
    idx = len(recs)
    for (designator, value, dx, dy, net1, net2) in parts:
        remap = {base + k: idx + k for k in range(len(block))}
        for k, txt in enumerate(block):
            new = txt
            # owner 重映射
            own = kv_get(new, b"OwnerIndex")
            if own is not None and own.isdigit():
                o = int(own)
                if o in remap:
                    new = kv_set(new, b"OwnerIndex", str(remap[o]).encode())
            new = shift_coords(new, dx, dy)
            if kv_get(new, b"UniqueID") is not None:
                new = kv_set(new, b"UniqueID", gen_uid())
            rt = kv_get(new, b"RECORD")
            if rt == b"34":                                    # designator
                new = kv_set(new, b"Text", designator.encode())
            if rt == b"41" and kv_get(new, b"Name") == b"Comment":
                new = kv_set(new, b"Text", value.encode())
            extra += struct.pack("<I", len(new) + 1) + new + b"\x00"

        # 两个网络标签：放在两个引脚的热端
        # 引脚热端 = Location + PinLength（本项目元件引脚朝右/左，此处按旋转 0 处理）
        pin_locs = []
        for k, txt in enumerate(block):
            if kv_get(txt, b"RECORD") == b"2":
                lx = int(kv_get(txt, b"Location.X") or 0) + dx
                ly = int(kv_get(txt, b"Location.Y") or 0) + dy
                pl = int(kv_get(txt, b"PinLength") or 0)
                pin_locs.append((lx + pl, ly))
        for (px, py), net in zip(pin_locs, (net1, net2)):
            nl = nl_rec
            nl = kv_set(nl, b"Text", net.encode())
            nl = kv_set(nl, b"Location.X", str(px).encode())
            nl = kv_set(nl, b"Location.Y", str(py).encode())
            if kv_get(nl, b"UniqueID") is not None:
                nl = kv_set(nl, b"UniqueID", gen_uid())
            if kv_get(nl, b"IndexInSheet") is not None:
                idx += 1
                nl = kv_set(nl, b"IndexInSheet", str(9000 + idx).encode())
            extra += struct.pack("<I", len(nl) + 1) + nl + b"\x00"
        print("  +", designator, value, "->", net1, "/", net2, "at", dx, dy)
        idx += len(block)

    ole.append_to_stream(e, extra)
    ole.save(dst)
    print("追加字节", len(extra), "->", dst)


if __name__ == "__main__":
    pass
