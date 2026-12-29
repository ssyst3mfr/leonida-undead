# Furniture. Origin on the floor, in the middle; the front looks to -Y.
import math, random
from geo import Shape, T
P = {}
def prop(f): P[f.__name__] = f(Shape()) or None; return f
def chaise_(s, wood='bois', seat='tissu_bleu'):
    for x in (-.19, .19):
        s.bar(wood, (x, -.19, 0), (x * .97, -.19, .43), .036); s.bar(wood, (x, .23, 0), (x, .20, .45), .036); s.bar(wood, (x, .20, .43), (x * .95, .285, .94), .036, .03)
        s.bar(wood, (x, -.18, .17), (x, .21, .17), .02)
    s.bar(wood, (-.18, -.19, .24), (.18, -.19, .24), .02); s.bar(wood, (-.18, .22, .20), (.18, .22, .20), .02)
    s.box(wood, (-.205, -.21, .40), (.205, .215, .44)); s.soft(seat, (-.215, -.225, .435), (.215, .20, .485), .02)
    for z, h in ((.58, .03), (.68, .03), (.78, .03), (.885, .065)):
        y = .20 + (z - .43) * .167; m = [(-.185, y), (-.07, y + .022), (.07, y + .022), (.185, y)]
        for a, b in zip(m, m[1:]): s.bar(wood, (a[0], a[1], z), (b[0], b[1], z), h, .018)
@prop
def chaise(s): chaise_(s); return s
@prop
def chaise_rouge(s): chaise_(s, 'bois_rouge', 'tissu_brun'); return s
@prop
def table(s):
    s.box('bois', (-.6, -.375, .71), (.6, .375, .75)); s.box('bois', (-.54, -.315, .62), (.54, .315, .71), skip='t')
    for x in (-.53, .53):
        for y in (-.305, .305): s.box('bois', (x - .03, y - .03, 0), (x + .03, y + .03, .71), .7)
    return s
@prop
def table_basse(s):
    s.box('bois_rouge', (-.6, -.32, .38), (.6, .32, .42)); s.box('bois_rouge', (-.52, -.26, .12), (.52, .26, .14))
    for x in (-.55, .55):
        for y in (-.27, .27): s.box('bois_rouge', (x - .025, y - .025, 0), (x + .025, y + .025, .38))
    return s
def canape_(s, c, w=2.0):
    h = w / 2; s.box('bois', (-h + .08, -.38, .06), (h - .08, .36, .12))
    for x in (-h + .12, h - .12):
        for y in (-.34, .32): s.box('bois', (x - .03, y - .03, 0), (x + .03, y + .03, .08))
    s.soft(c, (-h + .02, -.40, .10), (h - .02, .40, .30), .04); n = max(1, round((w - .4) / .56)); u = (w - .40) / n
    for i in range(n): a = -h + .2 + i * u; s.soft(c, (a + .005, -.43, .29), (a + u - .005, .20, .46), .06, .02); s.add(Shape().soft(c, (a + .01, -.09, 0), (a + u - .01, .09, .48), .07), T(0, .22, .42, rx=-10))
    s.soft(c, (-h + .03, .24, .13), (h - .03, .44, .82), .07)
    for x in (-h, h - .22): s.soft(c, (x, -.44, .08), (x + .22, .42, .62), .08)
    return s
@prop
def canape(s): return canape_(s, 'tissu_fleuri')
@prop
def canape_brun(s): return canape_(s, 'tissu_brun')
@prop
def fauteuil(s): return canape_(s, 'tissu_fleuri', .98)
@prop
def fauteuil_vert(s): return canape_(s, 'tissu_vert', .98)
@prop
def commode(s):
    s.box('bois', (-.6, -.23, .06), (.6, .23, .82)); s.box('bois', (-.63, -.26, .82), (.63, .25, .86)); s.box('bois', (-.56, -.2, 0), (.56, .2, .06), skip='tb')
    for z in (.10, .34, .58):
        for x in (-.575, .01): s.box('bois_rouge', (x, -.245, z), (x + .565, -.23, z + .22), skip='n'); s.box('laiton', (x + .22, -.262, z + .10), (x + .34, -.245, z + .12), skip='n')
    return s
