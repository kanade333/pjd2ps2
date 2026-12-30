# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""Cover of the PS2 disc for Open PS2 Loader, made with the pictures of each person's own PSP disc. Needs Pillow.

  python -X utf8 outils/jaquette_ps2.py PIC1.PNG PIC0.PNG output.png [width]
"""
import io
import os
import sys

L, H, BANDE = 560, 800, 78


def police(taille):
    from PIL import ImageFont
    try:
        return ImageFont.truetype(os.path.join(os.environ.get("SystemRoot", "C:/Windows"), "Fonts", "segoeuib.ttf"), taille)
    except OSError:                     # not a real Windows
        return ImageFont.load_default(taille)


def image(fond, logo, largeur=140):
    """fond, logo: the bytes of PIC1.PNG and PIC0.PNG -> picture"""
    from PIL import Image, ImageDraw, ImageFilter
    p, l = (Image.open(io.BytesIO(d)).convert("RGBA") for d in (fond, logo))
    h = p.height * 246 // 272
    w = round(h * L / (H - BANDE))
    x = min(p.width - w, 288)
    im = Image.new("RGBA", (L, H), (0, 0, 0, 255))
    im.paste(p.crop((x, 0, x + w, h)).resize((L, H - BANDE), Image.LANCZOS), (0, BANDE))
    d = ImageDraw.Draw(im)
    d.text((24, BANDE // 2 - 2), "PrimaPort PS2", font=police(38), fill="white", anchor="lm")
    d.rectangle((0, BANDE - 5, L, BANDE), fill=(57, 197, 187, 255))
    l = l.crop(l.getbbox())
    l = l.resize((430, round(l.height * 430 / l.width)), Image.LANCZOS)
    y = H - l.height - 34
    halo = Image.new("L", (L, H), 0)
    halo.paste(l.getchannel("A"), (65, y))
    im.paste((255, 255, 255, 255), (0, 0), halo.filter(ImageFilter.MaxFilter(9)).filter(ImageFilter.GaussianBlur(5)))
    im.alpha_composite(l, (65, y))
    return im.convert("RGB").resize((largeur, round(largeur * H / L)), Image.LANCZOS)


def ecrire(fond, logo, disque):
    """Next to the disc, where Open PS2 Loader looks for it once both are on its drive: ART/<name of the program>_COV.png"""
    import nom
    dossier = os.path.join(os.path.dirname(os.path.abspath(disque)), "ART")
    im = image(fond, logo)
    os.makedirs(dossier, exist_ok=True)
    im.save(os.path.join(dossier, nom.DEMARRAGE + "_COV.png"))


if __name__ == "__main__":
    if len(sys.argv) < 4:
        sys.exit(__doc__)
    image(*(open(f, "rb").read() for f in sys.argv[1:3]), int(sys.argv[4]) if len(sys.argv) > 4 else L).save(sys.argv[3])
