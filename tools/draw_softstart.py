# -*- coding: utf-8 -*-
r"""在 sch_mods.png 下方追加 ⑨ 缓启动电路"""
from PIL import Image, ImageDraw, ImageFont

SRC = r"images\sch_mods.png"
OUT = r"tools\out\sch_mods2.png"

WIRE = (15, 15, 130)
SYM = (140, 20, 20)
TXT = (10, 10, 10)
LBL = (0, 70, 170)
FRAME = (200, 200, 200)

F = r"C:\Windows\Fonts\msyh.ttc"
_fc = {}


def font(sz):
    if sz not in _fc:
        _fc[sz] = ImageFont.truetype(F, sz)
    return _fc[sz]


im = Image.open(SRC).convert("RGB")
W, H = im.size
ADD = 520
NEW = Image.new("RGB", (W, H + ADD), "white")
NEW.paste(im, (0, 0))
d = ImageDraw.Draw(NEW)
Y0 = H + 30


def t(x, y, s, sz=17, col=TXT, anchor="lm"):
    d.text((x, y), s, font=font(sz), fill=col, anchor=anchor)


def w(*pts, col=WIRE, wd=2):
    d.line(list(pts), fill=col, width=wd)


def dot(x, y, col=WIRE, r=4):
    d.ellipse([x - r, y - r, x + r, y + r], fill=col)


def res_v(x, y, label, val, L=56):
    d.rectangle([x - 10, y, x + 10, y + L], outline=SYM, width=2)
    w(x, y - 10, x, y)
    w(x, y + L, x, y + L + 10)
    t(x + 22, y + L / 2 - 9, label, 14, SYM, "lm")
    t(x + 22, y + L / 2 + 9, val, 14, SYM, "lm")


def res_h(x, y, label, val, L=56):
    d.rectangle([x, y - 10, x + L, y + 10], outline=SYM, width=2)
    w(x - 10, y, x, y)
    w(x + L, y, x + L + 10, y)
    t(x + L / 2, y - 24, label, 14, SYM, "mm")
    t(x + L / 2, y + 24, val, 14, SYM, "mm")


def cap_v(x, y, label, val, gap=12):
    w(x, y - 12, x, y)
    w(x - 16, y, x + 16, y)
    w(x - 16, y + gap, x + 16, y + gap)
    w(x, y + gap, x, y + gap + 12)
    t(x + 24, y + gap / 2 - 9, label, 14, SYM, "lm")
    t(x + 24, y + gap / 2 + 9, val, 14, SYM, "lm")


def gnd(x, y, up=True):
    if up:
        w(x, y - 12, x, y)
    w(x - 14, y, x + 14, y)
    w(x - 9, y + 5, x + 9, y + 5)
    w(x - 4, y + 10, x + 4, y + 10)


def zener(x, y, label, vert=True):
    if vert:
        w(x, y - 14, x, y - 6)
        d.polygon([(x - 9, y - 6), (x + 9, y - 6), (x, y + 8)], outline=SYM)
        w(x - 9, y + 8, x + 9, y + 8, col=SYM, wd=2)
        w(x, y + 8, x, y + 16)
        if label:
            t(x + 22, y, label, 14, SYM, "lm")


def mos(x, y, name, pch=True):
    """简化 MOS 符号：竖直沟道"""
    d.rectangle([x - 20, y, x + 20, y + 40], outline=SYM, width=2)
    t(x, y + 20, "P" if pch else "N", 15, SYM, "mm")
    t(x + 28, y + 20, name, 14, SYM, "lm")


# ---------------- ⑨ 框架 ----------------
d.rectangle([60, Y0, W - 60, Y0 + ADD - 40], outline=FRAME, width=2)
t(76, Y0 + 22, "⑨ 缓启动（加在 Q1 上）—— 上电浪涌限制", 22, (20, 20, 20))
w(76, Y0 + 42, W - 76, Y0 + 42, col=FRAME, wd=1)

# ============ 方案 A ============
AX = 100
AY = Y0 + 70
t(AX, AY, "方案 A：门极斜坡（需要把 Q1 改成 S 接输入、D 接输出）", 18, (200, 60, 0))

top = AY + 70
w(AX, top, AX + 60, top)
mos(AX + 70, top - 20, "Q1", True)
w(AX + 110, top, AX + 170, top)
t(AX - 8, top, "DC_IN", 15, LBL, "rm")
t(AX + 180, top, "VIN", 15, LBL, "lm")
t(AX + 70, top - 34, "S→D 已调换", 13, (200, 60, 0), "mm")

# 栅极引出
gx = AX + 50
w(gx, top + 20, gx, top + 46)
w(gx, top + 46, AX + 180, top + 46)
res_h(AX + 180, top + 46, "R3", "100", 50)
gn = AX + 240          # 栅节点
w(AX + 230, top + 46, gn, top + 46)
dot(gn, top + 46)

