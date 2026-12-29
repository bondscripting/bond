#!/usr/bin/env python3
"""Generates the Bond logo: a B made of two interlocked chain links.

This script is the logo's source. It needs only the Python 3 standard library.

    python3 util/logo/bondlogo.py -o ../bondscripting.github.io/img
    python3 util/logo/bondlogo.py -o out --preview out/preview.html --compare old_dir

Each image is fitted to its size: the proportions are scaled and then rounded to whole pixels, so
that horizontal edges are sharp and the space between the links never closes. The slant means that
the other edges are always antialiased.
"""

import argparse
import base64
import math
import os
import struct
import sys
import zlib
from collections import namedtuple
from functools import lru_cache
from itertools import accumulate
from multiprocessing import Pool


# ---- The recipe ----

# Horizontal shift per unit of y, which points down.
SLANT = -0.075

# upper, lower: height and width of each link.
# corner:       diameter of the outer corners on the left side. The right side is a semicircle.
# thickness:    thickness of the links.
# space:        width of the transparent space between the links.
Proportions = namedtuple("Proportions", "upper lower corner thickness space")

# A color is either (red, green, blue) or a vertical gradient, which is a (top, bottom) pair of colors.
# Each link's gradient spans that link. Going from light to dark makes the links differ where they cross.
#
# colors: colors of the upper and lower links.
# badge:  color of the rounded square behind the links, or None.
# height: height of the image that the base proportions are for.
# base:   the proportions, which are scaled to fit other sizes.
# small:  proportions for small images, which need their own to be legible, by image height.
Variant = namedtuple("Variant", "colors badge height base small")

WHITE = (0xFF, 0xFF, 0xFF)
BLACK = (0x00, 0x00, 0x00)
BLUE = ((0x4F, 0x92, 0xCF), (0x2F, 0x6A, 0xA6))
TURQUOISE = ((0x1A, 0x9B, 0xB4), (0x13, 0x70, 0x83))

VARIANTS = {
	# The main logo.
	"main": Variant((BLUE, TURQUOISE), None, 124,
		Proportions(upper=75, lower=80, corner=56, thickness=18, space=3), {
			16: Proportions(upper=10, lower=11, corner=4, thickness=2, space=1),
			24: Proportions(upper=14, lower=15, corner=8, thickness=3, space=1),
			32: Proportions(upper=19, lower=20, corner=12, thickness=4, space=1),
			40: Proportions(upper=24, lower=26, corner=17, thickness=5, space=2),
			48: Proportions(upper=29, lower=31, corner=22, thickness=7, space=2),
			56: Proportions(upper=34, lower=36, corner=25, thickness=8, space=2),
		}),
	# For icons, and for backgrounds that the main logo does not stand out on.
	"badge": Variant((WHITE, WHITE), BLUE, 156,
		Proportions(upper=75, lower=80, corner=56, thickness=18, space=3), {
			16: Proportions(upper=9, lower=10, corner=4, thickness=2, space=1),
			24: Proportions(upper=12, lower=13, corner=6, thickness=3, space=1),
			32: Proportions(upper=15, lower=16, corner=10, thickness=3, space=1),
			40: Proportions(upper=18, lower=19, corner=14, thickness=4, space=1),
			48: Proportions(upper=23, lower=25, corner=17, thickness=5, space=2),
			64: Proportions(upper=31, lower=33, corner=23, thickness=7, space=2),
		}),
}

# The links must have at least this contrast ratio with their background.
MIN_CONTRAST = 3.0

# Corner radius of the badge as a fraction of its size.
BADGE_RADIUS = 0.2

# File name, width, height, background color (None is transparent). The first is the scalable master.
LOGO_FILES = [
	("bond_logo.svg", 124, 124, None),
	("bond_logo_40x40.svg", 40, 40, None),
	("bond_logo_90x124.svg", 90, 124, None),
] + [("bond_logo_%dx%d.png" % (n, n), n, n, None) for n in range(16, 321, 8)] + [
	("bond_logo_90x124.png", 90, 124, None),
	("bond_logo_640x320.png", 640, 320, None),
	("bond_logo_320x320-white.png", 320, 320, WHITE),
	("bond_logo_640x320-white.png", 640, 320, WHITE),
]