@prop
def classeur(s):
    s.box('plastique', (-.23, -.30, 0), (.23, .30, 1.32))
    for i in range(4): z = .03 + i * .32; s.box('plastique', (-.21, -.315, z), (.21, -.30, z + .30), skip='n'); s.box('metal', (-.06, -.335, z + .20), (.06, -.315, z + .22)); s.box('papier', (-.05, -.318, z + .24), (.05, -.315, z + .28), skip='n')
    return s
@prop
def etagere(s):
    for x in (-.45, .42): s.box('bois', (x, -.15, 0), (x + .03, .15, 1.9))
    s.box('bois', (-.42, .13, 0), (.42, .15, 1.9)); r = random.Random(4)
    for i in range(6):
        z = .05 + i * .36; s.box('bois', (-.42, -.15, z), (.42, .13, z + .025)); x = -.40
        while i < 5 and x < .30:
            w, h = r.uniform(.025, .06), r.uniform(.18, .28)
            if r.random() < .75: s.box(r.choice(['rouge', 'vert', 'bleu', 'tissu_brun', 'papier', 'carton']), (x, -.11, z + .025), (x + w, .08, z + .025 + h))
            x += w + (.10 if r.random() < .15 else .004)
    return s
@prop
def bureau(s):
    s.box('bois_clair', (-.7, -.35, .70), (.7, .35, .74)); s.box('metal', (-.68, -.33, 0), (-.64, .33, .70)); s.box('plastique', (.26, -.32, .05), (.66, .32, .70)); s.box('metal', (-.64, .28, .30), (.26, .30, .70))
    for z in (.10, .30, .50): s.box('plastique', (.28, -.335, z), (.64, -.32, z + .18), skip='n'); s.box('metal', (.41, -.35, z + .11), (.51, -.335, z + .125))
    return s
@prop
def chaise_bureau(s):
    for i in range(5): a = i * 1.2566; s.bar('plastique_noir', (0, 0, .10), (.27 * math.cos(a), .27 * math.sin(a), .07), .035); s.lathe('plastique_noir', [(.028, 0), (.028, .05)], 6, (.27 * math.cos(a), .27 * math.sin(a)))
    s.lathe('metal', [(.025, .08), (.025, .44)], 8); s.soft('tissu_vert', (-.23, -.24, .44), (.23, .22, .53), .04); s.bar('plastique_noir', (0, .20, .46), (0, .27, .75), .04, .02); s.soft('tissu_vert', (-.20, .22, .62), (.20, .29, 1.02), .035); return s
@prop
def matelas(s):
    s.soft('matelas', (-.45, -.95, 0), (.45, .95, .20), .05); s.box('bleu', (-.453, -.4, .085), (.453, -.36, .115), skip='tb'); return s
@prop
def tele(s):
    s.box('plastique_noir', (-.31, -.18, .02), (.31, .10, .50)); s.box('plastique_noir', (-.22, .10, .08), (.22, .30, .42), skip='s'); s.box('bois', (-.33, -.20, 0), (.33, .12, .03)); s.poly('neige', [(-.27, -.190, .10), (.14, -.190, .10), (.14, -.190, .45), (-.27, -.190, .45)], [(0, 0), (1, 0), (1, 1), (0, 1)], n=(0, -1, 0))
    for z in (.36, .28): s.add(Shape().lathe('metal', [(.022, 0), (.018, .02)], 8), T(.225, -.18, z, rx=90))
    s.bar('metal', (.05, 0, .50), (.25, .05, .85), .008); s.bar('metal', (-.05, 0, .50), (-.22, .08, .82), .008); return s
