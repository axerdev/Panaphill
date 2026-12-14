"""Pack Cycles output for the Panaphill editor. Run python Tools/pack_andaz.py <scratch>."""
from pathlib import Path
import sys
from PIL import Image, ImageChops, ImageFilter, ImageDraw

src = Path(sys.argv[1])
dest = Path(__file__).resolve().parents[1] / 'Art' / 'Andaz'
dest.mkdir(exist_ok=True, parents=True)
def load(name, size):
    im = Image.open(src/(name+'.png')).convert('RGBA')
    if im.size != size:
        raise ValueError(f"{name} has size {im.size}, expected {size}")
    return im

def shadow(plate):
    # Contact occlusion and wide, soft cast shadow follow the lower part of the enclosure.
    result = Image.new("RGBA",plate.size)
    for dx,dy,blur,opacity in [(6,16,20,142),(1,5,6,194)]:
        mask = Image.new('L',plate.size)
        ImageDraw.Draw(mask).rounded_rectangle((55+dx,166+dy,553+dx,844+dy),radius=24,fill=opacity)
        layer = Image.new('RGBA',plate.size)
        layer.putalpha(mask.filter(ImageFilter.GaussianBlur(blur)))
        result.alpha_composite(layer)
    result.alpha_composite(plate)
    return result

plate = load('base',(608,896))
assert plate.getpixel((0,0))[3] == 0 and plate.getpixel((303,438))[3] == 255
plate = shadow(plate)
plate.save(dest/'Andaz.png')
lamp = load("on",(112,128))
def soften(image, inner, blur):
    alpha = Image.new('L',image.size,0)
    ImageDraw.Draw(alpha).rounded_rectangle(inner,radius=18,fill=255)
    image.putalpha(alpha.filter(ImageFilter.GaussianBlur(blur)))
    return image

soften(lamp,(16,18,96,110),6).save(dest/'Pilot.png')
soften(load('pressed',(176,178)),(10,10,166,168),3).save(dest/'Pressed.png')
tiles = [('Fuzz',134,100),('Tone',362,100),('Level',248,288)]
sheets = [Image.new("RGB",(112*16,144*8)) for _ in tiles]
for index in range(128):
    im = load(f'dial{index:03}',(352,368))
    for (name,x,y),sheet in zip(tiles,sheets):
        # Bake a small feather into each border to keep the photographic grain stationary.
        crop = im.crop((x-128,y-96,x+112-128,y+144-96))
        backing = plate.crop((x,y,x+112,y+144))
        backing.alpha_composite(soften(crop,(3,3,109,141),1))
        sheet.paste(backing.convert('RGB'),(index%16*112,index//16*144))
for (name,x,y),sheet in zip(tiles,sheets):
    assert ImageChops.difference(sheet.crop((0,0,112,144)), sheet.crop((1680,1008,1792,1152))).getbbox()
    sheet.save(dest/(name+'.png'))
