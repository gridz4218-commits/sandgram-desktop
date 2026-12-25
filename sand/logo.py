"""Draws the Sandgram logo (a planet of sand with a message tail) into Resources/art."""
import os

import cv2
import numpy as np
from PIL import Image

S = 2048

def dots(im, x, y, light, radius):
    for X, Y, A, Q in zip(x, y, light, radius):
        cv2.circle(im, (int(X * 16), int(Y * 16)), int(Q * 16), float(A), -1, cv2.LINE_AA, 4)

def draw(small):
    rs = np.random.default_rng(4)
    im = np.zeros((S, S), np.uint8)
    c, n, q = S / 2, 2600 if small else 9000, 2.1 if small else 1
    a = rs.random(n * 3) * 6.283
    r = 0.30 * np.sqrt(rs.random(n * 3) ** 0.42)
    m = n // 5
    t = rs.random(m)
    w = (1 - t) ** 1.2 * 0.075
    X = np.r_[np.cos(a) * r, -0.17 - t * 0.13 + rs.normal(0, 1, m) * w * 0.5]
    Y = np.r_[np.sin(a) * r, 0.20 + t * 0.135 + rs.normal(0, 1, m) * w * 0.35]
    tilt, k = -0.30, n * 3
    b = rs.random(k) * 6.283
    R = 0.37 + np.abs(rs.normal(0, 0.042, k))
    u, v = np.cos(b) * R * 1.08, np.sin(b) * R * 0.27
    rx, ry = u * np.cos(tilt) - v * np.sin(tilt), u * np.sin(tilt) + v * np.cos(tilt)
    px, py = X * np.cos(-tilt) - Y * np.sin(-tilt), X * np.sin(-tilt) + Y * np.cos(-tilt)
    e = np.sqrt((px / 1.08) ** 2 + (py / 0.27) ** 2)
    keep = ~((py > 0) & (e > 0.325) & (e < 0.50))
    X, Y = X[keep], Y[keep]
    dots(im, c + X * S, c + Y * S, 120 + 135 * rs.random(len(X)), (1.9 + 2.6 * rs.random(len(X))) * q)
    ok = (v > 0) | (rx ** 2 + ry ** 2 > 0.312 ** 2)
    rx, ry = rx[ok], ry[ok]
    dots(im, c + rx * S, c + ry * S, 110 + 145 * rs.random(len(rx)), (1.8 + 2.4 * rs.random(len(rx))) * q)
    return im

def icon(im, size, margin):
    inner = max(1, round(size * (1 - 2 * margin)))
    grains = cv2.convertScaleAbs(cv2.resize(im, (inner, inner), interpolation=cv2.INTER_AREA), alpha=1.25)
    big = np.zeros((inner * 4, inner * 4), np.uint8)
    R, end = int(inner * 4 * 0.224), inner * 4
    cv2.rectangle(big, (R, 0), (end - R, end), 255, -1)
    cv2.rectangle(big, (0, R), (end, end - R), 255, -1)
    for x in (R, end - R):
        for y in (R, end - R):
            cv2.circle(big, (x, y), R, 255, -1)
    alpha = cv2.resize(big, (inner, inner), interpolation=cv2.INTER_AREA)
    gray = np.maximum(grains, 10)
    tile = Image.fromarray(np.dstack([gray, gray, gray, alpha]), 'RGBA')
    result = Image.new('RGBA', (size, size))
    result.paste(tile, ((size - inner) // 2, (size - inner) // 2))
    return result

def save(art):
    full, small = draw(False), draw(True)
    pick = lambda size: full if size > 192 else small
    for size in (16, 32, 48, 64, 128, 256, 512):
        icon(pick(size), size, 0.04).save(os.path.join(art, f'icon{size}.png'))
        icon(pick(size * 2), size * 2, 0.04).save(os.path.join(art, f'icon{size}@2x.png'))
    icon(full, 256, 0.06).save(os.path.join(art, 'logo_256.png'))
    icon(full, 256, 0).save(os.path.join(art, 'logo_256_no_margin.png'))
    sizes = (256, 48, 32, 24, 16)
    images = [icon(pick(s), s, 0.02) for s in sizes]
    images[0].save(os.path.join(art, 'icon256.ico'), sizes=[(s, s) for s in sizes], append_images=images[1:])
