# -*- coding: utf-8 -*-
r"""在原理图图片下方绘制新增改进电路（原理图风格）"""
from PIL import Image, ImageDraw, ImageFont

SRC = r"images\sch_full.png"
OUT = r"tools\out\sch_mods.png"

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
W0, H0 = im.size
BAND = 980
NEW = Image.new("RGB", (W0, H0 + BAND), "white")
NEW.paste(im, (0, 0))
d = ImageDraw.Draw(NEW)


def t(x, y, s, sz=17, col=TXT, anchor="lm"):
    d.text((x, y), s, font=font(sz), fill=col, anchor=anchor)


def w(*pts, col=WIRE, wd=2):
    d.line(list(pts), fill=col, width=wd)


def dot(x, y, col=WIRE, r=4):
    d.ellipse([x - r, y - r, x + r, y + r], fill=col)


def res_h(x, y, label, val, L=64):
    d.rectangle([x, y - 11, x + L, y + 11], outline=SYM, width=2)
    w(x - 14, y, x, y)
    w(x + L, y, x + L + 14, y)
    t(x + L / 2, y - 26, label, 15, SYM, "mm")
    t(x + L / 2, y + 26, val, 15, SYM, "mm")


def res_v(x, y, label, val, L=64):
    d.rectangle([x - 11, y, x + 11, y + L], outline=SYM, width=2)
    w(x, y - 14, x, y)
    w(x, y + L, x, y + L + 14)
    t(x + 26, y + L / 2 - 9, label, 15, SYM, "lm")
    t(x + 26, y + L / 2 + 9, val, 15, SYM, "lm")


def cap_v(x, y, label, val, gap=10):
    w(x, y - 16, x, y)
    w(x - 15, y, x + 15, y)
    w(x - 15, y + gap, x + 15, y + gap)
    w(x, y + gap, x, y + gap + 16)
    t(x + 24, y + gap / 2 - 9, label, 15, SYM, "lm")
    t(x + 24, y + gap / 2 + 9, val, 15, SYM, "lm")


def cap_h(x, y, label, val, gap=10):
    w(x - 16, y, x, y)
    w(x, y - 15, x, y + 15)
    w(x + gap, y - 15, x + gap, y + 15)
    w(x + gap, y, x + gap + 16, y)
    t(x, y - 26, label, 15, SYM, "mm")


def gnd(x, y, up=True):
    if up:
        w(x, y - 14, x, y)
    w(x - 14, y, x + 14, y)
    w(x - 9, y + 5, x + 9, y + 5)
    w(x - 4, y + 10, x + 4, y + 10)


def port(x, y, name, up=True):
    if up:
        w(x, y, x, y - 16)
        w(x - 14, y - 16, x + 14, y - 16)
        t(x, y - 30, name, 16, LBL, "mm")
    else:
        w(x, y, x, y + 16)
        w(x - 14, y + 16, x + 14, y + 16)
        t(x, y + 28, name, 16, LBL, "mm")


def diode_h(x, y, label="", vert=False):
    if not vert:
        w(x - 14, y, x - 6, y)
        d.polygon([(x - 6, y - 9), (x - 6, y + 9), (x + 6, y)], outline=SYM)
        w(x + 6, y - 9, x + 6, y + 9, col=SYM, wd=2)
        w(x + 6, y, x + 14, y)
        if label:
            t(x, y - 20, label, 14, SYM, "mm")


def frame(x, y, wd, ht, title):
    d.rectangle([x, y, x + wd, y + ht], outline=FRAME, width=2)
    t(x + 14, y + 22, title, 20, (30, 30, 30))
    w(x + 14, y + 38, x + wd - 14, y + 38, col=FRAME, wd=1)


# ---------------- 标题 ----------------
t(60, H0 + 36, "改进电路（新增）—— 按此复刻到原理图", 30, (0, 0, 0))
t(60, H0 + 72, "说明：红色为元件，深蓝为连线，蓝色为网络名；每块左上角标题对应正文编号", 18, (90, 90, 90))

# ---------------- ① 保险丝 ----------------
X, Y = 60, H0 + 110
frame(X, Y, 560, 260, "① 输入保险丝 F1")
cy = Y + 130
t(X + 40, cy, "DC_IN", 17, LBL, "mm")
w(X + 90, cy, X + 150, cy)
d.rectangle([X + 150, cy - 11, X + 250, cy + 11], outline=SYM, width=2)
w(X + 150, cy, X + 250, cy, col=SYM, wd=2)
t(X + 200, cy - 28, "F1", 16, SYM, "mm")
t(X + 200, cy + 30, "5A 快断", 16, SYM, "mm")
w(X + 250, cy, X + 330, cy)
t(X + 336, cy, "→ Q1 / VIN", 17, LBL, "lm")
t(X + 40, cy + 70, "串在 XT30 与 Q1 之间", 16, (90, 90, 90))

