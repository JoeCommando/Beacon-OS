#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Beacon: cut the Grok window-control glyph sheet (grok_raw/
# decorator_glyphs_sheet_v1.jpg) into the WarpDecorator glyphs.
#
# The sheet is pixel art drawn with ~8.7 px "big pixels" on magenta. Each
# glyph is sampled back onto its own art-pixel grid (the 2x set), then halved
# with max pooling, so 1-pixel lines stay 1 pixel (the 1x set). The
# decorator uses 1x for normal title bars and 2x for big fonts.
#
# Outputs: decorator_v1/*.png (preview, magenta key kept) and
# src/add-ons/decorators/WarpDecorator/WarpGlyphs.h (B_RGBA32 data).
#   python3 -I cut_decorator_glyphs.py
import os
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
TOP = os.path.normpath(os.path.join(HERE, "..", "..", ".."))
SHEET = os.path.join(HERE, "grok_raw", "decorator_glyphs_sheet_v1.jpg")
OUT = os.path.join(HERE, "decorator_v1")
HEADER = os.path.join(TOP, "src", "add-ons", "decorators", "WarpDecorator",
	"WarpGlyphs.h")

# (name, row, column, art pixels across, colour glyph)
GLYPHS = [
	("hide", 0, 0, 10, False),
	("minimize", 0, 1, 20, False),
	("maximize", 0, 2, 20, False),
	("restore", 1, 0, 17, False),
	("close", 1, 1, 20, False),
	("sysmenu", 1, 2, 20, True),
]


# black, light grey, title blue, highlight blue, white, dark grey
PALETTE = [(0, 0, 0), (204, 204, 204), (16, 48, 160), (96, 128, 208),
	(255, 255, 255), (128, 128, 128)]


def is_magenta(p):
	return p[0] > 170 and p[2] > 170 and p[1] < 120


def bbox(im, x0, y0, x1, y1):
	xs, ys = [], []
	for y in range(y0, y1):
		for x in range(x0, x1):
			if not is_magenta(im.getpixel((x, y))):
				xs.append(x)
				ys.append(y)
	return min(xs), min(ys), max(xs) + 1, max(ys) + 1


