#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Beacon: cut a Grok Warp-style icon sheet (even grid on a magenta key) into
# 32 and 16 px icons. The key colour is measured from the sheet border (Grok
# does not paint pure #FF00FF), so keying is by distance to that colour, and
# edge pixels are un-blended from it (no magenta fringe).
#
# Writes, into <out-dir>:
#   <name>_32.png / <name>_16.png   previews (straight alpha)
#   <name>_32.bgra / <name>_16.bgra raw B_RGBA32 data for icons.rdef ('RAWT')
#   check_8x.png                    8x zoom of all 32 px icons on Warp grey
# and prints, per icon, the number of isolated opaque pixels (stray specks).
#
# Usage: python3 -I cut_warp_icons.py <sheet> <cols> <rows> <names> <out-dir>
#        [sizes]
#   <names> is comma-separated in sheet order; "-" skips a cell.
#   [sizes] is comma-separated, default "32,16"; the first is the large size
#   (check_8x.png shows it).
#   Names starting with "drawer_" or "page_" are darkened (clearly visible
#   arrows); "drawer_" and "running" icons get extra transparent margin.
import sys, os
from collections import Counter
from PIL import Image

DARKEN = 0.55
MARGIN = {"drawer_": 1.6, "running": 1.15}


def key_colour(img):
	w, h = img.size
	px = img.load()
	samples = [px[x, y] for x in range(0, w, 3) for y in (1, h - 2)]
	samples += [px[x, y] for y in range(0, h, 3) for x in (1, w - 2)]
	return Counter(samples).most_common(1)[0][0]


def key(img, bg):
	img = img.convert("RGB")
	w, h = img.size
	out = Image.new("RGBA", (w, h))
	src = img.load()
	dst = out.load()
	br, bgg, bb = bg
	for y in range(h):
		for x in range(w):
			r, g, b = src[x, y]
			d = ((r - br) ** 2 + (g - bgg) ** 2 + (b - bb) ** 2) ** 0.5
			if d <= 46:
				dst[x, y] = (0, 0, 0, 0)
				continue
			a = 1.0 if d > 120 else (d - 45) / 75.0
			# un-blend from the key colour
			r = (r - (1 - a) * br) / a
			g = (g - (1 - a) * bgg) / a
			b = (b - (1 - a) * bb) / a
			clamp = lambda v: max(0, min(255, int(v)))
			r, g, b = clamp(r), clamp(g), clamp(b)
			# despill: the art has no magenta or purple, so a pixel with
			# both red and blue well above green is key bleeding in
			m = min(r, b) - g
			if m > 70:
				dst[x, y] = (0, 0, 0, 0)
				continue
			if m > 10:
				r -= m
				b -= m
			dst[x, y] = (r, g, b, int(255 * a))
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


def strays(img):
	# opaque pixels with at most one opaque 8-neighbour
	w, h = img.size
	a = img.load()
	n = 0
	for y in range(h):
		for x in range(w):
			if a[x, y][3] == 0:
				continue
			near = 0
			for dy in (-1, 0, 1):
				for dx in (-1, 0, 1):
					if (dx or dy) and 0 <= x + dx < w and 0 <= y + dy < h \
							and a[x + dx, y + dy][3] > 0:
						near += 1
			if near <= 1:
				n += 1
	return n


def to_bgra(img):
	r, g, b, a = img.split()
	return Image.merge("RGBA", (b, g, r, a)).tobytes()


def main():
	sheet = Image.open(sys.argv[1]).convert("RGB")
	cols, rows = int(sys.argv[2]), int(sys.argv[3])
	names = sys.argv[4].split(",")
	out = sys.argv[5]
	sizes = [int(v) for v in (sys.argv[6] if len(sys.argv) > 6
		else "32,16").split(",")]
	large = sizes[0]
	os.makedirs(out, exist_ok=True)
	bg = key_colour(sheet)
	print("key colour", bg)
	W, H = sheet.size
	cw, ch = W // cols, H // rows
	cellz = (large + 2) * 8
	zoom = Image.new("RGBA", (cols * cellz, rows * cellz),
		(204, 204, 204, 255))
	for i, name in enumerate(names):
		if name == "-":
			continue
		cx, cy = i % cols, i // cols
		cell = key(sheet.crop((cx * cw, cy * ch, (cx + 1) * cw,
			(cy + 1) * ch)), bg)
		l, t, r, b = bbox(cell)
		side = max(r - l, b - t)
		factor = 1.04
		for prefix, f in MARGIN.items():
			if name.startswith(prefix):
				factor = f
		side = int(side * factor)
		mx, my = (l + r) // 2, (t + b) // 2
		sq = Image.new("RGBA", (side, side), (0, 0, 0, 0))
		sq.paste(cell.crop((mx - side // 2, my - side // 2,
			mx - side // 2 + side, my - side // 2 + side)), (0, 0))
		if name.startswith("drawer_") or name.startswith("page_"):
			px = sq.load()
			for y in range(side):
				for x in range(side):
					pr, pg, pb, pa = px[x, y]
					if name.startswith("page_") and min(pr, pg, pb) > 150:
						continue	# keep the light button face
					px[x, y] = (int(pr * DARKEN), int(pg * DARKEN),
						int(pb * DARKEN), pa)
		report = []
		for size in sizes:
			ic = downscale(sq, size)
			report.append("%d:%d" % (size, strays(ic)))
			ic.save(os.path.join(out, "%s_%d.png" % (name, size)))
			with open(os.path.join(out, "%s_%d.bgra" % (name, size)),
					"wb") as f:
				f.write(to_bgra(ic))
			if size == large:
				big = ic.resize((size * 8, size * 8), Image.NEAREST)
				zoom.alpha_composite(big, (cx * cellz + 8, cy * cellz + 8))
		print("%-16s strays %s" % (name, " ".join(report)))
	zoom.save(os.path.join(out, "check_8x.png"))


if __name__ == "__main__":
	main()
