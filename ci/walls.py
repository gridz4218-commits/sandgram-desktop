"""Two desktop pictures for the film, drawn here."""
import math
import random
import sys

from PIL import Image, ImageDraw, ImageFilter

W, H = 1920, 1200


def sky(stops):
    line = Image.new('RGB', (1, H))
    for y in range(H):
        k = y / (H - 1) * (len(stops) - 1)
        i = min(int(k), len(stops) - 2)
        t = k - i
        line.putpixel((0, y), tuple(int(a + (b - a) * t) for a, b in zip(stops[i], stops[i + 1])))
    return line.resize((W, H))


def hills(picture, base, high, color, seed):
    random.seed(seed)
    waves = [(random.uniform(.6, 3.4), random.uniform(0, 6.3), random.uniform(.2, 1)) for _ in range(5)]
    total = sum(w[2] for w in waves)
    top = [(x, base - high * sum(math.sin(x / W * f * 6.28 + p) * a for f, p, a in waves) / total) for x in range(0, W + 8, 8)]
    ImageDraw.Draw(picture).polygon([(0, H)] + top + [(W, H)], fill=color)


def glow(picture, x, y, r, color, blur):
    layer = Image.new('RGB', (W, H))
    ImageDraw.Draw(layer).ellipse((x - r, y - r, x + r, y + r), fill=color)
    layer = layer.filter(ImageFilter.GaussianBlur(blur))
    from PIL import ImageChops
    return ImageChops.screen(picture, layer)


one = sky([(28, 22, 78), (122, 44, 128), (238, 92, 104), (255, 182, 110)])
one = glow(one, 1180, 690, 260, (200, 110, 50), 120)
one = glow(one, 1180, 690, 92, (255, 236, 190), 3)
hills(one, 820, 90, (126, 52, 104), 3)
hills(one, 930, 110, (78, 34, 88), 8)
hills(one, 1060, 90, (34, 18, 54), 5)
one.save(sys.argv[1] + '/glass1.jpg', quality=94)

two = sky([(4, 12, 34), (6, 34, 58), (10, 70, 84), (16, 96, 92)])
for i in range(7):
    two = glow(two, 220 + i * 250, 330 + int(90 * math.sin(i * 1.3)), 120, (24, 190 - i * 14, 120 + i * 16), 90)
dots = ImageDraw.Draw(two)
random.seed(4)
for _ in range(420):
    x, y, c = random.randrange(W), random.randrange(700), random.randrange(90, 240)
    dots.point((x, y), fill=(c, c, c))
hills(two, 900, 130, (8, 44, 60), 11)
hills(two, 1020, 110, (5, 26, 40), 14)
two.save(sys.argv[1] + '/glass2.jpg', quality=94)
