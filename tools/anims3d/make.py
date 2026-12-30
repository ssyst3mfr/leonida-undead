"""py make.py <bake.json> : writes assets/anims/undead_anims.zcd. The dictionary keeps the name of the game's one it stands in for."""
import json, os, re, sys
import zcd
HOST = 'gameplay@melee@unarmed@arcade@zombie@standard@attack'
SKIP = re.compile('Toe[12]0|Acromion|Scapula|Collarbone')  # the game's own clips leave them to the game
b = json.load(open(sys.argv[1])); clips = []
for clip, action in (('undead_walk', 'Zombie_Walk'), ('undead_run', 'Zombie_Run'), ('undead_attack', 'Zombie_Attack'), ('undead_rise', 'Zombie_Rise')):
    a = b[action]; rot = {k: v for k, v in a['rot'].items() if not SKIP.search(k)}
    rot['SKEL_ROOT'] = [[-y, x, w, -z] for x, y, z, w in rot['SKEL_ROOT']]  # half a turn: the body rests facing -Y, a ped walks to +Y
    clips.append((clip, 30, zcd.ped_tracks(rot, [[-x, -y, z] for x, y, z in a['root']])))
d = zcd.write(HOST, clips); out = os.path.join(os.path.dirname(__file__), '..', '..', 'assets', 'anims', 'undead_anims.zcd')
open(out, 'wb').write(d); print(len(d), 'bytes,', len(clips[0][2]), 'tracks'); print({c[0]: hex(zcd.joaat(c[0])) for c in clips}, hex(zcd.joaat(HOST)), 'NoMover', hex(zcd.joaat('NoMover_filter')), hex(zcd.joaat('BONEMASK_UPPERONLY')), hex(zcd.joaat('gameplay@melee@unarmed@hit_reacts@stationary')))
