# -*- coding: utf-8 -*-
r"""检查串口抓包里有没有丢字符导致的坏行"""
import collections
import numpy as np

PATH = r"tools\out\capture.csv"

raw = [l.strip() for l in open(PATH, encoding="ascii", errors="ignore")]
raw = [l for l in raw if l and l[0] in "-0123456789"]

vals, ok = [], []
for l in raw:
    try:
        v = [int(x) for x in l.split(",")]
        if len(v) == 4:
            vals.append(v)
            ok.append(l)
    except ValueError:
        pass

a = np.array(vals, dtype=float)
s = a.sum(axis=1)

bad = np.where(np.abs(s) > 150)[0]
print("总样本", len(a), "  |iA+iB+iC|>150mA 的样本数:", len(bad),
      "(%.1f%%)" % (len(bad) / len(a) * 100))

print("\n这些行的原文示例:")
for j in bad[:6]:
    print("   ", ok[j], "  sum=", int(s[j]))

print("\n正常行示例:")
for j in range(3):
    print("   ", ok[j], "  sum=", int(s[j]))

c = collections.Counter(len(l.split(",")[0]) for l in ok)
print("\n第一列字符长度分布:", dict(c))

# 相邻样本的跳变分布
d = np.abs(np.diff(a, axis=0))
print("单步跳变>0.25A 的次数:", int((d > 250).sum()))
