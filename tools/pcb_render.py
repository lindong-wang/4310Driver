# -*- coding: utf-8 -*-
r"""从 Altium PcbDoc 提取走线/焊盘并绘制俯视图（只读）"""
import struct
import sys
import os
from PIL import Image, ImageDraw, ImageFont


def ole_streams(path):
    d = open(path, "rb").read()
    ss = 1 << struct.unpack_from("<H", d, 30)[0]
    num_fat = struct.unpack_from("<I", d, 44)[0]
    dir_start = struct.unpack_from("<I", d, 48)[0]
    difat = list(struct.unpack_from("<109I", d, 76))[:num_fat]
    fat = []
    for s in difat:
        if s == 0xFFFFFFFF:
            continue
        fat.extend(struct.unpack("<%dI" % (ss // 4), d[(s + 1) * ss:(s + 1) * ss + ss]))

    def chain(s):
        out = []
        while s not in (0xFFFFFFFE, 0xFFFFFFFF) and len(out) < 400000:
            out.append(s)
            s = fat[s] if s < len(fat) else 0xFFFFFFFE
        return out

    def rd(s, size=None):
        b = b"".join(d[(x + 1) * ss:(x + 1) * ss + ss] for x in chain(s))
        return b[:size] if size else b

    dirb = rd(dir_start)
    ents = []
    for i in range(0, len(dirb), 128):
        e = dirb[i:i + 128]
        if len(e) < 128:
            break
        nl = struct.unpack_from("<H", e, 64)[0]
        nm = e[:max(0, nl - 2)].decode("utf-16-le", errors="ignore")
        if nm:
            ents.append((nm, e[66], struct.unpack_from("<I", e, 116)[0], struct.unpack_from("<Q", e, 120)[0]))
    return ents, rd


def records(buf):
    i = 0
    n = len(buf)
    while i + 5 <= n:
        t = buf[i]
        ln = struct.unpack_from("<I", buf, i + 1)[0]
        if ln > 100000 or i + 5 + ln > n:
            break
        yield t, buf[i + 5:i + 5 + ln]
        i += 5 + ln


def parse_tracks(buf):
    out = []
    for t, p in records(buf):
        if len(p) < 30 or t != 0x04:
            continue
        layer = p[0]
        x1, y1, x2, y2 = struct.unpack_from("<4i", p, 13)
        width = struct.unpack_from("<I", p, 29)[0] if len(p) >= 33 else 0
        out.append((layer, x1, y1, x2, y2, width))
    return out


def parse_pads(buf):
    out = []
    for t, p in records(buf):
        if len(p) < 40 or t != 0x02:
            continue
        layer = p[0]
        # 焊盘一般有 x,y 与尺寸，偏移依版本略有差异，做容错
        try:
            x, y = struct.unpack_from("<2i", p, 13)
            w, h = struct.unpack_from("<2i", p, 21)
        except Exception:
            continue
        if abs(w) < 0 or abs(h) < 0:
            continue
        out.append((layer, x, y, w, h))
    return out


def main(pcb, out_png):
    ents, rd = ole_streams(pcb)
    streams = {z: s for nm, t, s, z in ents if nm == "Data"}
    sizes = {}
    for nm, t, s, z in ents:
        if nm == "Data":
            sizes.setdefault(z, s)

    def get(size):
        return rd(sizes[size], size)

    tr = None
    pd = None
    for nm, t, s, z in ents:
        if nm != "Data":
            continue
    # 用已知大小定位
    for nm, t, s, z in ents:
        pass
    # Tracks6=125118, Pads6=193991（若文件变化则需调整）
    import re
    all_data = [(z, s) for nm, t, s, z in ents if nm == "Data"]
    all_data.sort()
    cand_tracks = [s for z, s in all_data if 50000 < z < 400000]
    # 逐个尝试解析 Tracks
    best = None
    for z, s in all_data:
        buf = rd(s, z)
        recs = list(records(buf))
        if recs and recs[0][0] == 0x04:
            best = (z, s, recs)
            break
    if not best:
        print("未找到 Tracks 流")
        return
    z, s, recs = best
    tracks = []
    for t, p in recs:
        if t != 0x04 or len(p) < 30:
            continue
        layer = p[0]
        x1, y1, x2, y2 = struct.unpack_from("<4i", p, 13)
        tracks.append((layer, x1, y1, x2, y2))
    print("tracks:", len(tracks))
    xs = [v for t in tracks for v in (t[1], t[3])]
    ys = [v for t in tracks for v in (t[2], t[4])]
    print("bbox units", min(xs), max(xs), min(ys), max(ys))
    print("size units", max(xs) - min(xs), max(ys) - min(ys))
    # 1 unit = 1e-5 mm 时，尺寸 = (max-min)/100000 mm
    print("若 1unit=1e-5mm: %.1f x %.1f mm" % ((max(xs) - min(xs)) / 1e5, (max(ys) - min(ys)) / 1e5))

    W = 1600
    x0, x1 = min(xs), max(xs)
    y0, y1 = min(ys), max(ys)
    sc = (W - 80) / max(1, (x1 - x0))
    H = int((y1 - y0) * sc) + 80
    img = Image.new("RGB", (W, H), "white")
    dr = ImageDraw.Draw(img)

    def m(x, y):
        return (40 + (x - x0) * sc, H - 40 - (y - y0) * sc)

    col = {1: (200, 40, 40), 32: (30, 90, 200), 33: (140, 140, 140), 34: (170, 170, 170), 2: (220, 140, 60)}
    for layer, ax, ay, bx, by in tracks:
        c = col.get(layer, (200, 200, 200))
        dr.line([m(ax, ay), m(bx, by)], fill=c, width=1)
    try:
        font = ImageFont.truetype(r"C:\Windows\Fonts\msyh.ttc", 13)
    except Exception:
        font = ImageFont.load_default()
    dr.text((10, 10), "layers: red=Top  blue=Bottom  grey=Overlay", fill=(0, 0, 0), font=font)
    img.save(out_png)
    print("saved", out_png, img.size)


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