BADGE_FILES = [("bond_logo_badge.svg", 156, 156, None)] + [
	("bond_logo_badge_%dx%d.png" % (n, n), n, n, None)
	for n in (16, 24, 32, 40, 48, 64, 96, 128, 180, 192, 256, 512)
]

FILES = {"main": LOGO_FILES, "badge": BADGE_FILES}

# The icon is made from the badge.
ICON_FILE = "favicon.ico"
ICON_SIZES = (16, 32, 48)

# Scan lines per pixel. Coverage along each scan line is exact.
SCANS = 16


# ---- Geometry ----
#
# Shapes are described before the slant is applied. The bottom of the upper link's opening is at
# y = 0, and the left side of both links is at x = 0.

class Outline:
	"""A square with a semicircular right side and rounded corners on the left side."""

	def __init__(self, x, y, size, corner):
		self.x = x
		self.y = y
		self.size = size
		self.radius = size / 2
		self.corner = max(corner, 0) / 2

	def inset(self, d):
		return Outline(self.x + d, self.y + d, self.size - 2 * d, 2 * (self.corner - d))

	def span(self, y):
		"""Returns the (left, right) extent at y, or None."""
		v = y - self.y
		if v <= 0 or v >= self.size:
			return None
		c = self.corner
		d = max(c - v, v - (self.size - c), 0)
		left = c - math.sqrt(max(c * c - d * d, 0))
		right = self.radius + math.sqrt(max(self.radius ** 2 - (v - self.radius) ** 2, 0))
		return self.x + left, self.x + right

	def path(self):
		x, y, s, r, c = self.x, self.y, self.size, self.radius, self.corner
		return path_data("M", x + c, y, "H", x + r, "A", r, r, 0, 0, 1, x + r, y + s, "H", x + c,
			*self.left_side())

	def left_side(self):
		"""The path from the bottom edge, up the left side, to the top edge."""
		x, y, s, c = self.x, self.y, self.size, self.corner
		if c == 0:
			return ["V", y, "Z"]
		return ["A", c, c, 0, 0, 1, x, y + s - c, "V", y + c, "A", c, c, 0, 0, 1, x + c, y, "Z"]

	def half_path(self, split, right):
		"""The path of the part to one side of x = split, which must cross the straight edges."""
		x, y, s, r, c = self.x, self.y, self.size, self.radius, self.corner
		assert x + c <= split <= x + r
		if right:
			return path_data("M", split, y, "H", x + r, "A", r, r, 0, 0, 1, x + r, y + s, "H", split, "Z")
		return path_data("M", split, y, "V", y + s, "H", x + c, *self.left_side())


