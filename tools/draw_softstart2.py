# -*- coding: utf-8 -*-
r"""⑨ 缓启动（P-MOS 旁路）—— 最终版"""
from PIL import Image, ImageDraw, ImageFont

SRC = r"images\sch_mods.png"
OUT = r"tools\out\sch_mods2.png"

WIRE = (15, 15, 130)
SYM = (140, 20, 20)
TXT = (10, 10, 10)
LBL = (0, 70, 170)
FRAME = (200, 200, 200)
NOTE = (90, 90, 90)
RED = (200, 40, 40)
GRN = (0, 110, 40)
ORG = (200, 90, 0)

F = r"C:\Windows\Fonts\msyh.ttc"
_fc = {}


def font(sz):
    if sz not in _fc:
        _fc[sz] = ImageFont.truetype(F, sz)
    return _fc[sz]


im = Image.open(SRC).convert("RGB")
W, H = im.size
ADD = 840
NEW = Image.new("RGB", (W, H + ADD), "white")
NEW.paste(im, (0, 0))
d = ImageDraw.Draw(NEW)
Y0 = H + 40


def t(x, y, s, sz=17, col=TXT, anchor="lm"):
    d.text((x, y), s, font=font(sz), fill=col, anchor=anchor)


def w(*pts, col=WIRE, wd=3):
    d.line(list(pts), fill=col, width=wd)


def dot(x, y, r=5):
    d.ellipse([x - r, y - r, x + r, y + r], fill=WIRE)


def res_h(x, y, label, val, L=90):
    d.rectangle([x, y - 14, x + L, y + 14], outline=SYM, width=3)
    w(x - 16, y, x, y)
    w(x + L, y, x + L + 16, y)
    t(x + L / 2, y - 32, label, 17, SYM, "mm")
    t(x + L / 2, y + 34, val, 17, SYM, "mm")


def res_v(x, y, label, val, L=80):
    d.rectangle([x - 14, y, x + 14, y + L], outline=SYM, width=3)
    t(x + 26, y + L / 2 - 11, label, 17, SYM, "lm")
    t(x + 26, y + L / 2 + 11, val, 17, SYM, "lm")


def gnd(x, y):
    w(x - 20, y, x + 20, y)
    w(x - 12, y + 7, x + 12, y + 7)
    w(x - 5, y + 14, x + 5, y + 14)


# ---------------- 框架 ----------------
d.rectangle([60, Y0, W - 60, Y0 + ADD - 40], outline=FRAME, width=3)
t(84, Y0 + 28, "⑨ 缓启动（不改 Q1 接法，加一组旁路 P-MOS）", 24, (20, 20, 20))
w(84, Y0 + 52, W - 84, Y0 + 52, col=FRAME, wd=2)
t(84, Y0 + 80, "作用：上电时电流经 10Ω 限流给电容充电；充满后 Q2 导通把电阻短接，正常工作时零损耗", 17, NOTE)

# ---------------- 坐标 ----------------
ry = Y0 + 210
boxY = ry + 80
boxH = 56
xin, r_l, r_r, nx = 240, 320, 480, 590
gx = (xin + nx) // 2
gy = boxY + boxH + 46

# 主轨
t(xin, ry - 36, "DC_IN", 19, LBL, "mm")
w(xin, ry, r_l, ry)
dot(xin, ry)
res_h(r_l, ry, "R1", "10Ω/5W", r_r - r_l)
w(r_r, ry, nx + 20, ry)
dot(r_r, ry)
dot(nx, ry)
t(nx + 30, ry - 36, "→ Q1 的 D 端", 19, LBL, "lm")

# P-MOS 方框（跨在 R1 两端）
d.rectangle([xin, boxY, nx, boxY + boxH], outline=SYM, width=3)
t((xin + nx) / 2, boxY + 18, "P-MOS  Q2", 18, SYM, "mm")
t((xin + nx) / 2, boxY + 40, "源极接 DC_IN，漏极接节点 X", 13, SYM, "mm")
w(xin, boxY, xin, ry)
w(nx, boxY, nx, ry)

# 栅极节点
w(gx, boxY + boxH, gx, gy)
dot(gx, gy)

# D1 12V 钳位（栅-源）
w(gx, gy, 150, gy)
w(150, gy, 150, ry + 160)
d.polygon([(134, ry + 160), (166, ry + 160), (150, ry + 188)], outline=SYM)
w(134, ry + 188, 166, ry + 188, col=SYM, wd=3)
w(150, ry + 188, 150, ry + 206)
w(150, ry + 206, 150, ry)
dot(150, ry)
t(128, ry + 174, "D1", 15, SYM, "rm")
t(128, ry + 198, "12V", 15, SYM, "rm")

# C1 1µF（栅-源）
w(gx, gy, 220, gy)
w(220, gy, 220, ry + 120)
w(196, ry + 120, 244, ry + 120)
w(196, ry + 136, 244, ry + 136)
w(220, ry + 136, 220, ry + 156)
w(220, ry + 156, 220, ry)
dot(220, ry)
t(220, ry + 176, "C1 1µF", 17, SYM, "mm")
t(220, ry + 200, "", 17, SYM, "mm")

# R2 100k（栅-GND）
w(gx, gy, gx + 120, gy)
dot(gx + 120, gy)
w(gx + 120, gy, gx + 120, gy + 24)
res_v(gx + 120, gy + 24, "R2", "100k", 80)
w(gx + 120, gy + 104, gx + 120, gy + 130)
gnd(gx + 120, gy + 130)

# 状态说明
t(1000, ry - 70, "上电瞬间：C1 两端无压差 → 栅极 = 源极 → Q2 关断", 17, ORG)
t(1000, ry - 42, "→ 电流只能走 R1（24V/10Ω = 2.4A），浪涌被限制住", 17, ORG)
t(1000, ry + 16, "约 100ms 后：C1 充完 → 栅极被 R2 拉到地", 17, GRN)
t(1000, ry + 44, "→ Vgs = −24V，D1 钳到 −12V → Q2 完全导通", 17, GRN)
t(1000, ry + 72, "→ R1 被短接 → 正常工作零损耗", 17, GRN)

# 底部说明
by = Y0 + 600
t(84, by, "时序：t=0 上电 → 经 R1 限流充电 → C1 经 R2 充电（τ = 100k × 1µF = 100ms）", 17, NOTE)
t(84, by + 30, "　　　t≈100ms → Q2 导通 → R1 短接 → 进入正常工作", 17, NOTE)
t(84, by + 70, "⚠ Q2 必须是 P 沟道：Vds ≥ 40V，Id ≥ 5A，Rds(on) < 50mΩ（直接用 Q1 同款 WSD90P06DN56）", 17, RED)
t(84, by + 100, "⚠ R1 选型：10Ω / 5W 铝壳或水泥电阻（只在 100ms 内工作，平均功耗很小）", 17, RED)
t(84, by + 130, "⚠ D1 必须有：没有它 Vgs 会到 −24V，超过 P-MOS 的 ±20V 极限", 17, RED)
t(84, by + 160, "⚠ 想更慢：加大 C1；想更快：减小 C1", 17, RED)

NEW.save(OUT)
print("saved", OUT, NEW.size)