# R2 到源极（输入侧）
w(gn, top + 46, gn, top + 20)
res_v(gn, top + 20 - 56, "R2", "1.5M", 56)
w(gn, top - 46, gn, top)
dot(gn, top)
t(gn + 60, top - 30, "R2/C1 决定斜坡时间", 13, (90, 90, 90), "lm")

# C1 到 Q2 集电极
w(gn, top + 46, gn, top + 80)
cap_v(gn, top + 80, "C1", "100nF")
w(gn, top + 104, gn, top + 130)
dot(gn, top + 130)

# Q2
d.polygon([(gn - 16, top + 130), (gn + 16, top + 130), (gn, top + 160)], outline=SYM)
w(gn, top + 160, gn, top + 180)
w(gn - 16, top + 139, gn - 40, top + 139)
t(gn + 26, top + 145, "Q2 NPN", 14, SYM, "lm")
gnd(gn, top + 180)

# 基极延时
w(gn - 40, top + 139, gn - 90, top + 139)
res_h(gn - 146, top + 139, "R6", "1k", 46)
na = gn - 160
dot(na, top + 139)
w(na, top + 139, na, top + 170)
cap_v(na, top + 170, "C2", "100nF")
gnd(na, top + 198)
w(na, top + 139, na, top + 90)
res_v(na, top + 34, "R4", "100k", 56)
w(na, top - 6, na, top)
dot(na, top)
t(na - 30, top + 210, "延时 ≈ 100k×100nF = 10ms", 13, (90, 90, 90), "lm")

# D1 钳位
w(gn, top + 46, gn + 70, top + 46)
zener(gn + 70, top + 46, "D1 12V")
w(gn + 70, top + 30, gn + 70, top)
dot(gn + 70, top)
w(gn + 70, top, gn + 70, top)
t(gn + 96, top + 46, "G-S 钳位", 13, (90, 90, 90), "lm")

t(AX, AY + 300, "斜坡时间 τ = R2×C1 = 1.5M×100nF = 150ms；总延时 ≈ 10ms + 150ms", 14, (90, 90, 90))
t(AX, AY + 324, "⚠ Q1 若保持 D 接输入，体二极管会先导通，缓启动失效", 14, (200, 40, 40))

# ============ 方案 B ============
BX = 1250
BY = AY
t(BX, BY, "方案 B：串电阻 + 延时短接（不改 Q1，最省事）", 18, (0, 110, 40))

top2 = BY + 70
w(BX, top2, BX + 40, top2)
res_h(BX + 40, top2, "R", "10Ω/5W", 60)
w(BX + 110, top2, BX + 170, top2)
mos(BX + 180, top2 - 20, "Q1 原有", True)
w(BX + 220, top2, BX + 280, top2)
t(BX - 8, top2, "DC_IN", 15, LBL, "rm")
t(BX + 290, top2, "VIN", 15, LBL, "lm")

# 短接 MOS
qx = BX + 300
w(BX + 40, top2, BX + 40, top2 - 60)
w(BX + 40, top2 - 60, qx, top2 - 60)
w(qx, top2 - 60, qx, top2 - 20)
d.rectangle([qx - 18, top2 - 20, qx + 18, top2 + 20], outline=SYM, width=2)
t(qx, top2, "N", 15, SYM, "mm")
t(qx + 26, top2 - 6, "Q2 短接", 14, SYM, "lm")
w(qx, top2 + 20, qx, top2 + 50)
w(qx, top2 + 50, BX + 110, top2 + 50)
dot(BX + 110, top2)
w(BX + 110, top2 + 50, BX + 110, top2)

# 栅极 RC 延时
w(qx - 18, top2, qx - 46, top2)
w(qx - 46, top2, qx - 46, top2 + 90)
res_v(qx - 46, top2 + 90, "R", "100k", 50)
w(qx - 46, top2 + 150, qx - 46, top2 + 176)
cap_v(qx - 46, top2 + 176, "C", "1µF")
gnd(qx - 46, top2 + 204)
w(qx - 46, top2 + 90, qx - 120, top2 + 90)
w(qx - 120, top2 + 90, qx - 120, top2 - 80)
w(qx - 120, top2 - 80, BX + 40, top2 - 80)
dot(BX + 40, top2 - 80)
t(qx - 200, top2 + 110, "延时 ≈ 100k×1µF = 0.1~0.2s", 13, (90, 90, 90), "lm")

t(BX, BY + 300, "上电：电流经 10Ω 限到 2.4A → 电容充满 → Q2 导通短接电阻 → 零损耗", 14, (90, 90, 90))
t(BX, BY + 324, "✓ 不用改 Q1 接法，反接保护保持不变", 14, (0, 110, 40))

NEW.save(OUT)
print("saved", OUT, NEW.size)