# ---------------- ② 半桥去耦 ----------------
X, Y = 660, H0 + 110
frame(X, Y, 600, 260, "② 半桥去耦 C60-C65（每相一组，共 3 组）")
bx = X + 300
port(bx, Y + 80, "VIN")
w(bx, Y + 80, bx, Y + 96)
w(bx - 90, Y + 96, bx + 90, Y + 96)
dot(bx - 90, Y + 96)
dot(bx + 90, Y + 96)
cap_v(bx - 90, Y + 112, "C60", "10uF")
cap_v(bx + 90, Y + 112, "C61", "100nF")
w(bx - 90, Y + 138, bx - 90, Y + 170)
w(bx + 90, Y + 138, bx + 90, Y + 170)
w(bx - 90, Y + 170, bx + 90, Y + 170)
dot(bx, Y + 170)
w(bx, Y + 170, bx, Y + 184)
gnd(bx, Y + 184)
t(X + 30, Y + 220, "就近放在每相上下管之间（≤5mm）", 15, (90, 90, 90))

# ---------------- ③ nSHDN 上拉 ----------------
X, Y = 1300, H0 + 110
frame(X, Y, 480, 260, "③ nSHDN 上拉 R99")
cy = Y + 130
t(X + 30, cy, "VIN", 17, LBL, "mm")
w(X + 70, cy, X + 110, cy)
res_h(X + 110, cy, "R99", "10k", 70)
w(X + 194, cy, X + 260, cy)
t(X + 266, cy, "nSHDN", 17, LBL, "lm")
t(X + 266, cy + 22, "(U1.48)", 15, (90, 90, 90), "lm")
t(X + 30, cy + 70, "防止 buck 使能脚悬空", 16, (90, 90, 90))

# ---------------- ④ 分压钳位 ----------------
X, Y = 1820, H0 + 110
frame(X, Y, 520, 260, "④ 分压钳位（VBUS / SH_A/B/C，共 4 处）")
cy = Y + 150
t(X + 24, cy, "节点", 17, LBL, "mm")
w(X + 66, cy, X + 230, cy)
dot(X + 230, cy)
# 上钳位 -> VCC
w(X + 230, cy, X + 230, cy - 44)
d.polygon([(X + 216, cy - 44), (X + 244, cy - 44), (X + 230, cy - 62)], outline=SYM)
w(X + 212, cy - 62, X + 248, cy - 62, col=SYM, wd=2)
w(X + 230, cy - 62, X + 230, cy - 76)
port(X + 230, cy - 76, "VCC")
t(X + 262, cy - 56, "BAT54S", 16, SYM, "lm")
# 下钳位 -> GND
w(X + 230, cy, X + 230, cy + 44)
d.polygon([(X + 216, cy + 44), (X + 244, cy + 44), (X + 230, cy + 62)], outline=SYM)
w(X + 212, cy + 62, X + 248, cy + 62, col=SYM, wd=2)
w(X + 230, cy + 62, X + 230, cy + 72)
gnd(X + 230, cy + 72, up=False)
# 100nF
w(X + 230, cy, X + 380, cy)
dot(X + 380, cy)
w(X + 380, cy, X + 380, cy + 14)
w(X + 365, cy + 14, X + 395, cy + 14, col=SYM, wd=2)
w(X + 365, cy + 24, X + 395, cy + 24, col=SYM, wd=2)
w(X + 380, cy + 24, X + 380, cy + 40)
gnd(X + 380, cy + 40, up=False)
t(X + 400, cy + 12, "C", 15, SYM, "lm")
t(X + 400, cy + 30, "100nF", 15, SYM, "lm")
t(X + 24, Y + 236, "每路分压点都加一组", 15, (90, 90, 90))

# ---------------- ⑤ 过压比较器 ----------------
X, Y = 60, H0 + 400
frame(X, Y, 720, 340, "⑤ 母线过压保护（LM393）")
# + 输入分压
y1 = Y + 100
t(X + 20, y1, "VIN", 17, LBL, "mm")
w(X + 58, y1, X + 80, y1)
res_h(X + 80, y1, "R60", "100k", 80)
w(X + 174, y1, X + 300, y1)
dot(X + 270, y1)
res_v(X + 270, y1 + 14, "R61", "5.1k", 50)
gnd(X + 270, y1 + 88)
t(X + 270, y1 + 18, "", 14)
# − 输入分压
y2 = Y + 220
t(X + 20, y2, "VCC", 17, LBL, "mm")
w(X + 58, y2, X + 80, y2)
res_h(X + 80, y2, "R62", "10k", 70)
w(X + 164, y2, X + 320, y2)
dot(X + 230, y2)
res_v(X + 230, y2 + 14, "R63", "10k", 40)
gnd(X + 230, y2 + 78)
# 比较器
d.polygon([(X + 320, Y + 70), (X + 320, Y + 250), (X + 420, Y + 160)], outline=SYM)
t(X + 330, y1 - 1, "+", 18, SYM, "mm")
t(X + 330, y2 - 1, "−", 18, SYM, "mm")
t(X + 340, Y + 56, "LM393", 16, SYM, "mm")
# 输出
w(X + 420, Y + 160, X + 470, Y + 160)
dot(X + 470, Y + 160)
w(X + 470, Y + 160, X + 470, Y + 96)
res_v(X + 470, Y + 44, "R64", "10k", 52)
port(X + 470, Y + 44, "VCC")
w(X + 470, Y + 160, X + 530, Y + 160)
diode_h(X + 530, Y + 160)
w(X + 544, Y + 160, X + 620, Y + 160)
t(X + 626, Y + 160, "DRV_EN", 17, LBL, "lm")
t(X + 330, Y + 300, "过压时开漏拉低 ENABLE；MCU→EN 串 1k", 15, (90, 90, 90))