class Logo:
	"""The logo fitted to an image. x and y are the coordinates of the image's top left corner."""

	def __init__(self, width, height, p, colors, badge=None, position=None, cut=None):
		self.colors = colors
		self.badge = badge
		self.badge_radius = BADGE_RADIUS * height
		self.width = width
		self.height = height
		self.p = p
		cut = p.space if cut is None else cut
		self.upper = Outline(0, p.thickness - p.upper, p.upper, p.corner)
		self.lower = Outline(0, -p.thickness - p.space, p.lower, p.corner)
		self.origin = p.lower / 2

		# Each link passes under the other on one side of the split. The space around the link on
		# top is cut out of the one below. The edges are only continuous if all of the outlines are
		# straight where they cross the split, so it can't be to the right of the smaller semicircle's
		# center.
		self.split = min(p.upper, p.lower) / 2
		t = p.thickness
		self.upper_cut = (self.lower.inset(-cut), self.lower.inset(t + cut), True)
		self.lower_cut = (self.upper.inset(-cut), self.upper.inset(t + cut), False)

		left, right, top, bottom = self.bounds()
		if position:
			self.x, self.y = position
		else:
			self.x = (left + right - width) / 2
			if not badge:
				self.x = round(self.x)
			self.y = math.floor((top + bottom - height) / 2)
			if (left < self.x or right > self.x + width or top < self.y or bottom > self.y + height):
				raise ValueError("the logo does not fit in %dx%d: %s" % (width, height, p))

	def shift(self, y):
		return SLANT * y - self.origin

	def bounds(self):
		lefts, rights = [], []
		for link in (self.upper, self.lower):
			for i in range(int(link.size * SCANS)):
				y = link.y + (i + 0.5) / SCANS
				left, right = link.span(y)
				lefts.append(left + self.shift(y))
				rights.append(right + self.shift(y))
		return min(lefts), max(rights), self.upper.y, self.lower.y + self.lower.size

	def spans(self, link, cut, y):
		"""Returns the (left, right) extents of the visible parts of a link at y."""
		outer, inner, right = cut
		spans = subtract([link.span(y)], link.inset(self.p.thickness).span(y))
		side = (self.split, math.inf) if right else (-math.inf, self.split)
		for hole in subtract([outer.span(y)], inner.span(y)):
			hole = (max(hole[0], side[0]), min(hole[1], side[1]))
			spans = subtract(spans, hole)
		return spans

	def link_coverage(self, link, cut):
		def spans(v):
			y = self.y + v
			offset = self.shift(y) - self.x
			return [(left + offset, right + offset) for left, right in self.spans(link, cut, y)]

		return self.coverage(spans)

	def badge_coverage(self):
		def spans(v):
			r = self.badge_radius
			d = max(r - v, v - (self.height - r), 0)
			left = r - math.sqrt(r * r - d * d)
			return [(left, self.width - left)]

		return self.coverage(spans if self.badge else lambda v: [])

	def coverage(self, spans):
		"""Returns rows of the fraction of each pixel that is covered by spans(y)."""
		rows = []
		for j in range(self.height):
			partial = [0.0] * (self.width + 1)
			# Fully covered runs are stored as +1 where they start and -1 where they end.
			steps = [0] * (self.width + 1)
			for k in range(SCANS):
				for left, right in spans(j + (k + 0.5) / SCANS):
					first, last = math.floor(left), math.floor(right)
					steps[first] += 1
					steps[last] -= 1
					partial[first] -= left - first
					partial[last] += right - last
			rows.append([(a + b) / SCANS for a, b in zip(partial, accumulate(steps[:-1]))])
		return rows

	def pixels(self, background=None):
		"""Returns the image as RGBA bytes."""
		@lru_cache(maxsize=None)
		def blend(a, b, c, upper, lower, badge):
			parts = [(a, upper), (b, lower)]
			if badge:
				parts.append((max(c - a - b, 0), badge))
			if background:
				parts.append((max(1 - sum(weight for weight, _ in parts), 0), background))
			alpha = sum(weight for weight, _ in parts)
			if round(alpha * 255) == 0:
				return bytes(4)
			rgb = [round(sum(w * color[i] for w, color in parts) / alpha) for i in range(3)]
			return bytes(min(max(v, 0), 255) for v in (*rgb, round(alpha * 255)))

		layers = (self.link_coverage(self.upper, self.upper_cut),
			self.link_coverage(self.lower, self.lower_cut), self.badge_coverage())
		result = []
		for j, rows in enumerate(zip(*layers)):
			y = self.y + j + 0.5
			colors = [color_at(color, (y - link.y) / link.size)
				for color, link in zip(self.colors, (self.upper, self.lower))]
			colors.append(self.badge and color_at(self.badge, (j + 0.5) / self.height))
			result += [blend(*pixel, *colors) for pixel in zip(*rows)]
		return b"".join(result)

	def svg(self):
		w, h = self.width, self.height
		prefix = "bond-badge" if self.badge else "bond"
		matrix = "1 0 %s 1 %s %s" % (number(SLANT), number(-self.origin - self.x), number(-self.y))
		lines = [
			'<svg xmlns="http://www.w3.org/2000/svg" width="%d" height="%d" viewBox="0 0 %d %d">'
				% (w, h, w, h),
			'<title>Bond</title>',
			'<!-- Generated by util/logo/bondlogo.py in the Bond repository. -->',
			'<defs>',
		]
		# The clip path is everything except the cut. The even-odd rule makes the holes.
		m = 2 * max(w, h)
		everything = path_data("M", -m, -m, "H", m, "V", m, "H", -m, "Z")
		for name, (outer, inner, right) in (("upper", self.upper_cut), ("lower", self.lower_cut)):
			lines.append('<clipPath id="%s-%s"><path clip-rule="evenodd" d="%s%s%s"/></clipPath>' % (
				prefix, name, everything, outer.half_path(self.split, right), inner.half_path(self.split, right)))
		fills = {}
		for name, color, top, bottom in (
				("upper", self.colors[0], self.upper.y, self.upper.y + self.upper.size),
				("lower", self.colors[1], self.lower.y, self.lower.y + self.lower.size),
				("square", self.badge, 0, h)):
			if not color:
				continue
			if not is_gradient(color):
				fills[name] = hex_color(color)
				continue
			fills[name] = "url(#%s-%s-fill)" % (prefix, name)
			lines.append('<linearGradient id="%s-%s-fill" gradientUnits="userSpaceOnUse" x1="0" y1="%s" x2="0" y2="%s">'
				'<stop stop-color="%s"/><stop offset="1" stop-color="%s"/></linearGradient>' % (
				prefix, name, number(top), number(bottom), hex_color(color[0]), hex_color(color[1])))
		lines.append('</defs>')
		if self.badge:
			lines.append('<rect width="%d" height="%d" rx="%s" fill="%s"/>' % (
				w, h, number(self.badge_radius), fills["square"]))
		lines.append('<g transform="matrix(%s)" fill-rule="evenodd">' % matrix)
		for name, link in (("upper", self.upper), ("lower", self.lower)):
			lines.append('<path fill="%s" clip-path="url(#%s-%s)" d="%s%s"/>' % (
				fills[name], prefix, name, link.path(), link.inset(self.p.thickness).path()))
		lines += ['</g>', '</svg>', '']
		return "\n".join(lines)


