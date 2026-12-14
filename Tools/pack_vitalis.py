"""Pack the rendered passes for Editor.cpp. Run python Tools/pack_vitalis.py <scratch>."""
from pathlib import Path
import sys
from PIL import Image, ImageFilter, ImageDraw

src = Path(sys.argv[1])
dest = Path(__file__).resolve().parents[1] / 'Art' / 'Vitalis'
dest.mkdir(exist_ok=True, parents=True)

def load(name, size):
    im = Image.open(src / (name + '.png')).convert('RGBA')
    if im.size != size:
        raise ValueError(f'{name} has size {im.size}, expected {size}')
    return im

body = load('body', (1038, 900))
plate = Image.new('RGBA', body.size)
for dx, dy, blur, opacity in [(6, 14, 19, 145), (1, 5, 6, 190)]:
    mask = Image.new('L', body.size)
    ImageDraw.Draw(mask).rounded_rectangle((84+dx, 159+dy, 954+dx, 836+dy), 32, opacity)
    shadow = Image.new('RGBA', body.size)
    shadow.putalpha(mask.filter(ImageFilter.GaussianBlur(blur)))
    plate.alpha_composite(shadow)
plate.alpha_composite(body)
plate.save(dest / 'Vitalis.png')
load('lit', (332, 400)).convert('RGB').save(dest / 'VLamps.png')
load('pressed', (710, 160)).convert('RGB').save(dest / 'VPressed.png')

# Keep the sides and contact shadows stationary. Only replace the cap within the bevel.
dials = [('VBlend', 166), ('VTime', 308), ('VDamping', 451), ('VFeedback', 592),
         ('VPre', 734), ('VMode', 874)]
sheets = [Image.new('RGBA', (96*16, 96*8)) for _ in range(5)] + [Image.new('RGBA', (96*8, 96))]
mask = Image.new('L', (96, 96))
ImageDraw.Draw(mask).ellipse((2, 4, 93, 91), 255)
mask = mask.filter(ImageFilter.GaussianBlur(.8))
for i in range(128):
    im = load(f'frame{i:03}', (700, 154))
    for j, (_, x) in enumerate(dials):
        if j == 5:
            if i >= 8:
                break
            im = load(f'mode{i}', (136, 154))
        left = x - (100 if j < 5 else 808) - 48
        cap = im.crop((left, 20, left+96, 116))
        cap.putalpha(mask)
        sheets[j].paste(cap, (i%16*96, i//16*96))
for (name, _), sheet in zip(dials, sheets):
    assert len({sheet.crop((x,y,x+96,y+96)).tobytes() for x in range(0,sheet.width,96)
                for y in range(0,sheet.height,96)}) == (8 if name == 'VMode' else 128)
    sheet.save(dest / (name+'.png'))