# ---------------- ⑥ VDDA 磁珠 ----------------
X, Y = 800, H0 + 400
frame(X, Y, 520, 330, "⑥ 模拟电源净化")
t(X + 24, Y + 110, "VCC", 17, LBL, "mm")
w(X + 66, Y + 110, X + 100, Y + 110)
# 磁珠画成斜线框
d.rectangle([X + 100, Y + 98, X + 160, Y + 122], outline=SYM, width=2)
w(X + 100, Y + 110, X + 160, Y + 110, col=SYM, wd=2)
t(X + 130, Y + 84, "FB1", 15, SYM, "mm")
t(X + 130, Y + 140, "600R@100M", 14, SYM, "mm")
w(X + 160, Y + 110, X + 220, Y + 110)
dot(X + 220, Y + 110)
cap_v(X + 220, Y + 122, "C", "10uF")
gnd(X + 220, Y + 168)
w(X + 220, Y + 110, X + 300, Y + 110)
dot(X + 300, Y + 110)
cap_v(X + 300, Y + 122, "C", "100nF")
gnd(X + 300, Y + 168)
w(X + 300, Y + 110, X + 380, Y + 110)
t(X + 386, Y + 110, "VDDA", 17, LBL, "lm")
t(X + 386, Y + 132, "VREF+", 17, LBL, "lm")
t(X + 24, Y + 230, "磁珠+去耦，抑制 buck 开关纹波", 15, (90, 90, 90))

# ---------------- ⑦ CAN 跳线 ----------------
X, Y = 1360, H0 + 400
frame(X, Y, 440, 330, "⑦ CAN 终端跳线")
cy = Y + 130
t(X + 24, cy, "CAN_H", 17, LBL, "mm")
w(X + 86, cy, X + 120, cy)
# 跳线
d.ellipse([X + 120, cy - 8, X + 136, cy + 8], outline=SYM, width=2)
d.ellipse([X + 168, cy - 8, X + 184, cy + 8], outline=SYM, width=2)
w(X + 136, cy, X + 168, cy, col=SYM)
t(X + 152, cy - 26, "JP1", 15, SYM, "mm")
w(X + 184, cy, X + 220, cy)
res_h(X + 220, cy, "R39", "120", 60)
w(X + 294, cy, X + 330, cy)
t(X + 336, cy, "CAN_L", 17, LBL, "lm")
t(X + 24, cy + 70, "多点总线时可断开", 15, (90, 90, 90))

# ---------------- ⑧ ESD ----------------
X, Y = 1840, H0 + 400
frame(X, Y, 500, 330, "⑧ 编码器/霍尔 ESD")
cy = Y + 130
t(X + 24, cy, "信号", 17, LBL, "mm")
w(X + 74, cy, X + 200, cy)
dot(X + 130, cy)
w(X + 130, cy, X + 130, cy + 40)
d.polygon([(X + 130, cy + 40), (X + 110, cy + 70), (X + 150, cy + 70)], outline=SYM)
w(X + 108, cy + 70, X + 152, cy + 70, col=SYM, wd=2)
w(X + 130, cy + 70, X + 130, cy + 84)
gnd(X + 130, cy + 84, up=False)
t(X + 210, cy, "→ MCU", 17, LBL, "lm")
t(X + 160, cy + 20, "PESD 阵列", 15, SYM, "lm")
t(X + 24, cy + 120, "板边接插件，防静电", 15, (90, 90, 90))

# 底部说明
t(60, H0 + 800, "注：①③⑤ 为必改；② 影响波形质量；④⑧ 为保护；⑥ 影响采样噪声；⑦ 便于多机联网", 17, (90, 90, 90))
t(60, H0 + 840, "元件取值见 FOC驱动改进建议_完整版.md 第六节 BOM", 17, (90, 90, 90))

NEW.save(OUT)
print("saved", OUT, NEW.size)
