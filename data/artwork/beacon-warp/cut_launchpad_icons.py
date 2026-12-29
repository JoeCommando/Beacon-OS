#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Beacon: cut the Grok LaunchPad icon sheet (4x3 grid on magenta) into
# Deskbar LaunchPad icons. Writes, into <out-dir>:
#   <name>_32.png / <name>_16.png   previews (straight alpha)
#   <name>_32.bgra / <name>_16.bgra raw B_RGBA32 data for icons.rdef ('RAWT')
#   check_8x.png                    8x zoom of all 32 px icons on grey
# Usage: python3 -I cut_launchpad_icons.py <sheet.jpg> <out-dir>
import sys, os
from PIL import Image

NAMES = ["lockup", "find", "shredder", "windowlist",
	"shutdown", "programs", "program", "setup",
	"drawer_up", "drawer_down", "home", "help"]
COLS, ROWS = 4, 3


def magenta_alpha(r, g, b):
	"""0 = pure key, 255 = opaque art. Magenta-ness = min(r, b) - g."""
	m = min(r, b) - g
	if m > 150:
		return 0
	if m < 60:
		return 255
	return int(255 * (150 - m) / 90)


def key(img):
	img = img.convert("RGB")
	w, h = img.size
	out = Image.new("RGBA", (w, h))
	src = img.load()
	dst = out.load()
	for y in range(h):
		for x in range(w):
			r, g, b = src[x, y]
			a = magenta_alpha(r, g, b)
			m = min(r, b) - g
			if a > 0 and m > 12:
				# despill: JPEG edges carry the magenta key into the art;
				# take the magenta component out (keeps blues and reds)
				r -= int(m * 0.9)
				b -= int(m * 0.9)
			dst[x, y] = (r, g, b, a)
	return out


def bbox(img):
	a = img.split()[3].point(lambda v: 255 if v > 128 else 0)
	return a.getbbox()


def downscale(img, size):
	# premultiplied box filter, then crisp alpha (pixel-art look, no halo)
	w, h = img.size
	pm = Image.new("RGBA", (w, h))
	s = img.load()
	p = pm.load()
	for y in range(h):
		for x in range(w):
			r, g, b, a = s[x, y]
			p[x, y] = (r * a // 255, g * a // 255, b * a // 255, a)
	small = pm.resize((size, size), Image.BOX)
	q = small.load()
	for y in range(size):
		for x in range(size):
			r, g, b, a = q[x, y]
			if a < 96:
				q[x, y] = (0, 0, 0, 0)
			else:
				q[x, y] = (min(255, r * 255 // a), min(255, g * 255 // a),
					min(255, b * 255 // a), 255)
	return small


def to_bgra(img):
	r, g, b, a = img.split()
	return Image.merge("RGBA", (b, g, r, a)).tobytes()


def main():
	sheet = Image.open(sys.argv[1])
	out = sys.argv[2]
	os.makedirs(out, exist_ok=True)
	W, H = sheet.size
	cw, ch = W // COLS, H // ROWS
	zoom = Image.new("RGBA", (COLS * 34 * 8, ROWS * 34 * 8), (198, 198, 198, 255))
	for i, name in enumerate(NAMES):
		cx, cy = i % COLS, i // COLS
		cell = key(sheet.crop((cx * cw, cy * ch, (cx + 1) * cw, (cy + 1) * ch)))
		bb = bbox(cell)
		l, t, r, b = bb
		side = max(r - l, b - t)
		if name.startswith("drawer"):
			side = int(side * 1.6)   # arrows sit small in the middle
		else:
			side = int(side * 1.04)
		mx, my = (l + r) // 2, (t + b) // 2
		sq = Image.new("RGBA", (side, side), (0, 0, 0, 0))
		sq.paste(cell.crop((mx - side // 2, my - side // 2,
			mx - side // 2 + side, my - side // 2 + side)), (0, 0))
		for size in (32, 16):
			ic = downscale(sq, size)
			ic.save(os.path.join(out, "%s_%d.png" % (name, size)))
			with open(os.path.join(out, "%s_%d.bgra" % (name, size)), "wb") as f:
				f.write(to_bgra(ic))
			if size == 32:
				big = ic.resize((256, 256), Image.NEAREST)
				zoom.alpha_composite(big, (cx * 34 * 8 + 8, cy * 34 * 8 + 8))
	zoom.save(os.path.join(out, "check_8x.png"))


if __name__ == "__main__":
	main()
