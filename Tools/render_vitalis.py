"""Blender 5.2 --background --disable-autoexec Vitalis-Reverb.blend --threads 6 --python Tools/render_vitalis.py -- build-vitalis"""
import bpy
import sys
import math
from pathlib import Path
from bpy_extras.object_utils import world_to_camera_view

folder = Path(sys.argv[sys.argv.index('--') + 1]).resolve()
folder.mkdir(exist_ok=True, parents=True)
# This angled camera needs a little more clearance above the white encoder.
if (folder / 'plate.png').exists():
    print_image = bpy.data.images.load(str(folder / 'plate.png'))
    next(im for im in bpy.data.images if 'four-pass print' in im.name).user_remap(print_image)
scene = bpy.context.scene
scene.camera = next(o for o in scene.objects if o.type == 'CAMERA' and o.name.startswith('03'))
bpy.data.collections['08  /  Background'].hide_render = True
r = scene.render
r.resolution_x, r.resolution_y, r.resolution_percentage = 1038, 900, 100
r.image_settings.file_format = 'PNG'
r.image_settings.color_mode = 'RGBA'
r.use_persistent_data = r.film_transparent = True
scene.cycles.use_denoising = True
scene.cycles.use_animated_seed = False
scene.cycles.max_bounces = 4
scene.cycles.seed = 7

def parts(tag):
    return sorted([o for o in scene.objects if tag in o.name], key=lambda o: o.matrix_world.translation.x)

pivots = parts('ROTATE Z')
switches = parts('PRESS Z')
leds = [o for o in scene.objects if 'Intensity' in o]
assert (len(pivots), len(switches), len(leds)) == (6, 2, 11)
# Reuse an inlay on the unmarked white encoder so all eight angles read clearly.
index = next(c for c in pivots[0].children if 'indicator' in c.name)
mark = index.copy()
mark.data = index.data.copy()
scene.collection.objects.link(mark)
mark.parent = pivots[-1]
mark.data.materials[0] = next(m for m in bpy.data.materials if m.name.startswith('08 '))
for item in (mark, *[index for pivot in pivots for index in pivot.children if 'indicator' in index.name]):
    item.scale.x *= 1.65
    item.scale.y *= 1.12
    item.location.y = 4.82
bpy.context.view_layer.update()
for ob in pivots + leds + switches:
    pt = world_to_camera_view(scene, scene.camera, ob.matrix_world.translation)
    print(ob.name, round(pt.x * 1038), round((1 - pt.y) * 900), flush=True)

def render(name, spp, region=None):
    target = folder / (name + '.png')
    if target.is_file() and target.read_bytes().endswith(b'IEND\xaeB\x60\x82'):
        return
    r.use_border = r.use_crop_to_border = region is not None
    if region:
        x, y, w, h = region
        r.border_min_x, r.border_max_x = (x+.1)/1038, (x+w+.1)/1038
        r.border_min_y, r.border_max_y = (900-y-h+.1)/900, (900-y+.1)/900
    r.filepath = str(target)
    scene.cycles.samples = spp
    bpy.ops.render.render(write_still=True)

def illuminate(enabled):
    for ob in leds:
        ob['Intensity'] = (2.6 if 'Status' in ob.name else 6.5) if enabled else 0.
        ob.update_tag()
    bpy.context.view_layer.update()

illuminate(False)
render('body', 32)
illuminate(True)
render('lit', 24, (354, 304, 332, 400))
illuminate(False)
for switch in switches:
    switch.location.z -= 2.45
render('pressed', 20, (164, 578, 710, 160))
for switch in switches:
    switch.location.z += 2.45
for i in range(8):
    pivots[5].rotation_euler.z = 2.43 - i * 4.86 / 7
    render(f'mode{i}', 14, (808, 138, 136, 154))
for i in range(128):
    for p in pivots[:5]:
        p.rotation_euler.z = 2.43 - i * 4.86 / 127
    render(f'frame{i:03}', 10, (100, 138, 700, 154))
