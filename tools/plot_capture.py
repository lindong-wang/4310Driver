# -*- coding: utf-8 -*-
r"""
把串口抓到的波形（每行 iA,iB,iC,iq，单位 mA）画成图并做基本分析。

用法:  python tools\plot_capture.py  tools\out\capture.csv
"""
import os
import sys
import numpy as np
from PIL import Image, ImageDraw, ImageFont

IN = sys.argv[1] if len(sys.argv) > 1 else r"tools\out\capture.csv"
OUT = os.path.join(os.path.dirname(IN), "capture.png")

rows = []
with open(IN, "r", errors="ignore") as f:
    for line in f:
        line = line.strip()
        if not line or line[0] not in "-0123456789":
            continue
        try:
            v = [int(x) for x in line.split(",")]
            if len(v) >= 4:
                rows.append(v[:4])
        except ValueError:
            continue

a = np.array(rows, dtype=float) / 1000.0        # -> A
if len(a) < 10:
    print("样本太少:", len(a))
    sys.exit(1)

ia, ib, ic, iq = a[:, 0], a[:, 1], a[:, 2], a[:, 3]
fs = 2000.0                                      # 固件固定 2kHz 抽样
t = np.arange(len(a)) / fs
sum_i = ia + ib + ic

print(f"样本 {len(a)} 点, 时长 {t[-1]*1000:.0f} ms")
for name, x in (("iA", ia), ("iB", ib), ("iC", ic), ("iq", iq)):
    print(f"  {name}: 峰值 {np.abs(x).max():6.3f} A  RMS {np.sqrt((x**2).mean()):6.3f} A  "
          f"直流 {x.mean():+6.3f} A")
print(f"  iA+iB+iC: 峰值 {np.abs(sum_i).max():.3f} A, RMS {np.sqrt((sum_i**2).mean()):.3f} A "
      f"(应远小于单相幅值)")


def main_phase(x):
    if np.abs(x).max() < 1e-4:
        return None
    X = np.fft.rfft(x - x.mean())
    k = np.argmax(np.abs(X[1:])) + 1
    return np.angle(X[k]), k * fs / len(x)


pa, pb, pc = main_phase(ia), main_phase(ib), main_phase(ic)
if pa and pb and pc:
    def d(x, y):
        return np.degrees((x - y + np.pi) % (2 * np.pi) - np.pi)

    print(f"  主频 {pa[1]:.1f} Hz, 相位(相对 iA): iB {d(pb[0], pa[0]):+.1f} deg, "
          f"iC {d(pc[0], pa[0]):+.1f} deg  (理想 -120 / +120)")

font = None
for fpath in (r"C:\Windows\Fonts\msyh.ttc", r"C:\Windows\Fonts\simhei.ttf"):
    if os.path.exists(fpath):
        try:
            font = ImageFont.truetype(fpath, 15)
            break
        except Exception:
            pass
if font is None:
    font = ImageFont.load_default()

W, H = 1100, 780
img = Image.new("RGB", (W, H), "white")
dr = ImageDraw.Draw(img)
colors = [(200, 40, 40), (30, 90, 200), (20, 140, 60), (140, 60, 160)]


def T(x, y, s, fill=(0, 0, 0)):
    dr.text((x, y), s, font=font, fill=fill)


def panel(box, title, ylabel, series):
    x0, y0, x1, y1 = box
    dr.rectangle([x0, y0, x1, y1], outline=(60, 60, 60))
    T(x0, y0 - 24, title)
    T(x0 - 52, y0 - 24, ylabel)
    ymax = max(np.abs(s).max() for _, s in series) * 1.15 + 1e-6
    ymin = -ymax
    for g in np.linspace(ymin, ymax, 5):
        y = y1 - (g - ymin) / (ymax - ymin) * (y1 - y0)
        dr.line([x0, y, x1, y], fill=(235, 235, 235))
        T(x0 - 46, y - 8, f"{g:+.2f}")
    for (name, s), col in zip(series, colors):
        n = len(s)
        step = max(1, n // 2000)
        pts = [(x0 + i / (n - 1) * (x1 - x0),
                y1 - (s[i] - ymin) / (ymax - ymin) * (y1 - y0)) for i in range(0, n, step)]
        dr.line(pts, fill=col, width=2)
    for j, (name, _) in enumerate(series):
        T(x0 + 8 + j * 46, y0 + 6, name, colors[j])


panel((95, 55, 1050, 330), "三相电流（串口原始数据，2 kHz 抽样）", "A",
      [("iA", ia), ("iB", ib), ("iC", ic)])
panel((95, 430, 1050, 700), "iA+iB+iC 与 iq", "A",
      [("sum", sum_i), ("iq", iq)])

img.save(OUT)
print("图已保存:", OUT)