@prop
def ordinateur(s):
    s.box('plastique', (-.22, -.20, 0), (.22, .22, .12)); s.box('plastique', (-.20, -.17, .13), (.20, .08, .50)); s.box('plastique', (-.14, .08, .18), (.14, .24, .45), skip='s'); s.poly('ecran', [(-.155, -.179, .19), (.155, -.179, .19), (.155, -.179, .45), (-.155, -.179, .45)], [(0, 0), (1, 0), (1, 1), (0, 1)], n=(0, -1, 0)); s.box('plastique', (-.21, -.44, 0), (.21, -.28, .025)); s.box('acier_sombre', (.02, -.21, .04), (.18, -.20, .06), skip='n'); return s
@prop
def lampadaire(s): s.lathe('laiton', [(.15, 0), (.15, .02), (.03, .05), (.012, .08), (.012, 1.42)], 12); s.lathe('papier', [(.23, 1.36), (.14, 1.66)], 14, cap=False); s.lathe('neon', [(.04, 1.42), (.055, 1.48), (.03, 1.55), (0, 1.57)], 8); return s
@prop
def carton(s): s.box('carton', (-.25, -.2, 0), (.25, .2, .34)); s.box('papier', (-.25, -.03, .3405), (.25, .03, .348), skip='b'); s.box('papier', (-.12, -.208, .10), (.05, -.2, .22), skip='n'); return s
@prop
def carton_ouvert(s):
    s.box('carton', (-.25, -.2, 0), (.25, .2, .30), skip='t'); s.poly('carton', [(-.24, -.19, .05), (.24, -.19, .05), (.24, .19, .05), (-.24, .19, .05)], n=(0, 0, 1))
    s.bar('carton', (-.25, 0, .30), (-.40, 0, .24), .006, .4); s.bar('carton', (.25, 0, .30), (.36, 0, .40), .006, .4); s.box('papier', (-.15, -.10, .05), (.1, .12, .26)); return s
def porte_(s, w, h, m='bois_rouge', x0=None, side=1):   # wooden leaf with panels, both faces
    a = -w / 2 if x0 is None else x0; b = a + w; s.box(m, (a, -.025, 0), (b, .025, h))
    for y, n in ((-.025, -1), (.025, 1)):
        for z0, z1 in ((.18, .88), (1.05, h - .16)):
            for u0, u1 in ((a + .12, (a + b) / 2 - .05), ((a + b) / 2 + .05, b - .12)): s.box(m, (u0, min(y, y + n * .014), z0), (u1, max(y, y + n * .014), z1), skip='n' if n < 0 else 's')
        k = b - .07 if side > 0 else a + .07; s.add(Shape().lathe('laiton', [(.03, 0), (.03, .008), (.012, .012), (.012, .04), (.03, .05), (.03, .075), (0, .085)], 10), T(k, y, 1.0, rx=90 if n < 0 else -90))
@prop
def porte(s): porte_(s, 1.0, 2.1); return s
def porte_metal_(s, w, h, x0, side=1):
    a, b = x0, x0 + w; s.box('acier_sombre', (a, -.035, 0), (b, .035, h)); 
    for y0, y1, k in ((-.05, -.035, 'n'), (.035, .05, 's')):
        s.box('danger', (a + .04, y0, .12), (b - .04, y1, .42), skip=k); s.box('metal', (a + .04, y0, 1.28), (b - .04, y1, h - .10), skip=k); s.box('verre' if 0 else 'vide', (a + .25, y0 - .009 if k == 'n' else y0, 1.45), (b - .25, y1 if k == 'n' else y1 + .009, 1.95), skip=k)
        z = b - .12 if side > 0 else a + .12; s.box('metal', (z - .02, y0 - .04 if k == 'n' else y1, .9), (z + .02, y0 if k == 'n' else y1 + .04, 1.25))
@prop
def echelle(s):
    for x in (-.24, .24): s.bar('bois_clair', (x, -.35, 0), (x * .75, 0, 2.2), .05, .03); s.bar('bois_clair', (x, .35, 0), (x * .75, .03, 2.15), .04, .03)
    for i in range(1, 8): z = i * .28; k = 1 - .25 * z / 2.2; y = -.35 * (1 - z / 2.2); s.box('bois_clair', (-.24 * k, y - .04, z - .012), (.24 * k, y + .04, z + .012))
    return s
