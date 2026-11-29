# -*- coding: utf-8 -*-
"""
FOC 数学/环路离线验证（不依赖硬件）

把 MotorRun.c / PID.c 里的算法逐行搬到 Python 上跑，验证：
  1) SVPWM 零序注入后，占空比反算出的 alpha/beta 与输入是否一致（增益/方向）
  2) 过调制时段占空比是否守住在 [0, DUTY_MAX]，方向是否保持
  3) 三相电流 -> Clarke -> Park 的角度/符号约定是否正确
  4) 用 FOC_Init 里同一套 Kp/Ki 跑电流环阶跃，看超调/上升时间/是否发散
"""
import numpy as np
from PIL import Image, ImageDraw

OUT = r"D:\BLDC+Cube\4310JOINTDriver\tools\out"
import os
os.makedirs(OUT, exist_ok=True)

DUTY_MAX = 0.92
SQRT3_2 = 0.86602540
INV_SQRT3 = 0.57735027


def svpwm_alphabeta(alpha, beta):
    """严格对应 MotorRun.c: SVPWM_AlphaBeta()"""
    u = alpha
    v = -0.5 * alpha + SQRT3_2 * beta
    w = -0.5 * alpha - SQRT3_2 * beta
    vmax = max(u, v, w)
    vmin = min(u, v, w)
    off = -0.5 * (vmax + vmin)
    u += off
    v += off
    w += off
    span = vmax - vmin
    if span > 2.0 * (DUTY_MAX - 0.5):
        k = 2.0 * (DUTY_MAX - 0.5) / span
        u *= k
        v *= k
        w *= k
    return 0.5 + u, 0.5 + v, 0.5 + w


def duties_to_alphabeta(du, dv, dw):
    """占空比 -> 相电压(标幺) -> Clarke，验证 SVPWM 的增益和方向"""
    u, v, w = du - 0.5, dv - 0.5, dw - 0.5
    alpha = (2 * u - v - w) / 3.0
    beta = (v - w) / np.sqrt(3.0)
    return alpha, beta


# ---------------------------------------------------------------- 1/2 SVPWM
fails = []
max_err = 0.0
for A in np.linspace(0.01, 0.48, 20):          # 线性区(DUTY_MAX=0.92 时可用到 0.485)
    for th in np.linspace(0, 2 * np.pi, 73)[:-1]:
        d, q = A * np.cos(th), A * np.sin(th)
        du, dv, dw = svpwm_alphabeta(d, q)
        a2, b2 = duties_to_alphabeta(du, dv, dw)
        err = max(abs(a2 - d), abs(b2 - q))
        max_err = max(max_err, err)
        if err > 1e-5:
            fails.append(("linear", A, th, d, q, a2, b2))
print(f"[1] SVPWM 线性区往返最大误差 = {max_err:.3e}  ({len(fails)} 处超差)")

# 过调制：幅值拉满，检查占空比与方向
worst_duty = 0.0
worst_angle = 0.0
for A in np.linspace(0.55, 1.2, 20):
    for th in np.linspace(0, 2 * np.pi, 73)[:-1]:
        d, q = A * np.cos(th), A * np.sin(th)
        du, dv, dw = svpwm_alphabeta(d, q)
        worst_duty = max(worst_duty, du, dv, dw)
        a2, b2 = duties_to_alphabeta(du, dv, dw)
        e_in = np.arctan2(q, d)
        e_out = np.arctan2(b2, a2)
        e = abs(((e_out - e_in + np.pi) % (2 * np.pi)) - np.pi)
        worst_angle = max(worst_angle, e)
print(f"[2] 过调制最大占空比 = {worst_duty:.4f} (上限 {DUTY_MAX}), "
      f"矢量方向最大偏差 = {np.degrees(worst_angle):.3f} deg")

# ---------------------------------------------------------------- 3 Clarke/Park
th = np.radians(37.0)
ia, ib, ic = np.cos(th), np.cos(th - 2 * np.pi / 3), np.cos(th + 2 * np.pi / 3)
alpha = ia
beta = (ia + 2 * ib) * INV_SQRT3
s, c = np.sin(th), np.cos(th)
id_ = alpha * c + beta * s
iq_ = -alpha * s + beta * c
print(f"[3] 三相幅值1、角度{np.degrees(th):.0f}deg 的电流 -> Id={id_:+.4f}, Iq={iq_:+.4f} "
      f"(期望 Id=1.0, Iq=0)")
print(f"    iA+iB+iC = {ia+ib+ic:+.2e},  Clarke 模 = {np.hypot(alpha,beta):.4f}")

