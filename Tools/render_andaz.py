"""Blender 5.2 --background --disable-autoexec Andaz-Fuzz.blend --python render_andaz.py -- <scratch> [frames]"""

from pathlib import Path
import sys
import bpy
from mathutils import Vector

args = sys.argv[sys.argv.index("--") + 1:]
out = Path(args[0]).resolve()
out.mkdir(parents=True, exist_ok=True)
s = bpy.context.scene
objects = list(s.objects)
def find(start, end=""):
    return next(o for o in objects if o.name.startswith(start) and o.name.endswith(end))

# All edits are temporary. Keep the artist's geometry, lights, materials and hand lettering.
# Leave room for a latching switch and a pilot light at the foot of the box.
for name, y in (("ANDAZ", -15.1), ("FUZZ", -24.15)):
    obj = find(name, "dry brush")
    obj.scale *= .70
    obj.location.y = y
find("Basalt").visible_camera = False
knobs = [find(name, ".stl") for name in ("FUZZ", "TONE", "LEVEL")]
for obj in knobs:
    obj.rotation_euler.z = 0
    marker = obj.children[0]
    marker.scale.x *= 1.55
    marker.scale.y *= 1.15

def metal(name, rgb, metallic, roughness):
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    b = mat.node_tree.nodes.get('Principled BSDF')
    b.inputs['Base Color'].default_value = (*rgb, 1)
    b.inputs['Metallic'].default_value = metallic
    b.inputs['Roughness'].default_value = roughness
    return mat

def cylinder(x, y, z, radius, height, mat, bevel, segments=96):
    bpy.ops.mesh.primitive_cylinder_add(vertices=segments, radius=radius, depth=height,
                                       location=(x,y,z+height/2))
    o = bpy.context.object
    o.data.materials.append(mat)
    if bevel:
        edge = o.modifiers.new("Machined bevel", "BEVEL")
        edge.width, edge.segments = bevel, 5
        o.modifiers.new("Normals", "WEIGHTED_NORMAL")
    return o

steel = metal("Chrome", (.68,.66,.63), .92,.19)
satin = metal("Brushed switch cap", (.52,.5,.49), .78,.31)
seal = metal("Fibre gasket", (.018,.015,.013), .25,.47)
y = -37.5
cylinder(0,y,0,7.85,.56,seal,.16)
cylinder(0,y,.56,7.5,.75,steel,.24)
cylinder(0,y,1.31,7.2,2.4,steel,.27,6)
cylinder(0,y,3.71,5.25,.78,satin,.2)
cylinder(0,y,4.49,4.8,.3,seal,.11)
stem = cylinder(0,y,4.79,4.25,2.6,steel,.2)
cap = cylinder(0,y,7.39,5.25,2.65,steel,.65)
face = cylinder(0,y,10.03,4.4,.15,satin,.065)
cylinder(-19,y,0,3.15,.85,steel,.2)
cylinder(-19,y,.84,2.66,.34,seal,.1)
lens = metal("Amber pilot", (.18,.028,.002), .24,.21)
bpy.ops.mesh.primitive_uv_sphere_add(segments=48, ring_count=24, radius=2.28, location=(-19,y,1.08))
bpy.context.object.scale.z = .68
bpy.context.object.data.materials.append(lens)

# 8 pixels/mm. Project the top-panel origin to (304,412) in the transparent plate.
cam = s.camera
cam.data.type = 'ORTHO'
cam.data.ortho_scale = 112
cam.data.shift_x = cam.data.shift_y = 0
cam.rotation_euler = (.30,0,0)
cam.location = cam.rotation_euler.to_matrix() @ Vector((0,-4.5,260))
r = s.render
r.engine = 'CYCLES'
r.resolution_percentage = 100
r.resolution_x, r.resolution_y = 608,896
r.film_transparent = True
r.use_persistent_data = True
r.image_settings.file_format = "PNG"
r.image_settings.color_mode = "RGBA"
r.image_settings.color_depth = "8"
s.cycles.use_denoising = True
s.cycles.max_bounces = 4
s.cycles.use_animated_seed = False
s.cycles.seed = 13

def render(name, samples, box=None):
    target = out / (name + ".png")
    if target.is_file() and target.read_bytes().endswith(b"IEND\xaeB\x60\x82"):
        return
    s.cycles.samples = samples
    r.use_border = r.use_crop_to_border = box is not None
    if box:
        x,y,w,h = box
        r.border_min_x, r.border_max_x = (x+.1)/608, (x+w+.1)/608
        r.border_min_y, r.border_max_y = (896-y-h+.1)/896, (896-y+.1)/896
    r.filepath = str(target)
    bpy.ops.render.render(write_still=True)

render('base',48)
# The cap descends into the fixed bezel. Render the changed reflections and shadow too.
for part in (stem, cap, face):
    part.location.z -= 2.45
render('pressed',48,(216,602,176,178))
for part in (stem, cap, face):
    part.location.z += 2.45
bsdf = lens.node_tree.nodes.get('Principled BSDF')
bsdf.inputs['Emission Color'].default_value = (1,.15,.008,1)
bsdf.inputs['Emission Strength'].default_value = 15
render('on',32,(96,632,112,128))
bsdf.inputs['Emission Strength'].default_value = 0
for i in range(int(args[1]) if len(args)>1 else 128):
    for obj in knobs:
        obj.rotation_euler.z = 2.43 - i * 4.86 / 127
    render(f'dial{i:03}',12,(128,96,352,368))
