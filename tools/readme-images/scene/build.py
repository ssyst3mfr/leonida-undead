# blender -b -P build.py -- <sortie.blend> <groupe>   : construit une partie des personnages (groupes en parallele)
import sys, os, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from chars import *
out, group = sys.argv[sys.argv.index('--') + 1:][:2]
clear(); t0 = time.time()
Z = [
 ('reach', dict(lean=14, hunch=20, hpitch=-16, hroll=9, twist=6, ua_r=(74, 8, -6), fa_r=(86, 0, -14), ha_r=(66, 0, -10), ua_l=(58, 14, 0), fa_l=(74, 4, -12), ha_l=(40, 0, -8), th_r=(24, 4), sn_r=(-6, 3), th_l=(-14, 5), sn_l=(-38, 4), ft_l=-24, top='tee', bottom='pants', hair='short', cuff_l=.55, jaw=.045), (.17, .165, .12), (.14, .14, .13), (.035, .045, .07)),
 ('shamble', dict(lean=10, hunch=30, roll=7, hpitch=-14, hroll=-26, twist=-10, ua_r=(14, 10, 0), fa_r=(30, 4, 0), ha_r=(20, 0, 0), ua_l=(4, 16, 0), fa_l=(16, 20, 0), ha_l=(8, 24, 0), shrug_r=.03, shrug_l=-.035, th_r=(14, 6), sn_r=(-4, 4), th_l=(-6, 7), sn_l=(-22, 7), fy_l=38, top='shirt', bottom='pants', hair='thin', bare='l', curl=.8, jaw=.05), (.15, .16, .13), (.07, .1, .11), (.09, .075, .05)),
 ('grasp', dict(lean=6, hunch=8, roll=-9, hpitch=6, hroll=14, twist=16, ua_r=(118, 14, 0), fa_r=(136, 6, -8), ha_r=(112, 4, -8), ua_l=(22, 22, 0), fa_l=(62, 10, 0), ha_l=(52, 0, 0), th_r=(-10, 6), sn_r=(-30, 6), ft_r=-18, th_l=(20, 5), sn_l=(-2, 5), top='tank', bottom='shorts', hair='short', curl=.75, spread=.24, jaw=.06), (.18, .165, .13), (.2, .19, .17), (.06, .05, .045)),
 ('runner', dict(lean=30, hunch=16, hpitch=-38, hroll=-8, twist=-16, ua_r=(-34, 16, 0), fa_r=(-6, 14, 0), ha_r=(-10, 10, 0), ua_l=(66, 12, 0), fa_l=(92, 2, -14), ha_l=(80, 0, -10), th_r=(52, 4), sn_r=(-16, 4), th_l=(-26, 4), sn_l=(-72, 4), ft_l=-52, top='tee', bottom='pants', hair='short', sleeve=.35, curl=.6, spread=.2, jaw=.055), (.16, .15, .12), (.12, .03, .03), (.05, .05, .055)),
 ('dress', dict(wide=.86, lean=12, hunch=18, roll=5, hpitch=-6, hroll=30, twist=8, ua_r=(48, 14, 0), fa_r=(82, 6, -10), ha_r=(44, 4, -6), ua_l=(10, 12, 0), fa_l=(24, 8, 0), ha_l=(6, 6, 0), th_r=(16, 3), sn_r=(-8, 3), th_l=(-10, 4), sn_l=(-30, 5), top='tank', bottom='dress', hair='long', bare='r', jaw=.05), (.19, .175, .15), (.16, .13, .11), (.16, .13, .11)),
 ('big', dict(wide=1.17, fat=.075, lean=4, hunch=16, roll=-5, hpitch=-8, hroll=10, twist=-6, ua_r=(26, 24, 0), fa_r=(50, 14, 0), ha_r=(34, 10, 0), ua_l=(40, 22, 0), fa_l=(70, 12, -6), ha_l=(50, 8, 0), th_r=(12, 9), sn_r=(-6, 5), th_l=(-10, 10), sn_l=(-18, 6), top='tank', bottom='shorts', hair='thin', jaw=.04), (.18, .165, .14), (.17, .17, .16), (.07, .07, .05)),
 ('stump', dict(lean=16, hunch=24, roll=10, hpitch=-24, hroll=-18, twist=14, ua_r=(36, 18, 0), fa_r=(50, 10, 0), stump='r', ua_l=(84, 6, -6), fa_l=(98, 2, -12), ha_l=(74, 0, -10), th_r=(-8, 5), sn_r=(-34, 5), ft_r=-20, th_l=(22, 6), sn_l=(0, 6), top='jacket', bottom='pants', hair='short', cuff_r=.4, jaw=.06), (.15, .15, .12), (.05, .055, .05), (.045, .045, .05)),
 ('cap', dict(lean=9, hunch=26, roll=-4, hpitch=-20, hroll=20, twist=-4, ua_r=(30, 8, 0), fa_r=(78, 2, -12), ha_r=(48, 0, -8), ua_l=(34, 10, 0), fa_l=(66, 4, -10), ha_l=(30, 0, -6), th_r=(18, 5), sn_r=(-10, 4), th_l=(-12, 5), sn_l=(-28, 5), top='shirt', bottom='pants', hair='short', cap=True, jaw=.045), (.16, .16, .125), (.13, .09, .05), (.05, .055, .075)),
 ('crawl', dict(lean=80, hunch=-16, hpitch=-58, hroll=12, twist=8, ua_r=(162, 14, 0), fa_r=(148, 10, 0), ha_r=(170, 6, 0), ua_l=(138, 34, 0), fa_l=(166, -8, 0), ha_l=(178, 0, 0), th_r=(-82, 8), sn_r=(-88, 6), th_l=(-76, 14), sn_l=(-92, 18), ft_r=-150, ft_l=-150, top='tee', bottom='pants', hair='short', bare='l', cuff_l=.3, jaw=.06), (.16, .155, .125), (.13, .13, .12), (.04, .05, .07)),
]
S_ = [
 ('surv1', dict(gun=('rifle', (.42, -.62, -.66)), lean=3, hunch=5, hpitch=-4, hyaw=8, twist=6, ua_r=(4, 24, 0), fa_r=(26, 20, 0), ua_l=(-4, 17, 0), fa_l=(22, 10, 0), fist=True, th_r=(-9, 9), sn_r=(-16, 6), th_l=(12, 8), sn_l=(-3, 6), top='jacket', bottom='pants', hair='bun', wide=.95), (.3, .2, .15), (.05, .05, .055), (.05, .055, .07)),
 ('surv2', dict(gun=('rifle', (.05, -1, .03)), lean=9, hunch=8, hpitch=-14, hroll=8, twist=14, ua_r=(48, 34, 0), fa_r=(112, -14, -16), ua_l=(70, 4, -10), fa_l=(94, 0, -20), fist=True, th_r=(-16, 9), sn_r=(-30, 6), th_l=(24, 8), sn_l=(-8, 6), top='tee', bottom='pants', hair='short', wide=1.05), (.3, .2, .15), (.09, .09, .09), (.045, .05, .07)),
 ('surv3', dict(gun=('machete', (.3, -.3, -.9)), lean=3, hunch=7, hpitch=-5, twist=-8, ua_r=(6, 22, 0), fa_r=(18, 22, 0), ua_l=(2, 20, 0), fa_l=(24, 12, 0), fist=True, th_r=(-7, 11), sn_r=(-11, 7), th_l=(11, 10), sn_l=(-2, 7), top='shirt', bottom='pants', hair='short', cap=True, wide=1.08), (.2, .13, .1), (.1, .05, .04), (.06, .055, .045)),
 ('surv4', dict(gun=('rifle', (.12, .5, .86)), lean=2, hunch=4, hpitch=-3, hyaw=-10, twist=-4, ua_r=(24, 26, 0), fa_r=(136, 2, 0), ua_l=(6, 34, 0), fa_l=(30, -22, 0), fist=True, th_r=(-5, 9), sn_r=(-9, 6), th_l=(9, 8), sn_l=(-2, 5), top='tank', bottom='shorts', hair='long', wide=.88), (.32, .22, .16), (.12, .12, .11), (.07, .075, .09)),
]
ALL = [(n, p, s, t, b, False) for n, p, s, t, b in Z] + [(n, p, s, t, b, True) for n, p, s, t, b in S_]
G, NG = map(int, group.split('/'))
for i, (n, p, skin, top, bot, clean) in enumerate(ALL):
    if i % NG != G: continue
    bl = 0 if clean else .38
    mats = dict(skin=mat(n + 'S', skin, .5, bl * .9), top=mat(n + 'T', top, .85, bl), bot=mat(n + 'B', bot, .88, bl * .7), shoes=mat(n + 'H', (.03, .028, .026), .6), hair=mat(n + 'R', (.025, .02, .016), .6), cap=mat(n + 'C', (.09, .02, .02), .8))
    objs, info = human(n, p, mats, seed=i + 1, clean=clean)
    if clean:
        J = info['J']; a = J['r']['wr'] + J['r']['dh'] * .075; kind, d = p['gun']
        f = rifle if kind == 'rifle' else machete
        d = Vector(d); a = a + d.normalized() * (.08 if kind == 'rifle' else .03); objs.append(f(n + '_gun', a, d, Vector((0, 0, 1)) if abs(d.normalized().z) < .8 else Vector((0, 1, .2)), mat(n + 'G', (.02, .02, .022), .3)))
    # un seul maillage par personnage
    for o in bpy.context.selected_objects: o.select_set(False)
    for o in objs: o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]; bpy.ops.object.join(); objs[0].name = objs[0].data.name = n
    me = objs[0].data; mz = min(v.co.z for v in me.vertices)
    for v in me.vertices: v.co.z -= mz
    print('PERSO', n, len(objs[0].data.vertices), '%.1fs' % (time.time() - t0), 'min z %.3f' % min(v.co.z for v in objs[0].data.vertices), flush=True)
bpy.ops.wm.save_as_mainfile(filepath=out)
