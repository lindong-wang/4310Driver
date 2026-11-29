# -*- coding: utf-8 -*-
r"""
8 通道数据出图: iA,iB,iC,id,iq (mA), du,dv,dw (‰)

用法: python tools\plot8.py <csv> <out.png> [标题]
"""
import sys
import os
import numpy as np
from PIL import Image, ImageDraw, ImageFont

IN = sys.argv[1]
OUT = sys.argv[2]
TITLE = sys.argv[3] if len(sys.argv) > 3 else ""

rows = []
for line in open(IN, encoding="ascii", errors="ignore"):
    line = line.strip()
    if not line or line[0] not in "-0123456789":
        continue
    try:
        v = [int(x) for x in line.split(",")]
        if len(v) >= 8:
            rows.append(v[:8])
    except ValueError:
        pass

a = np.array(rows, dtype=float)
fs = 1000.0
t = np.arange(len(a)) / fs

font = None
for f in (r"C:\Windows\Fonts\msyh.ttc", r"C:\Windows\Fonts\simhei.ttf"):
    if os.path.exists(f):
        try:
            font = ImageFont.truetype(f, 15)
            break
        except Exception:
            pass
if font is None:
    font = ImageFont.load_default()

W, H = 1200, 1020
img = Image.new("RGB", (W, H), "white")
dr = ImageDraw.Draw(img)


def T(x, y, s, c=(0, 0, 0)):
    dr.text((x, y), s, font=font, fill=c)


def panel(box, title, series, ylabel, t0=0.0, t1=None, ylim=None):
    x0, y0, x1, y1 = box
    dr.rectangle([x0, y0, x1, y1], outline=(70, 70, 70))
    T(x0, y0 - 26, title)
    T(x0 - 58, y0 - 26, ylabel)
    n0, n1 = int(t0 * fs), (len(a) if t1 is None else int(t1 * fs))
    if ylim is None:
        m = max(np.abs(s[n0:n1]).max() for _, s in series) * 1.15 + 1e-6
        lo, hi = -m, m
    else:
        lo, hi = ylim
    for g in np.linspace(lo, hi, 5):
        y = y1 - (g - lo) / (hi - lo) * (y1 - y0)
        dr.line([x0, y, x1, y], fill=(235, 235, 235))
        T(x0 - 54, y - 8, "%.2f" % g)
    for (name, s), c in zip(series, COL):
        pts = [(x0 + (t[i] - t0) / ((t1 or t[-1]) - t0) * (x1 - x0),
                y1 - (s[i] - lo) / (hi - lo) * (y1 - y0)) for i in range(n0, n1)]
        if len(pts) > 1:
            dr.line(pts, fill=c, width=2)
    for j, (name, _) in enumerate(series):
        T(x0 + 12 + j * 62, y0 + 8, name, COL[j])


COL = [(210, 40, 40), (30, 90, 210), (20, 150, 60), (150, 60, 170), (200, 130, 0)]

ia, ib, ic = a[:, 0], a[:, 1], a[:, 2]
id_, iq = a[:, 3], a[:, 4]
du, dv, dw = a[:, 5], a[:, 6], a[:, 7]

if TITLE:
    T(20, 12, TITLE)

panel((110, 60, 1150, 320), "三相电流 iA / iB / iC", [("iA", ia), ("iB", ib), ("iC", ic)], "mA")
panel((110, 400, 1150, 600), "id / iq（Park 变换后）", [("id", id_), ("iq", iq)], "mA")
panel((110, 680, 1150, 900), "SVPWM 三相占空比（马鞍波）", [("du", du), ("dv", dv), ("dw", dw)],
      "‰", ylim=(0, 1000))

img.save(OUT)
print("saved", OUT, " 样本", len(a))

seg = a[:int(0.4 * fs)]
print("iA RMS %.0f mA  iB RMS %.0f mA  iC RMS %.0f mA" % (
    np.sqrt((ia ** 2).mean()), np.sqrt((ib ** 2).mean()), np.sqrt((ic ** 2).mean())))
print("id 均值 %.0f mA  iq 均值 %.0f mA" % (id_.mean(), iq.mean()))
print("du 范围 %d~%d   dv %d~%d   dw %d~%d" % (
    du.min(), du.max(), dv.min(), dv.max(), dw.min(), dw.max()))
