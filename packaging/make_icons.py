#!/usr/bin/env python3
"""Draws the icons (packaging/imweather-256.png and -48.png): a dark map with a radar's rain on it. Needs only the standard library:
python3 -I packaging/make_icons.py"""
import math, os, struct, zlib

def rain_colour(v):
    """v in 0..1: pale blue, green, yellow, orange, red, magenta (the weather scale)"""
    stops = [(0.0, (100, 140, 190)), (0.25, (70, 210, 130)), (0.5, (240, 220, 50)), (0.7, (245, 120, 30)), (0.85, (235, 50, 40)), (1.0, (220, 40, 200))]
    for (a, ca), (b, cb) in zip(stops, stops[1:]):
        if v <= b:
            t = (v - a) / (b - a)
            return tuple(ca[i] + (cb[i] - ca[i]) * t for i in range(3))
    return stops[-1][1]

def blob(x, y, cx, cy, rx, ry, angle):
    c, s = math.cos(angle), math.sin(angle)
    dx, dy = x - cx, y - cy
    u, v = (dx * c + dy * s) / rx, (-dx * s + dy * c) / ry
    return max(0.0, 1.0 - (u * u + v * v))

def pixel(x, y):
    """x, y in 0..1; returns (r, g, b, a)"""
    # a rounded square
    cx, cy, half, radius = 0.5, 0.5, 0.47, 0.18
    qx, qy = abs(x - cx) - (half - radius), abs(y - cy) - (half - radius)
    d = math.hypot(max(qx, 0), max(qy, 0)) + min(max(qx, qy), 0) - radius
    if d > 0:
        return (0, 0, 0, 0)
    water = (9, 22, 46)
    colour = list(water)
    # land: a coast running across
    coast = 0.52 + 0.10 * math.sin(x * 7.0) + 0.05 * math.sin(x * 17.0 + 1.0) - 0.35 * (x - 0.5)
    if y > coast:
        colour = [30, 40, 36]
        if abs(y - coast) < 0.012:
            colour = [150, 190, 175]
    elif abs(y - coast) < 0.012:
        colour = [150, 190, 175]
    # a road
    if abs(y - (0.78 - 0.25 * x)) < 0.008 and y > coast:
        colour = [205, 160, 75]
    # the rain: two cells, the strength falling off from the middle
    strength = max(blob(x, y, 0.40, 0.40, 0.30, 0.17, -0.5) * 0.85, blob(x, y, 0.66, 0.58, 0.17, 0.12, 0.4) * 1.0)
    if strength > 0.04:
        v = min(1.0, strength * 1.15)
        r, g, b = rain_colour(v)
        a = 0.35 + 0.55 * v
        colour = [colour[i] * (1 - a) + (r, g, b)[i] * a for i in range(3)]
    # a ring round the edge
    if -0.02 < d <= 0:
        colour = [colour[i] * 0.6 + 110 * 0.4 for i in range(3)]
    return (colour[0], colour[1], colour[2], 255)

def render(size, samples=3):
    rows = []
    for j in range(size):
        row = bytearray()
        for i in range(size):
            acc = [0.0, 0.0, 0.0, 0.0]
            for sj in range(samples):
                for si in range(samples):
                    r, g, b, a = pixel((i + (si + 0.5) / samples) / size, (j + (sj + 0.5) / samples) / size)
                    acc[0] += r * a; acc[1] += g * a; acc[2] += b * a; acc[3] += a
            n = samples * samples
            if acc[3] > 0:
                row += bytes((round(acc[0] / acc[3]), round(acc[1] / acc[3]), round(acc[2] / acc[3]), round(acc[3] / n)))
            else:
                row += bytes((0, 0, 0, 0))
        rows.append(bytes(row))
    return rows

def write_png(path, size, rows):
    def chunk(kind, data):
        body = kind + data
        return struct.pack(">I", len(data)) + body + struct.pack(">I", zlib.crc32(body) & 0xFFFFFFFF)
    raw = b"".join(b"\x00" + row for row in rows)
    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", size, size, 8, 6, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))

here = os.path.dirname(os.path.abspath(__file__))
for size, samples in ((256, 3), (48, 5)):
    write_png(os.path.join(here, f"imweather-{size}.png"), size, render(size, samples))
    print("wrote", f"imweather-{size}.png")
