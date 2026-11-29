# -*- coding: utf-8 -*-
r"""在原理图渲染图上标注需要增加/修改的地方"""
import os
from PIL import Image, ImageDraw, ImageFont

SRC = r"tools\out\sch2_p1.png"
OUT = r"tools\out\sch2_marked.png"

im = Image.open(SRC).convert("RGB")
W, H = im.size
dr = ImageDraw.Draw(im, "RGBA")

F = r"C:\Windows\Fonts\msyh.ttc"
f_big = ImageFont.truetype(F, 34)
f_mid = ImageFont.truetype(F, 26)
f_sm = ImageFont.truetype(F, 21)

RED = (220, 20, 20)
BLUE = (0, 90, 220)
GREEN = (0, 140, 60)
ORANGE = (230, 130, 0)

# (x0,y0,x1,y1, 编号, 标题, 说明, 颜色)
MARKS = [
    (250, 260, 520, 430, "1", "F1 保险丝 5A",
     "DC_IN 串入\n(仅TVS没有过流保护)", RED),
    (3560, 300, 3820, 460, "2", "R99 10k 上拉",
     "nSHDN→VIN\n别让 buck 使能悬空", RED),
    (2400, 1150, 2760, 1330, "3", "FB1 磁珠 + C",
     "VCC→VDDA/VREF+\n100nF+10uF", BLUE),
    (150, 1440, 430, 1620, "4", "D15 BAT54S + C",
     "VBUS 分压钳位", GREEN),
    (450, 1440, 730, 1620, "5", "D16 BAT54S + C",
     "SH_A 分压钳位", GREEN),
    (750, 1440, 1030, 1620, "6", "D17 BAT54S + C",
     "SH_B 分压钳位", GREEN),
    (1050, 1440, 1330, 1620, "7", "D18 BAT54S + C",
     "SH_C 分压钳位", GREEN),
    (3520, 1520, 3900, 1720, "8", "C41 10uF + C42 100nF",
     "每相半桥就近\n×3 组 (A/B/C)", ORANGE),
    (3900, 1520, 4280, 1720, "9", "C43 10uF + C44 100nF",
     "×3 组", ORANGE),
    (4280, 1520, 4660, 1720, "10", "C45 10uF + C46 100nF",
     "×3 组", ORANGE),
    (1700, 2850, 2100, 3050, "11", "D19 PESD 阵列",
     "编码器/霍尔\n接口 ESD", BLUE),
    (700, 2280, 1050, 2470, "12", "JP1 跳线",
     "CAN 120Ω 终端\n可断开", BLUE),
    (2350, 2900, 2900, 3150, "13", "比较器过压保护",
     "LM393 + 分压\n→ TIM1_BKIN", RED),
    (3050, 2500, 3450, 2700, "14", "值修改",
     "CSA 增益→40x\nHall 上拉→4.7k", BLUE),
]

for (x0, y0, x1, y1, num, title, desc, col) in MARKS:
    dr.rectangle([x0, y0, x1, y1], outline=col + (255,), width=5)
    # 编号圆
    cx, cy = x0 + 26, y0 + 26
    dr.ellipse([cx - 22, cy - 22, cx + 22, cy + 22], fill=col + (255,))
    tw = dr.textlength(num, font=f_mid)
    dr.text((cx - tw / 2, cy - 16), num, font=f_mid, fill=(255, 255, 255))
    # 标题 + 说明
    dr.text((x0 + 58, y0 + 8), title, font=f_mid, fill=col + (255,))
    dr.multiline_text((x0 + 58, y0 + 46), desc, font=f_sm, fill=col + (255,), spacing=4)

# 顶部横幅
dr.rectangle([0, 0, W, 96], fill=(255, 255, 255, 235))
dr.text((20, 18), "FOC_Driver 原理图修改建议（编号 1-14，红色=必须，蓝色=建议，橙色=布局，绿色=钳位）",
        font=f_big, fill=(0, 0, 0))

im.save(OUT)
print("saved", OUT, im.size)