@prop
def plante(s):
    s.lathe('carton', [(.13, 0), (.19, .32), (.17, .32), (.16, .27), (0, .27)], 12, cap=False); r = random.Random(2)
    for i in range(16):
        a = i * 2.4; l = r.uniform(.35, .7); h = r.uniform(.5, 1.0); d = (math.cos(a), math.sin(a)); w = (-d[1] * .035, d[0] * .035); A, B, C = (0, 0, .28), (d[0] * l * .5, d[1] * l * .5, .28 + h), (d[0] * l, d[1] * l, .28 + h * .75)
        for q, e in ((A, B), (B, C)):
            f = [(q[0] - w[0], q[1] - w[1], q[2]), (q[0] + w[0], q[1] + w[1], q[2]), (e[0] + w[0], e[1] + w[1], e[2]), (e[0] - w[0], e[1] - w[1], e[2])]; s.poly('plante', f); s.poly('plante', f[::-1])
    return s
@prop
def fontaine_eau(s): s.box('blanc', (-.16, -.16, 0), (.16, .16, .95)); s.box('plastique_noir', (-.11, -.175, .62), (.11, -.16, .80)); s.box('rouge', (-.06, -.19, .74), (-.03, -.175, .77)); s.box('bleu', (.03, -.19, .74), (.06, -.175, .77)); s.lathe('bleu', [(.05, .95), (.135, 1.03), (.135, 1.32), (.12, 1.36), (0, 1.37)], 14, cap=False); return s
@prop
def panneau_sol(s):
    for k in (-1, 1): s.add(Shape().box('jaune_vif', (-.15, -.01, 0), (.15, .01, .62)).box('plastique_noir', (-.06, -.018, .12), (.06, .018, .34)).box('rouge', (-.10, -.018, .40), (.10, .018, .46)), T(0, k * .13, 0, rx=k * 12))
    return s
@prop
def corbeille(s): s.lathe('acier_sombre', [(.12, 0), (.16, .32), (.15, .32), (.11, .02), (0, .02)], 12, cap=False); return s
@prop
def frigo(s): s.soft('blanc', (-.32, -.30, .03), (.32, .32, 1.68), .04); s.box('metal', (-.30, -.345, 1.15), (-.27, -.30, 1.50)); s.box('metal', (-.30, -.345, .65), (-.27, -.30, 1.05)); s.box('plastique_noir', (-.31, -.309, 1.09), (.31, -.29, 1.105)); return s
@prop
def lit(s):
    for x in (-.47, .44): s.box('metal', (x, -1, .25), (x + .03, 1, .29))
    for y, h in ((-1, .6), (.97, .95)):
        for x in (-.47, .44): s.box('metal', (x, y, 0), (x + .03, y + .03, h))
        s.box('metal', (-.47, y, h - .03), (.47, y + .03, h)); [s.box('metal', (x, y + .01, .29), (x + .015, y + .025, h)) for x in (-.3, -.15, 0, .15, .3)]
    s.add(P['matelas'], T(0, 0, .29, s=.97)); return s
@prop
def horloge(s): s.add(Shape().lathe('plastique_noir', [(.17, 0), (.17, .04), (.15, .045)], 20, cap=False).poly('horloge', [(.15 * math.cos(i * math.pi / 10), .15 * math.sin(i * math.pi / 10), .04) for i in range(20)], [(.5 + .5 * math.cos(i * math.pi / 10), .5 + .5 * math.sin(i * math.pi / 10)) for i in range(20)], n=(0, 0, 1)), T(rx=90)); return s
@prop
def exit_(s):
    s.box('acier_sombre', (-.24, -.03, 0), (.24, .03, .24)); [s.poly('exit', [(-.22, k * .039, .02), (.22, k * .039, .02), (.22, k * .039, .22), (-.22, k * .039, .22)], [(0, 0), (1, 0), (1, 1), (0, 1)] if k < 0 else [(1, 0), (0, 0), (0, 1), (1, 1)], n=(0, k, 0)) for k in (-1, 1)]; s.bar('metal', (-.15, 0, .24), (-.15, 0, .5), .015); s.bar('metal', (.15, 0, .24), (.15, 0, .5), .015); return s
