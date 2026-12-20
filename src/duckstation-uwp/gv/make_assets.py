# Copyright (c) 2026 Skitzelles - part of Game Vault, https://github.com/skitzellez/xbox-game-vault
# Renders DuckStation for Game Vault's tile and splash images: Game Vault's blue cartridge logo (gv/gamevault-logo-src.png, from
# Game Vault's own package art) with "DuckStation" in Orbitron (gv/Orbitron.ttf, SIL Open Font License), on Game Vault's dark
# blue background. Output: ../Assets/*.png (the names the manifest uses). Needs Pillow. Rerun only when art changes.
import math, os
from PIL import Image, ImageDraw, ImageFilter, ImageFont

here = os.path.dirname(os.path.abspath(__file__))
out = os.path.join(here, '..', 'Assets')
src = Image.open(os.path.join(here, 'gamevault-logo-src.png')).convert('RGB')   # 600x600, logo centred
font_path = os.path.join(here, 'Orbitron.ttf')

# the logo with its glow, alpha from brightness over the dark background
bg0 = src.getpixel((4, 4))
logo = Image.new('RGBA', src.size)
sp, lp = src.load(), logo.load()
for y in range(src.size[1]):
    for x in range(src.size[0]):
        r, g, b = sp[x, y]
        a = max(0, min(255, int((max(r, g, b) - 75) * 2.2)))   # the logo only: the picture's own glow is redrawn below
        if a:
            f = a / 255
            c = [min(255, max(0, int((v - bv * (1 - f)) / f))) for v, bv in zip((r, g, b), bg0)]
            lp[x, y] = (c[0], c[1], c[2], a)
bright = src.convert('L').point(lambda v: 255 if v > 110 else 0)
bx = bright.getbbox()
pad = 40
logo = logo.crop((max(0, bx[0] - pad), max(0, bx[1] - pad), min(600, bx[2] + pad), min(600, bx[3] + pad)))
# a new soft blue glow behind it (no hard edge where the crop ends)
halo = Image.new('RGBA', logo.size, (40, 140, 255, 0))
halo.putalpha(logo.getchannel('A').filter(ImageFilter.GaussianBlur(14)).point(lambda v: int(v * 0.85)))
logo = Image.alpha_composite(halo, logo)


def background(w, h, cx, cy):
    # Game Vault's tile background: deep navy, a soft blue light behind the logo
    img = Image.new('RGB', (w, h))
    p = img.load()
    rmax = math.hypot(max(cx, w - cx), max(cy, h - cy))
    for y in range(h):
        for x in range(w):
            t = min(1.0, math.hypot(x - cx, y - cy) / (rmax * 0.85))
            k = (1 - t) ** 1.6
            p[x, y] = (int(8 + 16 * k), int(10 + 38 * k), int(14 + 62 * k))
    return img.convert('RGBA')


def label(text, size):
    # the name: white to Game Vault blue, with a soft blue glow
    font = ImageFont.truetype(font_path, size)
    l, t, r, b = font.getbbox(text)
    w, h = r - l + size // 2, b - t + size // 2
    mask = Image.new('L', (w, h))
    ImageDraw.Draw(mask).text((size // 4 - l, size // 4 - t), text, font=font, fill=255)
    grad = Image.new('RGBA', (w, h))
    gp = grad.load()
    for y in range(h):
        k = y / max(1, h - 1)
        col = (int(235 - 150 * k), int(245 - 85 * k), 255)
        for x in range(w):
            gp[x, y] = col + (255,)
    glow = Image.new('RGBA', (w, h), (60, 160, 255, 0))
    glow.putalpha(mask.filter(ImageFilter.GaussianBlur(size / 10)).point(lambda v: int(v * 0.7)))
    textimg = Image.new('RGBA', (w, h))
    textimg.paste(grad, (0, 0), mask)
    return Image.alpha_composite(glow, textimg)


def tile(w, h, layout, scale=1.0):
    if layout == 'wide':
        ls = int(h * 0.62 * scale)
        lg = logo.resize((int(logo.width * ls / logo.height), ls), Image.LANCZOS)
        tx = label('DuckStation', int(h * 0.145 * scale))
        gap = int(h * 0.06)
        total = lg.width + gap + tx.width
        x0 = (w - total) // 2
        img = background(w, h, x0 + lg.width // 2, h // 2)
        img.alpha_composite(lg, (x0, (h - lg.height) // 2))
        img.alpha_composite(tx, (x0 + lg.width + gap, (h - tx.height) // 2))
    else:
        ls = int(h * 0.50 * scale)
        lg = logo.resize((int(logo.width * ls / logo.height), ls), Image.LANCZOS)
        tx = label('DuckStation', int(h * 0.105 * scale))
        total = lg.height + tx.height
        y0 = (h - total) // 2 - int(h * 0.02)
        img = background(w, h, w // 2, y0 + lg.height // 2)
        img.alpha_composite(lg, ((w - lg.width) // 2, y0))
        img.alpha_composite(tx, ((w - tx.width) // 2, y0 + lg.height - int(h * 0.02)))
    return img


def icon(s):
    # the small icons: the logo alone, see-through around it
    lg = logo.resize((int(logo.width * s / logo.height), s), Image.LANCZOS)
    img = Image.new('RGBA', (s, s))
    img.alpha_composite(lg, ((s - lg.width) // 2, 0))
    return img


for scale, sfx in ((1, 'scale-100'), (2, 'scale-200')):
    tile(310 * scale, 150 * scale, 'wide').save(os.path.join(out, f'Wide310x150Logo.{sfx}.png'), optimize=True)
    tile(620 * scale, 300 * scale, 'wide').save(os.path.join(out, f'SplashScreen.{sfx}.png'), optimize=True)
    tile(150 * scale, 150 * scale, 'square').save(os.path.join(out, f'Square150x150Logo.{sfx}.png'), optimize=True)
    tile(310 * scale, 310 * scale, 'square').save(os.path.join(out, f'Square310x310Logo.{sfx}.png'), optimize=True)
    tile(71 * scale, 71 * scale, 'square').save(os.path.join(out, f'Square71x71Logo.{sfx}.png'), optimize=True)
    icon(44 * scale).save(os.path.join(out, f'Square44x44Logo.{sfx}.png'), optimize=True)
icon(176).save(os.path.join(out, 'Square44x44Logo.scale-400.png'), optimize=True)
icon(50).save(os.path.join(out, 'StoreLogo.png'), optimize=True)
icon(48).save(os.path.join(out, 'LockScreenLogo.scale-200.png'), optimize=True)
print('tiles written to', os.path.normpath(out))
