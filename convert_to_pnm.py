import os
import sys
from PIL import Image

if len(sys.argv) < 2:
    print("Использование: python3 convert_to_pnm.py <путь_к_картинке>")
    sys.exit(1)

src = sys.argv[1]
base = os.path.dirname(os.path.abspath(__file__))
dst = os.path.join(base, "scan_docs", "document.pnm")
tmp = dst + ".tmp"

img = Image.open(src).convert("RGB")
w, h = img.size

os.makedirs(os.path.dirname(dst), exist_ok=True)
with open(tmp, "wb") as f:
    f.write(f"P6\n{w} {h}\n255\n".encode("ascii"))
    f.write(img.tobytes())

os.replace(tmp, dst)
print(f"Готово: {src} ({w}x{h}) -> {dst}")