@prop
def prise(s): s.box('blanc', (-.04, -.018, 0), (.04, 0, .12), skip='n'); [s.box('plastique_noir', (x, -.025, z), (x + .006, -.018, z + .02), skip='n') for z in (.025, .075) for x in (-.015, .009)]; return s
@prop
def grille(s): s.box('metal', (-.3, -.3, -.02), (.3, .3, 0), skip='t'); [s.box('plastique_noir', (-.26, y, -.028), (.26, y + .03, -.02), skip='t') for y in (-.24, -.17, -.10, -.03, .04, .11, .18)]; return s
@prop
def telephone(s): s.soft('rouge', (-.10, -.11, 0), (.10, .11, .07), .025); s.soft('rouge', (-.13, .02, .08), (.13, .08, .13), .025); s.lathe('blanc', [(.05, .07), (.05, .078)], 12, (0, -.04)); return s
# party
def ballon_(s, c): s.lathe(c, [(0, 1.2), (.03, 1.205), (.10, 1.27), (.145, 1.38), (.145, 1.45), (.11, 1.54), (.05, 1.58), (0, 1.585)], 12, cap=False); s.tube('blanc', [(0, 0, 0), (.02, .01, .4), (-.01, 0, .8), (0, 0, 1.2)], .003, 4); return s
@prop
def ballon_rouge(s): return ballon_(s, 'rouge')
@prop
def ballon_bleu(s): return ballon_(s, 'bleu')
@prop
def ballon_jaune(s): return ballon_(s, 'jaune_vif')
@prop
def ballon_rose(s): return ballon_(s, 'rose')
@prop
def table_fete(s):
    s.add(P['table']); s.box('rose', (-.64, -.42, .752), (.64, .42, .758)); [s.box('rose', a, b) for a, b in (((-.64, -.425, .40), (.64, -.42, .758)), ((-.64, .42, .40), (.64, .425, .758)), ((-.645, -.42, .40), (-.64, .42, .758)), ((.64, -.42, .40), (.645, .42, .758)))]
    s.lathe('blanc', [(.20, .758), (.20, .765)], 16); s.lathe('rose', [(.17, .765), (.17, .86)], 16); s.lathe('blanc', [(.172, .86), (.16, .88)], 16); s.lathe('blanc', [(.11, .88), (.11, .95)], 14); [s.box('jaune_vif' if i % 2 else 'bleu', (.07 * math.cos(i) - .006, .07 * math.sin(i) - .006, .95), (.07 * math.cos(i) + .006, .07 * math.sin(i) + .006, 1.03)) for i in range(6)]
    for i, (x, y) in enumerate(((-.42, -.25), (.42, -.25), (-.42, .25), (.42, .25))): s.lathe('papier', [(.10, .759), (.11, .77)], 10, (x, y)); s.lathe(['rouge', 'bleu', 'vert', 'jaune_vif'][i], [(.07, .77), (0, .95)], 10, (x, y), cap=False)
    return s
# research outpost
@prop
def projecteur(s):
    for a in (0, 2.094, 4.189): s.bar('jaune_vif', (0, 0, .7), (.45 * math.cos(a), .45 * math.sin(a), 0), .025)
    s.bar('metal', (0, 0, .6), (0, 0, 1.75), .03); s.box('metal', (-.42, -.02, 1.73), (.42, .02, 1.77))
    for x in (-.25, .25): s.add(Shape().box('jaune_vif', (-.17, -.05, -.11), (.17, .06, .11)).poly('neon', [(-.15, -.058, -.09), (.15, -.058, -.09), (.15, -.058, .09), (-.15, -.058, .09)], n=(0, -1, 0)), T(x, -.05, 1.9, rx=15))
    return s
