# -*- coding: utf-8 -*-
r"""在副本 SchDoc 中追加 6 颗去耦电容（VIN-GND）+ 网络标签"""
import sys
import os

sys.path.insert(0, r"tools")
from adpatch import OLE, parse_records, kv_get, kv_set, shift_coords, gen_uid
import struct

SRC = sys.argv[1] if len(sys.argv) > 1 else r"D:\ADproj\FOC_Driver - 副本\FOC.SchDoc"
DST = sys.argv[2] if len(sys.argv) > 2 else SRC

# 源元件：C4（电容符号），seq 索引
BASE_SEQ = 178
# 放置位置（Altium 1/100 inch 单位）
PLACE = [
    ("C60", "10uF",  1380, 200),
    ("C61", "100nF", 1480, 200),
    ("C62", "10uF",  1380, 290),
    ("C63", "100nF", 1480, 290),
    ("C64", "10uF",  1380, 380),
    ("C65", "100nF", 1480, 380),
]
NET_TOP = b"VIN"
NET_BOT = b"GND"

ole = OLE(SRC)
e = ole.entry("FileHeader")
stream = ole.read(e["start"], e["size"])
recs = parse_records(stream)
print("原记录数", len(recs))

# 元件块
end = BASE_SEQ + 1
while end < len(recs) and kv_get(recs[end][2], b"RECORD") != b"1":
    end += 1
block = [recs[i][2] for i in range(BASE_SEQ, end)]
print("克隆块长度", len(block), "块结束 seq", end)

src_x = int(kv_get(block[0], b"Location.X"))
src_y = int(kv_get(block[0], b"Location.Y"))

# 网络标签模板（找一个 Text=VIN 的）
nl_tpl = None
for i, (off, ln, txt) in enumerate(recs):
    if kv_get(txt, b"RECORD") == b"25" and kv_get(txt, b"Text") == b"VIN":
        nl_tpl = txt
        break
print("网络标签模板", "OK" if nl_tpl else "未找到")

next_idx = len(recs) - 1          # Altium 计数不含 HEADER
extra = b""
sheet_idx = 9100

for des, val, px, py in PLACE:
    dx, dy = px - src_x, py - src_y
    base_alt = BASE_SEQ - 1
    remap = {base_alt + k: next_idx + k for k in range(len(block))}
    n_ok = 0
    pin_hots = []
    for k, txt in enumerate(block):
        new = txt
        own = kv_get(new, b"OwnerIndex")
        if own is not None and own.isdigit() and int(own) in remap:
            new = kv_set(new, b"OwnerIndex", str(remap[int(own)]).encode())
        new = shift_coords(new, dx, dy)
        if kv_get(new, b"UniqueID") is not None:
            new = kv_set(new, b"UniqueID", gen_uid())
        if kv_get(new, b"IndexInSheet") is not None:
            sheet_idx += 1
            new = kv_set(new, b"IndexInSheet", str(sheet_idx).encode())
        rt = kv_get(new, b"RECORD")
        if rt == b"34":
            new = kv_set(new, b"Text", des.encode())
        if rt == b"41" and kv_get(new, b"Name") == b"Comment":
            new = kv_set(new, b"Text", val.encode())
        # 收集引脚热端
        if rt == b"2":
            lx = int(kv_get(new, b"Location.X")); ly = int(kv_get(new, b"Location.Y"))
            pl = int(kv_get(new, b"PinLength") or 0)
            rot = int(kv_get(new, b"PinConglomerate") or 0) & 3
            ddx, ddy = [(1, 0), (0, 1), (-1, 0), (0, -1)][rot]
            pin_hots.append((lx + ddx * pl, ly + ddy * pl, int(kv_get(new, b"Designator") or 0)))
        extra += struct.pack("<I", len(new) + 1) + new + b"\x00"
        n_ok += 1
    next_idx += len(block)

    # 两个网络标签
    for (hx, hy, pd), net in zip(sorted(pin_hots, key=lambda t: t[1], reverse=True), (NET_TOP, NET_BOT)):
        nl = nl_tpl
        nl = kv_set(nl, b"Text", net)
        nl = kv_set(nl, b"Location.X", str(hx).encode())
        nl = kv_set(nl, b"Location.Y", str(hy).encode())
        nl = kv_set(nl, b"UniqueID", gen_uid())
        if kv_get(nl, b"IndexInSheet") is not None:
            sheet_idx += 1
            nl = kv_set(nl, b"IndexInSheet", str(sheet_idx).encode())
        extra += struct.pack("<I", len(nl) + 1) + nl + b"\x00"
        next_idx += 1
    print(f"  {des} {val} @ ({px},{py}) 引脚 {[ (h[0],h[1]) for h in pin_hots ]}")

print("追加字节", len(extra))
ole.append_to_stream(e, extra)
ole.save(DST)
print("已写入", DST)