def subtract(spans, hole):
	if hole is None or hole[0] >= hole[1]:
		return [s for s in spans if s]
	result = []
	for span in spans:
		if span:
			result += [(span[0], min(span[1], hole[0])), (max(span[0], hole[1]), span[1])]
	return [s for s in result if s[0] < s[1]]


def fit(variant, width, height):
	"""Fits a variant of the logo to an image size."""
	v = VARIANTS[variant]
	p = v.small.get(height)
	if not p:
		p = Proportions(*(max(round(n * height / v.height), 1) for n in v.base))
		# Give the badge equal margins above and below the links.
		if v.badge and (height - (p.upper + p.lower - 2 * p.thickness - p.space)) % 2:
			p = p._replace(lower=p.lower + (-1 if p.lower - p.upper > 1 else 1))
	return Logo(width, height, p, v.colors, v.badge)


# ---- Colors ----

def is_gradient(color):
	return isinstance(color[0], tuple)


def color_at(color, position):
	"""Returns the color at a position from 0 (top) to 1 (bottom)."""
	if not is_gradient(color):
		return color
	position = min(max(position, 0), 1)
	return tuple(a + (b - a) * position for a, b in zip(*color))


def contrast(a, b):
	"""Returns the WCAG contrast ratio of two colors."""
	def luminance(color):
		linear = [v / 12.92 if v <= 0.04045 else ((v + 0.055) / 1.055) ** 2.4
			for v in (c / 255 for c in color)]
		return 0.2126 * linear[0] + 0.7152 * linear[1] + 0.0722 * linear[2]

	low, high = sorted((luminance(a), luminance(b)))
	return (high + 0.05) / (low + 0.05)


# ---- File formats ----

def number(v):
	text = ("%.4f" % v).rstrip("0").rstrip(".")
	return "0" if text == "-0" else text


def hex_color(color):
	return "#%02X%02X%02X" % color


def path_data(*items):
	return " ".join(i if isinstance(i, str) else number(i) for i in items)


def png(width, height, pixels):
	def chunk(kind, data):
		return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))

	stride = width * 4
	rows = b"".join(b"\0" + pixels[j * stride:(j + 1) * stride] for j in range(height))
	return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0))
		+ chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b""))


