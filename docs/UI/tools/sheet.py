"""Stack renders into one sheet for inspection: sheet.py out.png a.png:2 b.png:1 ..."""
import sys
from PIL import Image, ImageDraw

out = sys.argv[1]
items = []
for arg in sys.argv[2:]:
    path, _, sc = arg.partition(":")
    im = Image.open(path).convert("RGB")
    k = int(sc or 1)
    if k != 1:
        im = im.resize((im.width * k, im.height * k), Image.NEAREST)
    items.append((path.split("/")[-1], im))

W = max(i.width for _, i in items) + 16
H = sum(i.height + 22 for _, i in items) + 8
sheet = Image.new("RGB", (W, H), (24, 24, 26))
d = ImageDraw.Draw(sheet)
y = 4
for name, im in items:
    d.text((8, y), name, fill=(150, 200, 150))
    y += 18
    sheet.paste(im, (8, y))
    y += im.height + 4
sheet.save(out)
print(out, sheet.size)
