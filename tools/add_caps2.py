# -*- coding: utf-8 -*-
r"""在副本 SchDoc 中追加 6 颗去耦电容（VIN/GND）+ 电源端口"""
import struct
import sys

sys.path.insert(0, r"tools")
from adpatch import OLE, parse_records, kv_get, kv_set, shift_coords, gen_uid

SRC = sys.argv[1] if len(sys.argv) > 1 else r"D:\ADproj\FOC_Driver - 副本\FOC.SchDoc"
DST = sys.argv[2] if len(sys.argv) > 2 else SRC

BASE_SEQ = 178          # C4 组件记录（顺序索引）
PLACE = [
    ("C60", "10uF",  1420, 700),
    ("C61", "100nF", 1520, 700),
    ("C62", "10uF",  1420, 760),
    ("C63", "100nF", 1520, 760),
    ("C64", "10uF",  1420, 820),
    ("C65", "100nF", 1520, 820),
]

ole = OLE(SRC)
e = ole.entry("FileHeader")
stream = ole.read(e["start"], e["size"])
recs = parse_records(stream)
print("原记录数", len(recs))

end = BASE_SEQ + 1
while end < len(recs) and kv_get(recs[end][2], b"RECORD") != b"1":
    end += 1

comp_alt = BASE_SEQ - 1
kept = []
for i in range(BASE_SEQ, end):
    txt = recs[i][2]
    rt = kv_get(txt, b"RECORD")
    own = kv_get(txt, b"OwnerIndex")
    if rt == b"1":
        kept.append((i - 1, txt))
        continue
    if own is not None and own.isdigit():
        o = int(own)
        if o == comp_alt or any(o == a for a, _ in kept):
            kept.append((i - 1, txt))
            continue
print("保留记录", len(kept), "/ 块", end - BASE_SEQ)

comp_rec = kept[0][1]
src_x = int(kv_get(comp_rec, b"Location.X"))
src_y = int(kv_get(comp_rec, b"Location.Y"))

port_tpl = None
for i, (off, ln, txt) in enumerate(recs):
    if kv_get(txt, b"RECORD") == b"17" and kv_get(txt, b"Text") == b"VIN":
        port_tpl = txt
        break
assert port_tpl is not None, "未找到 VIN 电源端口模板"

next_idx = len(recs) - 1
extra = b""
sheet_idx = 9100

for des, val, px, py in PLACE:
    dx, dy = px - src_x, py - src_y
    remap = {old: next_idx + k for k, (old, _) in enumerate(kept)}
    hots = []
    for old, txt in kept:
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
        if rt == b"2":
            lx = int(kv_get(new, b"Location.X"))
            ly = int(kv_get(new, b"Location.Y"))
            pl = int(kv_get(new, b"PinLength") or 0)
            rot = int(kv_get(new, b"PinConglomerate") or 0) & 3
            ddx, ddy = [(1, 0), (0, 1), (-1, 0), (0, -1)][rot]
            hots.append((lx + ddx * pl, ly + ddy * pl))
        extra += struct.pack("<I", len(new) + 1) + new + b"\x00"
    next_idx += len(kept)

    hots.sort(key=lambda t: t[1], reverse=True)
    for (hx, hy), net in zip(hots, (b"VIN", b"GND")):
        nl = port_tpl
        nl = kv_set(nl, b"Text", net)
        nl = kv_set(nl, b"Location.X", str(hx).encode())
        nl = kv_set(nl, b"Location.Y", str(hy).encode())
        nl = kv_set(nl, b"UniqueID", gen_uid())
        if kv_get(nl, b"IndexInSheet") is not None:
            sheet_idx += 1
            nl = kv_set(nl, b"IndexInSheet", str(sheet_idx).encode())
        extra += struct.pack("<I", len(nl) + 1) + nl + b"\x00"
        next_idx += 1
    print("  %s %s @ (%d,%d) 热端 %s" % (des, val, px, py, hots))

print("追加字节", len(extra))
ole.append_to_stream(e, extra)
ole.save(DST)
print("已写入", DST)