def ico(images):
	"""Packs (size, PNG data) pairs into an icon."""
	header = struct.pack("<HHH", 0, 1, len(images))
	offset = len(header) + 16 * len(images)
	body = b""
	for size, data in images:
		header += struct.pack("<BBBBHHII", size, size, 0, 0, 1, 32, len(data), offset + len(body))
		body += data
	return header + body


# ---- Preview ----

def preview(files, compare):
	def image(data, kind, width, zoom=1):
		return '<img width="%d" style="image-rendering:%s" src="data:image/%s;base64,%s">' % (
			width * zoom, "pixelated" if zoom > 1 else "auto", kind, base64.b64encode(data).decode())

	def row(content):
		return '<div class="row">%s</div>' % "".join(
			'<div class="panel" style="background:%s">%s</div>' % (color, content)
			for color in ("#FFFFFF", "#F0F0F0", "#101010", "#000000"))

	out = ['<!DOCTYPE html><html lang="en"><meta charset="utf-8"><title>Bond logo preview</title><style>'
		'body{font-family:sans-serif;margin:24px;background:#C8C8C8;color:#101010}'
		'.row{display:flex;flex-wrap:wrap;margin-bottom:12px}.panel{padding:16px}'
		'.panel img{margin-right:12px;vertical-align:middle}</style><h1>Bond logo preview</h1>']
	if compare:
		out.append('<p>Where there are two images, the old one is on the left.</p>')
	for (name, width, _, background), data in files:
		if background:
			continue
		images = [data]
		path = os.path.join(compare, name) if compare else ""
		if os.path.isfile(path):
			with open(path, "rb") as f:
				images.insert(0, f.read())
		kind = "svg+xml" if name.endswith(".svg") else "png"
		zooms = (6, 1) if kind == "png" and width <= 40 else (1,)
		out.append('<h2>%s</h2>' % name)
		out.append(row("".join(image(d, kind, width, zoom) for zoom in zooms for d in images)))
	return "\n".join(out).encode()


# ---- Main ----

def check_contrast(variant):
	def ends(color):
		return color if is_gradient(color) else (color,)

	v = VARIANTS[variant]
	for color in (end for link in v.colors for end in ends(link)):
		for background in (ends(v.badge) if v.badge else (WHITE, BLACK)):
			ratio = contrast(color, background)
			if ratio < MIN_CONTRAST:
				sys.exit("%s has a contrast ratio of only %.2f on %s."
					% (hex_color(color), ratio, hex_color(background)))


def render(job):
	variant, (name, width, height, background) = job
	logo = fit(variant, width, height)
	if name.endswith(".svg"):
		return logo.svg().encode()
	return png(width, height, logo.pixels(background))


def main():
	parser = argparse.ArgumentParser(description="Generate the Bond logo.")
	parser.add_argument("-o", "--output", required=True, help="output directory")
	parser.add_argument("--preview", metavar="FILE", help="also write an HTML preview")
	parser.add_argument("--compare", metavar="DIR", help="show the images in DIR in the preview")
	args = parser.parse_args()

	for variant in VARIANTS:
		check_contrast(variant)

	jobs = [(variant, spec) for variant in VARIANTS for spec in FILES[variant]]
	icon_jobs = [("badge", (ICON_FILE, n, n, None)) for n in ICON_SIZES]
	with Pool(min(4, os.cpu_count() or 1)) as pool:
		images = pool.map(render, jobs + icon_jobs, chunksize=1)

	files = [(spec, data) for (_, spec), data in zip(jobs, images)]
	# The preview is built first because --compare may name the output directory.
	page = preview(files, args.compare) if args.preview else None
	icon = ico(list(zip(ICON_SIZES, images[len(jobs):])))
	files.append(((ICON_FILE, None, None, None), icon))

	os.makedirs(args.output, exist_ok=True)
	for spec, data in files:
		with open(os.path.join(args.output, spec[0]), "wb") as f:
			f.write(data)
	if page:
		with open(args.preview, "wb") as f:
			f.write(page)


if __name__ == "__main__":
	main()