@prop
def armoire(s):
    s.box('acier_sombre', (-.3, -.35, 0), (.3, .35, 2.0)); r = random.Random(8)
    for i in range(13): z = .10 + i * .14; s.box('plastique_noir', (-.27, -.362, z), (.27, -.35, z + .12), skip='n'); [s.box(r.choice(['neon', 'rouge', 'vert', 'jaune_vif']), (-.23 + k * .05, -.366, z + .05), (-.215 + k * .05, -.362, z + .065), skip='n') for k in range(10) if r.random() < .5]
    return s
@prop
def caisse(s):
    s.box('bois_clair', (-.4, -.3, .03), (.4, .3, .57))
    for z in (0, .52): s.box('bois', (-.43, -.33, z), (.43, .33, z + .08))
    for x in (-.43, .35): s.box('bois', (x, -.33, .08), (x + .08, .33, .52))
    return s
@prop
def barriere(s):
    for x in (-.6, .6): s.box('metal', (x - .02, -.25, 0), (x + .02, .25, .04)); s.box('metal', (x - .02, -.02, 0), (x + .02, .02, 1.0))
    s.box('danger', (-.7, -.03, .72), (.7, .03, .95)); s.box('danger', (-.7, -.03, .30), (.7, .03, .45)); return s
@prop
def ventilateur(s):
    s.add(Shape().lathe('acier_sombre', [(.5, -.12), (.5, .12)], 20, cap=False).lathe('metal', [(.47, .12), (.47, -.12)], 20, cap=False).lathe('metal', [(.08, -.05), (.08, .05)], 10), T(0, 0, .55, rx=90)); [s.add(Shape().box('metal', (-.05, -.01, .08), (.05, .01, .44)), T(0, 0, .55) @ T(ry=k * 72) @ T(rz=25)) for k in range(5)]; s.box('acier_sombre', (-.3, -.2, 0), (-.24, .2, .12)); s.box('acier_sombre', (.24, -.2, 0), (.3, .2, .12)); return s
# pool
@prop
def rampe_inox(s):
    for x in (-.25, .25): s.tube('metal', [(x, -.35, 0), (x, -.35, .55), (x, -.31, .70), (x, -.20, .78), (x, -.05, .78), (x, .10, .70), (x, .22, .50), (x, .28, .2), (x, .30, -.5)], .024, 10); s.lathe('metal', [(.05, 0), (.05, .02)], 10, (x, -.35))
    for z in (-.15, -.36): s.box('metal', (-.25, .24, z), (.25, .34, z + .02))
    return s
@prop
def bouee(s):
    n = 20
    for i in range(n):
        for j in range(8):
            f = lambda i, j: ((.36 + .11 * math.cos(j * math.pi / 4)) * math.cos(i * 2 * math.pi / n), (.36 + .11 * math.cos(j * math.pi / 4)) * math.sin(i * 2 * math.pi / n), .10 + .11 * math.sin(j * math.pi / 4)); a = (i + .5) * 2 * math.pi / n; b = (j + .5) * math.pi / 4
            s.poly('rouge' if i // 2 % 2 else 'blanc', [f(i, j), f(i + 1, j), f(i + 1, j + 1), f(i, j + 1)], n=(math.cos(a) * math.cos(b), math.sin(a) * math.cos(b), math.sin(b)), smooth=True)
    return s
@prop
def transat(s):
    for x in (-.3, .27): s.box('blanc', (x, -.95, .28), (x + .03, .35, .33)); [s.box('blanc', (x, y, 0), (x + .03, y + .04, .30)) for y in (-.85, .25)]; s.bar('blanc', (x + .015, .30, .30), (x + .015, .85, .80), .03, .05)
    for i in range(10): s.box('blanc', (-.29, -.93 + i * .125, .33), (.29, -.93 + i * .125 + .09, .345))
    for i in range(6): y = .34 + i * .09; z = .35 + i * .082; s.bar('blanc', (-.29, y, z), (.29, y, z), .015, .08)
    return s
P = {k: v for k, v in P.items() if v}
