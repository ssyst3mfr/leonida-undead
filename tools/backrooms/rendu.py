# blender -b backrooms.blend -P rendu.py -- name,name  : pictures at eye height
import bpy, sys, math
from mathutils import Vector
V = dict(depart=((-1, -23.6, 1.7), (1, -10, 1.3)), lobby=((9.5, -8.4, 1.7), (-8, -20, 1.2)), porte1=((-6.6, -20, 1.6), (-11, -20, 1.2)), ouest=((-28.6, -23.6, 1.7), (-20, -8, 1.3)), diagonale=((-27.6, -14.2, 1.7), (-20, -6, 1.3)), sansfin=((-28.4, -8.1, 1.65), (-40, -8.6, 1.4)),
 est=((12.4, -20.0, 1.7), (27, -13, 1.2)), est2=((28.6, -11.0, 1.7), (13, -7.5, 1.1)), chaises=((-9.8, -5.6, 1.7), (4, 2.4, 1.1)), tas=((3.8, -2.6, 1.6), (.6, 4, 1.0)), canapes=((-21.0, .0, 1.8), (-28.4, 4.4, .6)), salon2=((-12.0, 13.2, 1.7), (-18, -1, 1.1)), fete=((-20.0, 15.0, 1.75), (-28.5, 23, 1.1)),
 nord=((-18.2, 22.8, 1.7), (10, 22.6, 1.3)), nord2=((10.2, 11.8, 1.7), (-9, 8, 1.1)), nord3=((15.8, 15.2, 1.7), (-2, 18.5, 1.2)), piscine=((13.0, .6, 1.75), (26, 9.5, .9)), piscine2=((28.6, 9.6, 1.75), (14, 2, .8)), vitre=((7.0, -1.5, 1.7), (16, 3.0, 1.0)), seuil=((18.4, 18.4, 1.75), (29, 19.8, 1.3)), seuil2=((27.6, 15.6, 1.75), (20, 24, 1.0)),
 bout1=((-31, -8.6, 1.65), (-53, -8.4, 1.3)), bout3=((-1, 26, 1.65), (-.8, 48, 1.3)), bout2=((31, -19, 1.65), (53, -18.8, 1.3)), alarme=((20.0, 23.4, 1.7), (17.4, 16, 1.2)),
 tas3=((5, -10.6, 1.6), (5, -7, 1.2)), tas5=((25, -7.6, 1.6), (25, -3, 1.2)), tas6=((-5, 1.0, 1.6), (-5, 5, 1.2)), tas7=((-7.6, 9.6, 1.6), (-11, 9.6, 1.2)), tas11=((-7.4, 1.2, 1.6), (-11, 1.2, 1.2)))
GU = {int(o.name[4:]): o for o in bpy.data.objects if o.name.startswith('GUN_')}
for n, o in GU.items(): d = o.matrix_world.to_3x3() @ Vector((0, -1, 0)); p = o.location; V[f'arme{n}'] = (tuple(p + d * 2.4 + Vector((0, 0, .3))), tuple(p))
s = bpy.context.scene; names = sys.argv[sys.argv.index('--') + 1].split(',') if '--' in sys.argv else list(V)
if names == ['tout']: names = list(V)
s.render.engine = 'CYCLES'; p = bpy.context.preferences.addons['cycles'].preferences; p.compute_device_type = 'OPTIX'; p.refresh_devices(); [setattr(d, 'use', d.type == 'OPTIX') for d in p.devices]
c = s.cycles; c.device = 'GPU'; c.samples = 40; c.use_denoising = True; c.denoiser = 'OPTIX'; c.max_bounces = 5; c.transparent_max_bounces = 12; s.render.use_persistent_data = True; s.render.resolution_x, s.render.resolution_y = 960, 540; s.view_settings.view_transform = 'AgX'; s.view_settings.exposure = .3; s.render.image_settings.file_format = 'JPEG'
cam = bpy.data.cameras.new('c'); cam.lens_unit = 'FOV'; cam.angle = math.radians(80); o = bpy.data.objects.new('c', cam); s.collection.objects.link(o); s.camera = o
for l in bpy.data.lights: l.energy *= 1.0 * (l.cutoff_distance / 9) * (.05 if l.name.endswith('DYING') and '--vif' not in sys.argv else 1); l.use_shadow = '--jeu' not in sys.argv
for l in bpy.data.lights:                             # light stops at its range, like in the game
    l.use_nodes = True; nt = l.node_tree; em = next(n for n in nt.nodes if n.type == 'EMISSION'); lp = nt.nodes.new('ShaderNodeLightPath'); pr = None
    for op, a, b in (('DIVIDE', lp.outputs['Ray Length'], l.cutoff_distance), ('POWER', 0, 4), ('SUBTRACT', 1, None), ('MAXIMUM', 0, 0), ('POWER', 0, 2)):
        m = nt.nodes.new('ShaderNodeMath'); m.operation = op
        if op == 'SUBTRACT': m.inputs[0].default_value = 1; nt.links.new(pr, m.inputs[1])
        else: nt.links.new(pr or a, m.inputs[0]); m.inputs[1].default_value = b
        pr = m.outputs[0]
    nt.links.new(pr, em.inputs['Strength'])
if '--jeu' in sys.argv: c.max_bounces = 1
for n in names: a, b = map(Vector, V[n]); o.location = a; o.rotation_euler = (b - a).to_track_quat('-Z', 'Y').to_euler(); s.render.filepath = f'//rendus/{n}{"_jeu" if "--jeu" in sys.argv else ""}.jpg'; bpy.ops.render.render(write_still=True)
