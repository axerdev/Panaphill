"""Blender 5.2, approved Panaphill scene open. Pass -- Art/Console after this script."""
import bpy as b, sys, math
from pathlib import Path
from mathutils import Vector
from bpy_extras.object_utils import world_to_camera_view

out=Path(sys.argv[sys.argv.index('--')+1]).resolve()
out.mkdir(parents=True,exist_ok=True)
s=b.context.scene
s.frame_set(1)
s.camera=next(o for o in s.objects if o.type=='CAMERA' and o.name.startswith('01'))
s.camera.data.lens=51.8
s.camera.data.shift_y=-.012
W,H=2304,864
r=s.render
r.resolution_x,r.resolution_y,r.resolution_percentage=W,H,100
r.image_settings.file_format='PNG'
r.image_settings.color_mode='RGBA'
r.use_persistent_data=r.film_transparent=True
s.cycles.max_bounces=4
s.cycles.use_animated_seed=False
for c in b.data.collections:
    if c.name.startswith(('08','09')): c.hide_render=True
for ob in s.objects:
    if ob.name.startswith(('Floor','Backdrop')): ob.visible_camera=False
keys=sorted([o for o in s.objects if 'MIDI' in o],key=lambda o:o['MIDI'])
pairs=sorted([o for o in s.objects if o.name.startswith('Pair ')],key=lambda o:o.name)
dials=sorted([o for o in s.objects if 'Degrees clockwise' in o],key=lambda o:o.name)
assert (len(keys),len(pairs),len(dials))==(49,10,6)
for ob in keys+pairs+dials:
    ob.animation_data_clear()
    ob.rotation_euler=(0,0,0)
for o in dials:
    next(ch for ch in o.children if ch.name.startswith('Index')).hide_render=True
power=next(o for o in s.objects if o.name.startswith('Mains ') and 'function' in o)
power.animation_data_clear()
lamp=next(o for o in s.objects if o.name.startswith('Pilot lens'))
face=power.parent
def project(pt):
    v=world_to_camera_view(s,s.camera,Vector(pt))
    return (round(W*v.x,3),round(H*(1-v.y),3))
def render(name,spp,region=None):
    f=out/(name+'.png')
    if f.exists():return
    r.use_border=r.use_crop_to_border=region is not None
    if region:
        x,y,w,h=region
        r.border_min_x,r.border_max_x=(x+.1)/W,(x+w+.1)/W
        r.border_min_y,r.border_max_y=(H-y-h+.1)/H,(H-y+.1)/H
    r.filepath=str(f)
    s.cycles.samples=spp
    b.ops.render.render(write_still=True)

for p in pairs:p.rotation_euler.x=math.radians(-9.5)
b.context.view_layer.update()
for d in dials:
    print('dial', [project(d.matrix_world@Vector(pt)) for pt in [(0,0,16.75),(13.1,0,16.75),(0,13.1,16.75)]])
print('switches',[project(o.matrix_world.translation) for o in pairs])
print('power',project(power.matrix_world.translation),'lamp',project(lamp.matrix_world.translation))
for y,z in [(140,56),(140,68.7),(73,56),(73,68),(20,56),(20,37),(20,27),(0,0)]:
    print('edge',y,z,project((-337.56,y,z)))
print('sharps',[(k['MIDI'],round(k.location.x,2),project((k.location.x,135,68)),project((k.location.x,73,56))) for k in keys if k['Travel degrees']>4],flush=True)
render('Console',18)
for p in pairs:p.rotation_euler.x=math.radians(9.5)
power.location.z=3.45
bs=lamp.data.materials[0].node_tree.nodes.get('Principled BSDF')
bs.inputs['Emission Strength'].default_value=0
bs.inputs['Base Color'].default_value=(.13,.098,.064,1)
render('StopsOn',18,(270,290,850,180))
for p in pairs:p.rotation_euler.x=math.radians(-9.5)
power.location.z=1.5
bs.inputs['Emission Strength'].default_value=4.8
bs.inputs['Base Color'].default_value=(1,.776,.423,1)
for phase,frac in [('Down',1),('Half',.52)]:
    for group in range(3):
        natural=0
        for k in keys:
            sharp=k['Travel degrees']>4
            on=(group==2) if sharp else (natural%2==group)
            if not sharp:natural+=1
            k.rotation_euler.x=math.radians(k['Travel degrees']*frac if on else 0)
        render(phase+str(group),12,(132,396,2040,374))
