# -*- coding: utf-8 -*-
r"""Altium PcbDoc 俯视图：走线 + 元件标号（只读解析）"""
import re
import struct
import sys
from PIL import Image, ImageDraw, ImageFont


def ole(path):
    d = open(path, "rb").read()
    ss = 1 << struct.unpack_from("<H", d, 30)[0]
    nf = struct.unpack_from("<I", d, 44)[0]
    di = struct.unpack_from("<I", d, 48)[0]
    difat = list(struct.unpack_from("<109I", d, 76))[:nf]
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

    dirb = rd(di)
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
    i, n = 0, len(buf)
    while i + 5 <= n:
        t = buf[i]
        ln = struct.unpack_from("<I", buf, i + 1)[0]
        if ln > 200000 or i + 5 + ln > n:
            break
        yield t, buf[i + 5:i + 5 + ln]
        i += 5 + ln


def main(pcb, out_png):
    ents, rd = ole(pcb)
    datas = [(z, s) for nm, t, s, z in ents if nm == "Data"]

    tracks, texts = [], []
    for z, s in datas:
        buf = rd(s, z)
        recs = list(records(buf))
        if not recs:
            continue
        t0 = recs[0][0]
        if t0 == 0x04:      # Tracks6
            for t, p in recs:
                if t != 0x04 or len(p) < 30:
                    continue
                layer = p[0]
                x1, y1, x2, y2 = struct.unpack_from("<4i", p, 13)
                tracks.append((layer, x1, y1, x2, y2))
        elif t0 == 0x05:    # Texts6
            for t, p in recs:
                if t != 0x05 or len(p) < 21:
                    continue
                layer = p[0]
                x, y = struct.unpack_from("<2i", p, 13)
                m = re.search(rb"[ -~]{2,42}", p[21:])
                if not m:
                    continue
                txt = m.group(0).decode("latin-1")
                texts.append((layer, x, y, txt))

    print("tracks", len(tracks), "texts", len(texts))
    xs = [v for t in tracks for v in (t[1], t[3])]
    ys = [v for t in tracks for v in (t[2], t[4])]
    x0, x1, y0, y1 = min(xs), max(xs), min(ys), max(ys)
    W = 2000
    sc = (W - 60) / max(1, (x1 - x0))
    H = int((y1 - y0) * sc) + 60
    img = Image.new("RGB", (W, H), "white")
    dr = ImageDraw.Draw(img)

    def m(x, y):
        return (30 + (x - x0) * sc, H - 30 - (y - y0) * sc)

    col = {1: (215, 60, 60), 32: (40, 90, 200), 33: (150, 150, 150), 34: (180, 180, 180)}
    for layer, ax, ay, bx, by in sorted(tracks, key=lambda t: t[0] in (1, 32)):
        c = col.get(layer, (205, 205, 205))
        dr.line([m(ax, ay), m(bx, by)], fill=c, width=1)
    try:
        font = ImageFont.truetype(r"C:\Windows\Fonts\msyh.ttc", 14)
    except Exception:
        font = ImageFont.load_default()
    for layer, x, y, txt in texts:
        if layer not in (33, 34):
            continue
        dr.text(m(x, y), txt, fill=(0, 0, 0), font=font)
    mm = (x1 - x0) / 1e5
    dr.text((8, 8), "red=TopLayer  blue=BottomLayer  black=TopOverlay text", fill=(0, 0, 0), font=font)
    img.save(out_png)
    print("saved", out_png, img.size, "  若1unit=1e-5mm -> %.1f mm 宽" % mm)


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
