from pathlib import Path
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parent
OUT = ROOT / "SD_ASSETS" / "MiniOS" / "assets" / "icons"
OUT.mkdir(parents=True, exist_ok=True)

S = 4
SIZE = 56


def canvas():
    return Image.new("RGBA", (SIZE * S, SIZE * S), (0, 0, 0, 0))


def save(image, name):
    image.resize((SIZE, SIZE), Image.Resampling.LANCZOS).save(OUT / name, "PNG")


def weather_icon():
    im = canvas()
    d = ImageDraw.Draw(im)
    k = S
    cyan = (40, 196, 255, 255)
    blue = (37, 115, 255, 255)
    yellow = (255, 204, 47, 255)
    white = (240, 248, 255, 255)

    d.ellipse((32*k, 4*k, 50*k, 22*k), fill=yellow)
    for x1, y1, x2, y2 in ((41,0,41,4),(41,22,41,26),(27,13,31,13),(51,13,55,13),(31,3,34,6),(48,20,51,23),(49,4,52,7)):
        d.line((x1*k,y1*k,x2*k,y2*k), fill=yellow, width=2*k)

    d.ellipse((8*k, 20*k, 34*k, 44*k), fill=cyan)
    d.ellipse((23*k, 14*k, 47*k, 43*k), fill=white)
    d.ellipse((33*k, 23*k, 52*k, 43*k), fill=cyan)
    d.rounded_rectangle((8*k, 31*k, 52*k, 46*k), radius=7*k, fill=blue)
    d.line((18*k, 48*k, 15*k, 54*k), fill=cyan, width=3*k)
    d.line((30*k, 48*k, 27*k, 54*k), fill=cyan, width=3*k)
    d.line((42*k, 48*k, 39*k, 54*k), fill=cyan, width=3*k)
    return im


def sound_icon():
    im = canvas()
    d = ImageDraw.Draw(im)
    k = S
    cyan = (43, 199, 255, 255)
    blue = (46, 113, 255, 255)
    white = (239, 248, 255, 255)

    d.rounded_rectangle((5*k, 20*k, 18*k, 38*k), radius=3*k, fill=blue)
    d.polygon(((18*k,20*k),(34*k,9*k),(34*k,49*k),(18*k,38*k)), fill=white)
    d.arc((28*k, 15*k, 47*k, 43*k), start=-64, end=64, fill=cyan, width=3*k)
    d.arc((31*k, 8*k, 55*k, 50*k), start=-63, end=63, fill=blue, width=3*k)
    return im


def calendar_icon():
    im = canvas()
    d = ImageDraw.Draw(im)
    k = S
    cyan = (39, 192, 255, 255)
    blue = (49, 111, 255, 255)
    white = (242, 248, 255, 255)
    red = (255, 77, 91, 255)
    dark = (20, 39, 66, 255)

    d.rounded_rectangle((6*k, 9*k, 50*k, 52*k), radius=7*k, fill=white)
    d.rounded_rectangle((6*k, 9*k, 50*k, 23*k), radius=7*k, fill=blue)
    d.rectangle((6*k, 17*k, 50*k, 24*k), fill=cyan)
    d.rounded_rectangle((14*k, 4*k, 19*k, 15*k), radius=2*k, fill=white)
    d.rounded_rectangle((37*k, 4*k, 42*k, 15*k), radius=2*k, fill=white)
    for row in range(2):
        for col in range(4):
            x = (13 + col * 9) * k
            y = (29 + row * 9) * k
            color = red if (row == 1 and col == 2) else dark
            d.rounded_rectangle((x, y, x + 5*k, y + 5*k), radius=k, fill=color)
    return im


save(weather_icon(), "weather.png")
save(sound_icon(), "sound.png")
save(calendar_icon(), "calendar.png")

for path in sorted(OUT.glob("*.png")):
    with Image.open(path) as image:
        print(f"{path.name}: {image.size[0]}x{image.size[1]} {image.mode}")
