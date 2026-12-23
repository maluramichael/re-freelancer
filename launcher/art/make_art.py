# The picture on the front of the launcher's box: a ringed planet and a small ship of our own, drawn from shapes, so
# that the repository holds nothing of the game. Run after a change:
#   uv run --no-project --with pillow launcher/art/make_art.py
#   pwsh -File tools/make-icon.ps1 -Out <any.ico> -Png launcher/art/icon.png
import random
from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter

HERE = Path(__file__).resolve().parent
SCALE = 2  # drawn twice as large and scaled down, for smooth edges
W, H = 900, 1000
SKY_TOP, SKY_LOW = (6, 16, 24), (20, 72, 90)
ACCENT, PALE = (143, 224, 208), (228, 246, 242)
WARM, DUSK = (232, 160, 96), (116, 58, 72)


def pts(*points):
    return [(x * SCALE, y * SCALE) for x, y in points]


def mix(a, b, share):
    return tuple(round(x + (y - x) * share) for x, y in zip(a, b))


def sky(d, rng):
    for y in range(H):
        d.rectangle(pts((0, y), (W, y + 1)), fill=mix(SKY_TOP, SKY_LOW, (y / H) ** 1.6))
    for _ in range(420):
        x, y, r = rng.uniform(0, W), rng.uniform(0, H), rng.choice([0.7, 0.7, 1.1, 1.8])
        d.ellipse(pts((x - r, y - r), (x + r, y + r)), fill=mix(SKY_LOW, PALE, rng.uniform(0.35, 1)))


def ring(picture, centre, front):
    """The half of the ring behind the planet, or the half before it."""
    layer = Image.new("RGBA", picture.size, (0, 0, 0, 0))
    d = ImageDraw.Draw(layer)
    cx, cy = centre
    for i, (rx, width, colour) in enumerate([(392, 26, ACCENT), (352, 12, PALE), (322, 34, mix(ACCENT, SKY_LOW, 0.45))]):
        ry = rx * 0.27
        d.arc(pts((cx - rx, cy - ry), (cx + rx, cy + ry)), 0 if front else 180, 180 if front else 360,
              fill=colour + (255 - 30 * i,), width=width * SCALE)
    picture.alpha_composite(layer.rotate(14, resample=Image.BICUBIC, center=(cx * SCALE, cy * SCALE)))


def planet(picture, centre, radius):
    size = (radius * 2 * SCALE, radius * 2 * SCALE)
    body = Image.new("RGBA", size, DUSK + (255,))
    d = ImageDraw.Draw(body)
    rng = random.Random(7)
    y = 0
    while y < radius * 2:
        band = rng.randint(14, 46)
        d.rectangle(pts((0, y), (radius * 2, y + band)), fill=mix(DUSK, WARM, rng.random()) + (255,))
        y += band
    body = body.rotate(14, resample=Image.BICUBIC, expand=False, fillcolor=DUSK + (255,))
    shade = Image.new("L", size, 0)  # the night side, lower right
    ImageDraw.Draw(shade).ellipse(pts((-radius * 0.55, -radius * 0.6), (radius * 1.55, radius * 1.5)), fill=255)
    night = Image.new("RGBA", size, (10, 18, 30, 255))
    body = Image.composite(body, night, shade.filter(ImageFilter.GaussianBlur(radius * 0.22 * SCALE)))
    disc = Image.new("L", size, 0)
    ImageDraw.Draw(disc).ellipse((0, 0, size[0] - 1, size[1] - 1), fill=255)
    picture.paste(body, ((centre[0] - radius) * SCALE, (centre[1] - radius) * SCALE), disc)


def ship(d, x, y):
    def poly(points, fill):
        d.polygon(pts(*[(x + px, y + py) for px, py in points]), fill=fill)

    for dy, width in ((-9, 7), (13, 5)):  # two trails, fading towards the lower left
        for step in range(40):
            a, b = step / 40, (step + 1) / 40
            d.line(pts((x - 46 - 250 * a, y + dy + 92 * a), (x - 46 - 250 * b, y + dy + 92 * b)),
                   fill=mix(ACCENT, SKY_LOW, a), width=round(width * (1 - a) * SCALE) + 1)
    poly([(96, -38), (-34, -26), (-62, -2), (-10, 2)], PALE)  # upper wing
    poly([(96, -38), (-10, 2), (-52, 30), (2, 16)], mix(PALE, SKY_TOP, 0.35))  # lower wing
    poly([(96, -38), (-52, -4), (-44, 10)], (30, 52, 66))  # spine
    poly([(44, -26), (8, -18), (20, -12)], WARM)  # window


def main():
    rng = random.Random(2003)
    picture = Image.new("RGBA", (W * SCALE, H * SCALE))
    sky(ImageDraw.Draw(picture), rng)
    centre = (470, 590)
    ring(picture, centre, front=False)
    planet(picture, centre, 232)
    ring(picture, centre, front=True)
    d = ImageDraw.Draw(picture)
    d.ellipse(pts((150, 282), (226, 358)), fill=mix(PALE, SKY_LOW, 0.3))  # a moon
    d.ellipse(pts((168, 276), (244, 352)), fill=mix(SKY_TOP, SKY_LOW, 0.12))  # its night side
    ship(d, 560, 330)
    picture.convert("RGB").resize((W, H), Image.LANCZOS).save(HERE / "title.png", optimize=True)


if __name__ == "__main__":
    main()
