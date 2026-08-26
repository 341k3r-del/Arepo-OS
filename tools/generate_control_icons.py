from pathlib import Path
from PIL import Image, ImageDraw, ImageFont, ImageFilter

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "sd-card" / "MiniOS" / "assets" / "controls"
OUT.mkdir(parents=True, exist_ok=True)

S = 4
SIZE = 56
FONT_CANDIDATES = [
    "C:/Windows/Fonts/arial.ttf",
    "C:/Windows/Fonts/segoeui.ttf",
]
def font(size):
    for name in FONT_CANDIDATES:
        if Path(name).exists():
            return ImageFont.truetype(name, size * S)
    return ImageFont.load_default()

def gloss_circle(symbol, light=False, symbol_color=None):
    im = Image.new("RGBA", (SIZE*S, SIZE*S), (0,0,0,0))
    d = ImageDraw.Draw(im)
    box = (3*S, 3*S, 53*S, 53*S)
    if light:
        d.ellipse(box, fill=(238,240,244,255), outline=(120,125,132,255), width=S)
        d.ellipse((7*S, 6*S, 49*S, 27*S), fill=(255,255,255,190))
        color = symbol_color or (30,32,36,255)
    else:
        d.ellipse(box, fill=(31,31,35,255), outline=(5,5,7,255), width=S)
        d.ellipse((8*S, 6*S, 48*S, 25*S), fill=(132,132,138,190))
        d.ellipse((12*S, 8*S, 45*S, 20*S), fill=(205,205,210,70))
        color = symbol_color or (250,250,252,255)
    f = font(27 if len(symbol) == 1 else 16)
    bb = d.textbbox((0,0), symbol, font=f)
    x = (SIZE*S - (bb[2]-bb[0]))//2 - bb[0]
    y = (SIZE*S - (bb[3]-bb[1]))//2 - bb[1] - (1*S if len(symbol)==1 else 0)
    d.text((x,y), symbol, font=f, fill=color)
    return im.resize((SIZE,SIZE), Image.Resampling.LANCZOS)

def symbol_icon(name, kind):
    im = Image.new("RGBA", (SIZE*S, SIZE*S), (0,0,0,0))
    d = ImageDraw.Draw(im)
    c = (33,35,40,255)
    w = 4*S
    if kind == "play":
        d.polygon(((20*S,14*S),(20*S,42*S),(42*S,28*S)), fill=c)
    elif kind == "pause":
        d.rectangle((19*S,14*S,25*S,42*S), fill=c)
        d.rectangle((31*S,14*S,37*S,42*S), fill=c)
    elif kind == "stop":
        d.rectangle((17*S,17*S,39*S,39*S), fill=c)
    elif kind == "next":
        d.polygon(((12*S,14*S),(12*S,42*S),(29*S,28*S)), fill=c)
        d.polygon(((28*S,14*S),(28*S,42*S),(45*S,28*S)), fill=c)
    elif kind == "previous":
        d.polygon(((44*S,14*S),(44*S,42*S),(27*S,28*S)), fill=c)
        d.polygon(((28*S,14*S),(28*S,42*S),(11*S,28*S)), fill=c)
    elif kind == "power":
        d.arc((11*S,10*S,45*S,45*S), start=35, end=325, fill=c, width=w)
        d.line((28*S,8*S,28*S,29*S), fill=c, width=w)
    elif kind == "volume_up":
        d.polygon(((10*S,23*S),(18*S,23*S),(31*S,14*S),(31*S,42*S),(18*S,33*S),(10*S,33*S)), fill=c)
        d.arc((25*S,16*S,45*S,40*S), start=-55, end=55, fill=c, width=3*S)
    elif kind == "volume_down":
        d.polygon(((10*S,23*S),(18*S,23*S),(31*S,14*S),(31*S,42*S),(18*S,33*S),(10*S,33*S)), fill=c)
    elif kind == "mute":
        d.polygon(((9*S,23*S),(17*S,23*S),(29*S,14*S),(29*S,42*S),(17*S,33*S),(9*S,33*S)), fill=c)
        d.line((34*S,20*S,45*S,36*S), fill=c, width=4*S)
        d.line((45*S,20*S,34*S,36*S), fill=c, width=4*S)
    elif kind == "repeat":
        d.arc((12*S,12*S,44*S,44*S), start=40, end=300, fill=c, width=w)
        d.polygon(((39*S,10*S),(46*S,13*S),(40*S,19*S)), fill=c)
    elif kind == "record":
        d.ellipse((15*S,15*S,41*S,41*S), outline=c, width=4*S)
        d.ellipse((22*S,22*S,34*S,34*S), fill=(220,35,45,255))
    elif kind == "back":
        d.line((42*S,18*S,20*S,18*S), fill=c, width=w)
        d.line((20*S,18*S,20*S,38*S), fill=c, width=w)
        d.line((20*S,38*S,39*S,38*S), fill=c, width=w)
        d.polygon(((10*S,18*S),(22*S,9*S),(22*S,27*S)), fill=c)
    elif kind == "ok":
        d.ellipse((8*S,8*S,48*S,48*S), outline=c, width=3*S)
        d.line((18*S,29*S,25*S,36*S), fill=c, width=w)
        d.line((25*S,36*S,40*S,19*S), fill=c, width=w)
    return im.resize((SIZE,SIZE), Image.Resampling.LANCZOS)

def save(im, name):
    im.save(OUT / name, "PNG")

for n in range(10):
    save(gloss_circle(str(n)), f"num_{n}.png")

for name in ("play","pause","stop","next","previous","power","volume_up","volume_down","mute","repeat","record","back","ok"):
    save(gloss_circle("", light=True), f"{name}_button.png")
    save(symbol_icon(name, name), f"{name}.png")

print(f"generated {len(list(OUT.glob('*.png')))} icons in {OUT}")

# Compose the final single-file button assets used by the firmware.
for name in ('play','pause','stop','next','previous','power','volume_up','volume_down','mute','repeat','record','back','ok'):
    bg = Image.open(OUT / f'{name}_button.png').convert('RGBA')
    fg = Image.open(OUT / f'{name}.png').convert('RGBA')
    bg.alpha_composite(fg)
    bg.save(OUT / f'{name}_button.png', 'PNG')
