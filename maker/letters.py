"""Makes engine/letters.inc: the letters for panels on top of the picture. For each dot how far it is from the edge of the letter, so
they are sharp at any size. Only needed again for other letters:   python letters.py <font.ttf>    (needs numpy and Pillow)

The font it was made from: Noto Sans Medium, SIL Open Font License 1.1.
"""

import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFont

WIDE, HIGH, FINE, REACH = 28, 36, 8, 4.0          # a cell in dots, how much finer it is measured, how far from the edge it tells
SIZE, LEFT, BASE = 24, 4, 26                      # the letters in it, where they begin and stand
ALL = [chr(k) for k in range(32, 127)] + ["\N{DEGREE SIGN}"]

font = ImageFont.truetype(sys.argv[1], SIZE * FINE)
steps, sheet = [], []
near = int(REACH * FINE)
oy, ox = np.mgrid[-near:near + 1, -near:near + 1]
order = np.argsort((ox ** 2 + oy ** 2).ravel())
for one in ALL:
    picture = Image.new("L", (WIDE * FINE, HIGH * FINE))
    ImageDraw.Draw(picture).text((LEFT * FINE, BASE * FINE), one, font=font, fill=255, anchor="ls")
    inside = np.pad(np.asarray(picture) > 127, near)
    y, x = np.mgrid[0:HIGH, 0:WIDE] * FINE + FINE // 2 + near
    mine = inside[y, x]
    # The nearest dot of the other kind.
    far = np.full((HIGH, WIDE), REACH)
    other = inside[y[..., None, None] + oy, x[..., None, None] + ox] != mine[..., None, None]
    away = np.where(other, np.hypot(ox, oy), near).min((2, 3)) / FINE
    far = np.where(mine, away, -away)
    sheet.append(np.clip(np.rint(127.5 + far / REACH * 127.5), 0, 255).astype(np.uint8))
    steps.append(font.getlength(one) / FINE)
sheet = np.concatenate(sheet)                     # below one another
lines = [",".join(map(str, row)) for row in sheet]
out = Path(__file__).resolve().parent.parent / "engine" / "letters.inc"
out.write_text("// Made by maker/letters.py from Noto Sans Medium (SIL Open Font License 1.1).\n"
               f"constexpr int CELL_WIDE = {WIDE}, CELL_HIGH = {HIGH}, CELLS = {len(ALL)};\n"
               f"constexpr float LETTER = {SIZE}, LETTER_LEFT = {LEFT}, LETTER_BASE = {BASE}, LETTER_REACH = {REACH};\n"
               "constexpr float STEPS[] = {" + ",".join(f"{s:.3f}f" for s in steps) + "};\n"
               "constexpr std::uint8_t LETTERS[] = {\n" + ",\n".join(lines) + "};\n")
print(len(ALL), "letters,", out.stat().st_size >> 10, "KB")