# ---------------------------------------------------------------- 4 电流环
def run_current_loop(R, L, iq_ref, vbus=24.0, bw=600.0, dt=50e-6, T=0.02,
                     i_max=3.0):
    wc = 2 * np.pi * bw
    kp, ki = wc * L, wc * R
    vlim = 0.57735027 * vbus * DUTY_MAX
    integ = 0.0
    i = 0.0
    out_i, out_v = [], []
    prev_sat = False
    for k in range(int(T / dt)):
        err = iq_ref - i
        p = kp * err
        u = p + integ
        if not ((u >= vlim and err > 0) or (u <= -vlim and err < 0)):
            integ += ki * err * dt
            integ = max(-vlim, min(vlim, integ))
        v = p + integ
        v = max(-vlim, min(vlim, v))
        prev_sat = abs(v) >= vlim
        # 被控对象：L di/dt = v - R i - e，e 取 0（低速/堵转工况）
        di = (v - R * i) / L
        i += di * dt
        out_i.append(i)
        out_v.append(v)
    t = np.arange(len(out_i)) * dt
    i = np.array(out_i)
    target = iq_ref
    # 上升时间 10%->90%
    idx10 = np.where(i >= 0.1 * target)[0]
    idx90 = np.where(i >= 0.9 * target)[0]
    tr = (t[idx90[0]] - t[idx10[0]]) * 1e3 if len(idx10) and len(idx90) else float('nan')
    ov = (i.max() / target - 1) * 100
    ess = (i[-100:].mean() / target - 1) * 100
    return t, i, np.array(out_v), tr, ov, ess, kp, ki, vlim


cases = [("默认 10Ω/10mH", 10.0, 0.010),
         ("低阻 1Ω/1mH", 1.0, 0.001),
         ("大电感 5Ω/30mH", 5.0, 0.030)]
print("[4] 电流环阶跃 (iq 0->0.5A, 20kHz):")
curves = []
for name, R, L in cases:
    t, i, v, tr, ov, ess, kp, ki, vlim = run_current_loop(R, L, 0.5)
    print(f"    {name:16s} Kp={kp:7.2f} Ki={ki:9.0f} 上升={tr:5.2f}ms "
          f"超调={ov:+6.2f}% 稳态误差={ess:+5.2f}% 峰值电压={v.max():5.2f}V")
    curves.append((name, t, i, v))

# ---------------------------------------------------------------- 画图
W, H = 1100, 760
img = Image.new("RGB", (W, H), "white")
dr = ImageDraw.Draw(img)

def axes(x0, y0, x1, y1, title, xlabel, ylabel):
    dr.rectangle([x0, y0, x1, y1], outline=(0, 0, 0))
    dr.text((x0, y0 - 16), title, fill=(0, 0, 0))
    dr.text(((x0 + x1) // 2 - 20, y1 + 26), xlabel, fill=(0, 0, 0))
    dr.text((x0 - 40, y0 - 14), ylabel, fill=(0, 0, 0))

colors = [(200, 30, 30), (30, 90, 200), (20, 150, 60)]

# 上：三相占空比（一个电周期）
ax = (70, 40, 1050, 300)
axes(*ax, "SVPWM 三相占空比 (|V|=0.5 pu, 一个电周期)", "theta (deg)", "duty")
th_arr = np.linspace(0, 2 * np.pi, 361)
dd = np.array([svpwm_alphabeta(0.5 * np.cos(t_), 0.5 * np.sin(t_)) for t_ in th_arr])
for j in range(3):
    pts = [(ax[0] + k / 360 * (ax[2] - ax[0]),
            ax[3] - dd[k, j] * (ax[3] - ax[1])) for k in range(361)]
    dr.line(pts, fill=colors[j], width=2)
for g in np.arange(0, 1.01, 0.25):
    y = ax[3] - g * (ax[3] - ax[1])
    dr.line([ax[0], y, ax[2], y], fill=(230, 230, 230))
    dr.text((ax[0] - 32, y - 6), f"{g:.2f}", fill=(80, 80, 80))
dr.text((ax[2] - 120, ax[1] + 8), "U", fill=colors[0])
dr.text((ax[2] - 100, ax[1] + 8), "V", fill=colors[1])
dr.text((ax[2] - 80, ax[1] + 8), "W", fill=colors[2])

# 下：电流阶跃响应
ax2 = (70, 380, 1050, 700)
axes(*ax2, "电流环阶跃响应 iq: 0 -> 0.5A (20kHz, 电压限幅)", "time (ms)", "iq (A)")
tmax = 12.0
for (name, t, i, v), col in zip(curves, colors):
    n = min(len(t), int(tmax * 1e-3 / 50e-6))
    pts = [(ax2[0] + t[k] * 1e3 / tmax * (ax2[2] - ax2[0]),
            ax2[3] - i[k] / 0.8 * (ax2[3] - ax2[1])) for k in range(n)]
    dr.line(pts, fill=col, width=2)
    dr.text((ax2[0] + 10 + 260 * colors.index(col), ax2[1] + 10), name, fill=col)
for g in np.arange(0, 0.81, 0.2):
    y = ax2[3] - g / 0.8 * (ax2[3] - ax2[1])
    dr.line([ax2[0], y, ax2[2], y], fill=(230, 230, 230))
    dr.text((ax2[0] - 30, y - 6), f"{g:.1f}", fill=(80, 80, 80))

img.save(os.path.join(OUT, "foc_check.png"))
print("图已保存:", os.path.join(OUT, "foc_check.png"))

