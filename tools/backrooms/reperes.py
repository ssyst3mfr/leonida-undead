# Empties read by the converter: start, machines, wall guns, zombie spawns.
FR = {'-Y': 0, '+X': 90, '+Y': 180, '-X': 270}; HY = dict(BOX=.45, UPGRADE=.65, PERK_1=.40, PERK_2=.52, PERK_3=.38, PERK_4=.47)
def empty(n, x, y, z, a=0): o = D.objects.new(n, None); o.location = (x, y, z); o.rotation_euler = (0, 0, math.radians(a)); o.empty_display_size = .5; coll('Reperes').objects.link(o)
empty('START', -1.0, -22.6, 0, 180)
MACH = (('PERK_4', 11, -10.0, '-X'), ('PERK_1', -6.0, -7, '+Y'), ('BOX', 30, -8.6, '-X'), ('PERK_2', 30, 9.4, '-X'), ('PERK_3', -24.6, 25, '-Y'), ('UPGRADE', 29.75, 19.6, '-X'))
for n, x, y, f in MACH: a = math.radians(FR[f]); o = HY[n] + t + .05; empty(n, x + math.sin(a) * o, y - math.cos(a) * o, 0, FR[f])
GUN = {2: (-11, -12.4, '+X'), 3: (-2.6, -9.0, '-X'), 5: (-30, -22.4, '+X'), 7: (-15, -15.4, '+X'), 9: (18.4, -12.0, '-X'), 6: (9.3, 5, '-Y'), 1: (-20, 10.8, '-X'), 10: (-11, 5.4, '-X'), 4: (11, 8.7, '+X'), 8: (-5.0, 15.4, '+Y'), 11: (17, 15.9, '-X')}
for n, (x, y, f) in GUN.items(): a = math.radians(FR[f]); empty(f'GUN_{n:02d}', x + math.sin(a) * (t + .1), y - math.cos(a) * (t + .1), 1.35, FR[f])
CRAIE = json.load(open(os.path.join(HERE, 'craie', 'tailles.json')))                                # chalk drawing of each weapon, above every other picture of the wall
for n, (x, y, f) in GUN.items(): a = math.radians(FR[f]); mark(f'craie_{n:02d}', x, y, 1.45, (round(math.sin(a)), -round(math.cos(a)), 0), *CRAIE[str(n)])
f = os.path.join(HERE, 'spawns.json')
if os.path.exists(f): [empty(n, *p) for n, p in json.load(open(f)).items()]
