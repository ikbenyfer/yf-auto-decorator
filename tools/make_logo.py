"""Draws logo.png and the menu button: the spiral of the editor button, in red."""
import math
from PIL import Image, ImageChops, ImageDraw, ImageFilter

N = 1344


def disc(x, y, r):
    m = Image.new("L", (N, N), 0)
    ImageDraw.Draw(m).ellipse([x - r, y - r, x + r, y + r], fill=255)
    return m


def gradient(top, bottom):
    g = Image.new("RGBA", (1, N))
    for y in range(N):
        g.putpixel((0, y), tuple(int(a + (b - a) * y / N) for a, b in zip(top, bottom)) + (255,))
    return g.resize((N, N))


c = N / 2
out = Image.new("RGBA", (N, N), (0, 0, 0, 0))
out.paste((0, 0, 0, 255), mask=disc(c, c, 660))
out.paste((255, 255, 255, 255), mask=disc(c, c, 636))
out.paste((70, 0, 8, 255), mask=disc(c, c, 590))
out.paste(gradient((255, 92, 84), (168, 0, 22)), mask=disc(c, c, 566))
shine = ImageChops.subtract(disc(c, c, 540), disc(c, c + 70, 560)).filter(ImageFilter.GaussianBlur(10))
out.paste((255, 190, 180, 255), mask=shine.point(lambda v: v * 0.6))

# Crescents that get smaller while they turn inwards
swirl = Image.new("RGBA", (N, N), (0, 0, 0, 0))
for i in range(8):
    size = 410 * 0.79 ** i
    turn = math.radians(215 + 62 * i)
    move = size * 0.24
    x, y = c + (410 - size) * 0.12 * math.cos(turn), c + (410 - size) * 0.12 * math.sin(turn)
    part = ImageChops.subtract(disc(x, y, size), disc(x - move * math.cos(turn), y - move * math.sin(turn), size * 0.93))
    layer = Image.new("RGBA", (N, N), (255, 255, 255, 0))
    layer.putalpha(part.point(lambda v: int(v * 0.82)))
    swirl.alpha_composite(layer)
shadow = Image.new("RGBA", (N, N), (60, 0, 8, 0))
shadow.putalpha(swirl.getchannel("A").filter(ImageFilter.GaussianBlur(14)).point(lambda v: int(v * 0.7)))
out.alpha_composite(shadow, (0, 12))
out.alpha_composite(swirl)
out.resize((336, 336), Image.LANCZOS).save("logo.png")
out.resize((192, 192), Image.LANCZOS).save("resources/menu-button.png")


# The Deco Block: the same spiral on a square
def square(inset, radius):
    m = Image.new("L", (N, N), 0)
    ImageDraw.Draw(m).rounded_rectangle([inset, inset, N - inset, N - inset], radius, fill=255)
    return m


block = Image.new("RGBA", (N, N), (0, 0, 0, 0))
block.paste((0, 0, 0, 255), mask=square(0, 90))
block.paste((255, 255, 255, 255), mask=square(40, 70))
block.paste(gradient((255, 92, 84), (168, 0, 22)), mask=square(100, 30))
block.alpha_composite(shadow, (0, 12))
block.alpha_composite(swirl)
block.resize((120, 120), Image.LANCZOS).save("resources/deco-block.png")


# Deco Slopes and the Deco Half Block: the same colours in the shape of the object
def shape(width, height, corners, name):
    k = 4
    size = (width * k, height * k)
    out = Image.new("RGBA", size, (0, 0, 0, 0))
    colours = [(0, 0, 0), (255, 255, 255), (214, 34, 44)]
    cx, cy = sum(x for x, _ in corners) / len(corners), sum(y for _, y in corners) / len(corners)
    mask = Image.new("L", size, 0)
    ImageDraw.Draw(mask).polygon([(x * k, y * k) for x, y in corners], fill=255)
    for i, colour in enumerate(colours):
        out.paste(colour + (255,), mask=mask)
        mask = mask.filter(ImageFilter.MinFilter(4 * k * (1 + i) // 2 * 2 + 1))
        border = ImageDraw.Draw(mask)
        border.rectangle([0, 0, size[0] - 1, size[1] - 1], outline=0, width=2 * k * (1 + i))
    logo = swirl.resize((int(min(width, height) * k * 0.62),) * 2, Image.LANCZOS)
    layer = Image.new("RGBA", size, (0, 0, 0, 0))
    layer.paste(logo, (int(cx * k - logo.width / 2), int(cy * k - logo.height / 2)))
    out.alpha_composite(layer)
    out.resize((width, height), Image.LANCZOS).save(f"resources/{name}.png")


shape(120, 120, [(0, 120), (120, 120), (120, 0)], "deco-slope")
shape(240, 120, [(0, 120), (240, 120), (240, 0)], "deco-slope-wide")
shape(120, 54, [(0, 0), (120, 0), (120, 54), (0, 54)], "deco-half")
shape(120, 120, [(0, 120), (120, 120), (60, 0)], "deco-spike")
shape(120, 54, [(0, 54), (120, 54), (60, 0)], "deco-spike-half")
