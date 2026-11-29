# -*- coding: utf-8 -*-
r"""极简 PDF 文本提取（只处理 FlateDecode 内容流里的 Tj/TJ）"""
import re
import sys
import zlib

path = sys.argv[1]
data = open(path, "rb").read()

texts = []
for m in re.finditer(rb"stream\r?\n", data):
    start = m.end()
    end = data.find(b"endstream", start)
    if end < 0:
        continue
    raw = data[start:end]
    try:
        dec = zlib.decompress(raw)
    except Exception:
        continue
    # 提取 ( ... ) Tj 和 [ ... ] TJ
    for mm in re.finditer(rb"\((?:\\.|[^\\()])*\)", dec):
        s = mm.group(0)[1:-1]
        s = s.replace(b"\\(", b"(").replace(b"\\)", b")").replace(b"\\\\", b"\\")
        try:
            txt = s.decode("latin-1")
        except Exception:
            continue
        if txt.strip():
            texts.append(txt)

print("片段数:", len(texts))
out = "".join(t if t.endswith(" ") else t + " " for t in texts)
print(out[:200])
with open(sys.argv[2], "w", encoding="utf-8") as f:
    f.write("\n".join(texts))
print("已写入", sys.argv[2])