def sample(im, box, n, colour):
	bx0, by0, bx1, by1 = box
	w, h = bx1 - bx0, by1 - by0
	pitch = w / float(n)
	rows = max(1, int(round(h / pitch)))
	pitchY = h / float(rows)
	out = Image.new("RGBA", (n, rows), (255, 0, 255, 0))
	for j in range(rows):
		for i in range(n):
			# average a small window at the big pixel's centre
			cx = bx0 + (i + 0.5) * pitch
			cy = by0 + (j + 0.5) * pitchY
			acc = [0, 0, 0]
			cnt = 0
			for dy in (-2, 0, 2):
				for dx in (-2, 0, 2):
					p = im.getpixel((int(cx + dx), int(cy + dy)))
					acc = [a + b for a, b in zip(acc, p)]
					cnt += 1
			p = tuple(a // cnt for a in acc)
			if is_magenta(p):
				continue
			if not colour:
				out.putpixel((i, j), (0, 0, 0, 255))
			else:
				# snap to a small fixed palette to drop JPEG noise
				q = min(PALETTE, key=lambda c: sum((a - b) ** 2
					for a, b in zip(c, p)))
				out.putpixel((i, j), q + (255,))
	return out


def runs_of(lines):
	runs = []
	for line in lines:
		if runs and runs[-1][0] == line:
			runs[-1][1] += 1
		else:
			runs.append([line, 1])
	return runs


def decimate(img, target=None):
	# Shrink by scaling each run of identical rows (then columns) to about
	# half its length, at least 1, so 1-pixel lines and nested outlines
	# survive and thick lines get thinner. None if that can't reach the
	# target size (diagonals: no repeated rows).
	if target is None:
		target = ((img.width + 1) // 2, (img.height + 1) // 2)

	def squeeze(lines, want):
		runs = runs_of(lines)
		scale = want / float(len(lines))
		for r in runs:
			r[1] = max(1, int(round(r[1] * scale)))
		total = sum(r[1] for r in runs)
		while total > want:
			longest = max(runs, key=lambda r: r[1])
			if longest[1] < 2:
				return None
			longest[1] -= 1
			total -= 1
		while total < want:
			max(runs, key=lambda r: r[1])[1] += 1
			total += 1
		out = []
		for line, n in runs:
			out.extend([line] * n)
		return out

	rows = [[img.getpixel((x, y)) for x in range(img.width)]
		for y in range(img.height)]
	rows = squeeze(rows, target[1])
	if rows is None:
		return None
	cols = [[rows[y][x] for y in range(len(rows))] for x in range(img.width)]
	cols = squeeze(cols, target[0])
	if cols is None:
		return None
	out = Image.new("RGBA", (len(cols), len(cols[0])))
	for x, col in enumerate(cols):
		for y, p in enumerate(col):
			out.putpixel((x, y), p)
	return out


def pool_half(img, colour):
	if not colour:
		dec = decimate(img)
		if dec is not None:
			return dec
	# try both pooling phases on each axis; keep the one with the fewest
	# opaque pixels, i.e. the one that merges the fewest separate lines
	best = None
	for ox in (0, 1):
		for oy in (0, 1):
			pad = Image.new("RGBA", (img.width + ox, img.height + oy),
				(255, 0, 255, 0))
			pad.paste(img, (ox, oy))
			res = _pool_half(pad, colour)
			count = sum(1 for p in res.getdata() if p[3] > 0)
			if best is None or count < best[0]:
				best = (count, res)
	return best[1]


def _pool_half(img, colour):
	w, h = img.size
	nw, nh = (w + 1) // 2, (h + 1) // 2
	out = Image.new("RGBA", (nw, nh), (255, 0, 255, 0))
	for j in range(nh):
		for i in range(nw):
			px = [img.getpixel((x, y)) for x in (2 * i, 2 * i + 1)
				for y in (2 * j, 2 * j + 1) if x < w and y < h]
			opaque = [p for p in px if p[3] > 0]
			if not opaque:
				continue
			if colour:
				# darkest opaque pixel keeps outlines
				opaque.sort(key=lambda p: p[0] + p[1] + p[2])
				out.putpixel((i, j), opaque[0] if len(opaque) < 4
					else opaque[len(opaque) // 2])
			else:
				out.putpixel((i, j), (0, 0, 0, 255))
	return out


def c_array(name, img):
	w, h = img.size
	vals = []
	for y in range(h):
		for x in range(w):
			r, g, b, a = img.getpixel((x, y))
			# B_RGBA32 is B, G, R, A in memory
			vals.append("0x%02x,0x%02x,0x%02x,0x%02x" % (b, g, r, a))
	lines = []
	for y in range(h):
		lines.append("\t" + ", ".join(vals[y * w:(y + 1) * w]) + ",")
	return ("static const int32 k%sWidth = %d;\nstatic const int32 k%sHeight"
		" = %d;\nstatic const uint8 k%sBits[] = {\n%s\n};\n") % (name, w,
		name, h, name, "\n".join(lines))


def main():
	im = Image.open(SHEET).convert("RGB")
	W, H = im.size
	cw, ch = W // 3, H // 2
	os.makedirs(OUT, exist_ok=True)
	parts = []
	for name, r, c, n, colour in GLYPHS:
		box = bbox(im, c * cw + 12, r * ch + 12, (c + 1) * cw - 12,
			(r + 1) * ch - 12)
		big = sample(im, box, n, colour)
		if name == "sysmenu":
			small = decimate(big, (16, 16)) or pool_half(big, colour)
		else:
			small = pool_half(big, colour)
		for img, tag in ((big, "2x"), (small, "1x")):
			prev = Image.new("RGB", img.size, (255, 0, 255))
			prev.paste(img, mask=img.split()[3])
			prev.save(os.path.join(OUT, "%s_%s.png" % (name, tag)))
		cname = name.capitalize()
		parts.append(c_array(cname + "1x", small))
		parts.append(c_array(cname + "2x", big))
		print(name, "2x", big.size, "1x", small.size)

	with open(HEADER, "w") as f:
		f.write("/*\n * Copyright 2026, The Beacon Project.\n"
			" * Distributed under the terms of the MIT License.\n *\n"
			" * GENERATED by data/artwork/beacon-warp/cut_decorator_glyphs.py"
			" from\n * grok_raw/decorator_glyphs_sheet_v1.jpg (Grok image_gen"
			" art, see credit_log.txt).\n * Do not edit by hand.\n */\n"
			"#ifndef WARP_GLYPHS_H\n#define WARP_GLYPHS_H\n\n"
			"#include <SupportDefs.h>\n\n")
		f.write("\n".join(parts))
		f.write("\n#endif\t// WARP_GLYPHS_H\n")


main()
