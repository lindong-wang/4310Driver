# -*- coding: utf-8 -*-
"""
FOC 数学/环路离线验证（不依赖硬件）—— 出图脚本
"""
import os
import numpy as np
from PIL import Image, ImageDraw, ImageFont

OUT = r"D:\BLDC+Cube\4310JOINTDriver\tools\out"
os.makedirs(OUT, exist_ok=True)

DUTY_MAX = 0.92
SQRT3_2 = 0.86602540


def svpwm_alphabeta(alpha, beta):
    u = alpha
    v = -0.5 * alpha + SQRT3_2 * beta
    w = -0.5 * alpha - SQRT3_2 * beta
    vmax, vmin = max(u, v, w), min(u, v, w)
    off = -0.5 * (vmax + vmin)
    u, v, w = u + off, v + off, w + off
    span = vmax - vmin
    if span > 2.0 * (DUTY_MAX - 0.5):
        k = 2.0 * (DUTY_MAX - 0.5) / span
        u, v, w = u * k, v * k, w * k
    return 0.5 + u, 0.5 + v, 0.5 + w


def run_current_loop(R, L, iq_ref, vbus=24.0, bw=600.0, dt=50e-6, T=0.012, i_max=3.0):
    wc = 2 * np.pi * bw
    kp, ki = wc * L, wc * R
    vlim = 0.57735027 * vbus * DUTY_MAX
    integ, i = 0.0, 0.0
    out = []
    for _ in range(int(T / dt)):
        err = iq_ref - i
        p = kp * err
        u = p + integ
        if not ((u >= vlim and err > 0) or (u <= -vlim and err < 0)):
            integ = max(-vlim, min(vlim, integ + ki * err * dt))
        v = max(-vlim, min(vlim, p + integ))
        i += (v - R * i) / L * dt
        out.append((i, v))
    return np.arange(len(out)) * dt, np.array([o[0] for o in out]), np.array([o[1] for o in out])


# ---------- 字体 ----------
font = None
for f in (r"C:\Windows\Fonts\msyh.ttc", r"C:\Windows\Fonts\msyhl.ttc", r"C:\Windows\Fonts\simhei.ttf"):
    if os.path.exists(f):
        try:
            font = ImageFont.truetype(f, 15)
            break
        except Exception:
            pass
if font is None:
    font = ImageFont.load_default()

W, H = 1100, 780
img = Image.new("RGB", (W, H), "white")
dr = ImageDraw.Draw(img)
colors = [(200, 40, 40), (30, 90, 200), (20, 140, 60)]


def T(x, y, s, fill=(0, 0, 0)):
    dr.text((x, y), s, font=font, fill=fill)


def axes(box, title, xlabel, ylabel):
    x0, y0, x1, y1 = box
    dr.rectangle([x0, y0, x1, y1], outline=(60, 60, 60))
    T(x0, y0 - 24, title)
    tw = dr.textlength(xlabel, font=font)
    T((x0 + x1 - tw) / 2, y1 + 24, xlabel)
    T(x0 - 55, y0 - 24, ylabel)


# ---------- 上：三相占空比 ----------
box = (95, 55, 1050, 330)
axes(box, "SVPWM 三相占空比（|V|=0.40 pu，一个电周期，可见马鞍波）", "电角度 (deg)", "占空比")
th = np.linspace(0, 2 * np.pi, 361)
dd = np.array([svpwm_alphabeta(0.40 * np.cos(t), 0.40 * np.sin(t)) for t in th])
for g in np.arange(0, 1.001, 0.2):
    y = box[3] - g * (box[3] - box[1])
    dr.line([box[0], y, box[2], y], fill=(235, 235, 235))
    s = f"{g:.1f}"
    T(box[0] - 42, y - 8, s)
for j in range(3):
    pts = [(box[0] + k / 360 * (box[2] - box[0]), box[3] - dd[k, j] * (box[3] - box[1]))
           for k in range(361)]
    dr.line(pts, fill=colors[j], width=2)
for j, name in enumerate("UVW"):
    T(box[2] - 120 + j * 32, box[1] + 6, name, colors[j])
for k in range(0, 361, 60):
    x = box[0] + k / 360 * (box[2] - box[0])
    dr.line([x, box[3], x, box[3] + 4], fill=(60, 60, 60))
    s = str(k)
    T(x - dr.textlength(s, font=font) / 2, box[3] + 6, s)

# ---------- 下：电流阶跃 ----------
box2 = (95, 430, 1050, 700)
axes(box2, "电流环阶跃响应 iq: 0 -> 0.5 A（20 kHz，电压限幅 12.75 V）", "时间 (ms)", "iq (A)")
tmax, ymax = 12.0, 0.8
cases = [("默认 10Ω/10mH", 10.0, 0.010), ("低阻 1Ω/1mH", 1.0, 0.001), ("大电感 5Ω/30mH", 5.0, 0.030)]
for (name, R, L), col in zip(cases, colors):
    t, i, v = run_current_loop(R, L, 0.5, T=tmax * 1e-3)
    pts = [(box2[0] + t[k] * 1e3 / tmax * (box2[2] - box2[0]),
            box2[3] - i[k] / ymax * (box2[3] - box2[1])) for k in range(len(t))]
    dr.line(pts, fill=col, width=2)
    T(box2[0] + 15 + 250 * cases.index((name, R, L)), box2[1] + 8, name, col)
for g in np.arange(0, 0.81, 0.2):
    y = box2[3] - g / ymax * (box2[3] - box2[1])
    dr.line([box2[0], y, box2[2], y], fill=(235, 235, 235))
    T(box2[0] - 42, y - 8, f"{g:.1f}")
for k in range(0, 13, 3):
    x = box2[0] + k / tmax * (box2[2] - box2[0])
    dr.line([x, box2[3], x, box2[3] + 4], fill=(60, 60, 60))
    s = str(k)
    T(x - dr.textlength(s, font=font) / 2, box2[3] + 6, s)

path = os.path.join(OUT, "foc_check.png")
img.save(path)
print("saved:", path)
