# Fait l'archive de la release a partir d'un dossier mods installe et teste (le jeu de l'auteur).
# Usage : py tools\make_release.py <dossier mods> <version> [dossier de sortie, release\ sinon] [--all-sounds]
#   --all-sounds : tous les sons du dossier mods, voix et musiques de tiers comprises (voir THIRD-PARTY.md)
#   ex. py tools\make_release.py "C:\jeu GTA\mods" 1.0.0
# Ne garde que les sons faits pour le projet (tools\make_sounds.py, make_box_sounds_horror.py, make_bonus_sounds.py) :
# les sons d'origine inconnue ou de tiers (voix des zombies, sons d'utilisation des bonus, 1re manche) restent dehors.
import hashlib, os, re, shutil, struct, subprocess, sys, zipfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_lang

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
USER_MODEL_TAG = b'leonida-undead:user-model'  # marqueur PNG ecrit par tools\box-render\render.js --models
OUR_SOUNDS = {
    'achat', 'refus', 'touche', 'tue', 'tete', 'manche_debut', 'manche_fin', 'manche_speciale', 'fin_partie',
    'menu_deplace', 'menu_valide', 'boite_ouverture', 'boite_tick', 'boite_arme', 'boite_fermeture', 'bonus_obtenu',
}

# ViceHook officiel, fourni tel quel dans un dossier a part du zip : copier mods\ n'ecrase jamais celui du joueur (issue #5).
# Zip a telecharger a la main : https://github.com/0x000NULL/vicehook/releases/tag/v0.31.0 (empreintes de cette page).
VICEHOOK_ZIP = os.path.join(ROOT, 'third_party', 'vicehook-official', 'ViceHook-0.31.0-windows-x64.zip')
VICEHOOK_ZIP_SHA = 'f28c4b142b94ff1127463a40ebeed7840bb9ad4f5985aed4bb51d05098b0f367'
VICEHOOK_DLL_SHA = '81faa8379dff5af0fbd7de00aa120a9d9850e8a6c6912f29d3ba2862ac433adc'
VICEHOOK_DIR = 'ViceHook (optional - facultatif)'


def official_vicehook(path=VICEHOOK_ZIP):
    """{nom: contenu} de ViceHook.dll et de ses licences ; refuse un zip absent ou different de l'officiel."""
    if not os.path.isfile(path):
        sys.exit('ViceHook officiel absent : ' + path)
    with open(path, 'rb') as f:
        if hashlib.sha256(f.read()).hexdigest() != VICEHOOK_ZIP_SHA:
            sys.exit("ce zip n'est pas le ViceHook officiel attendu : " + path)
    with zipfile.ZipFile(path) as z:
        files = {os.path.basename(n): z.read(n) for n in ('bin/ViceHook.dll', 'LICENSE', 'NOTICE.md')}
    if hashlib.sha256(files['ViceHook.dll']).hexdigest() != VICEHOOK_DLL_SHA:
        sys.exit("ViceHook.dll different de l'officiel dans " + path)
    return files


def user_model_images(folder):
    """PNG marques par render.js --models, sous-dossiers compris (copytree les emballe aussi)."""
    out = []
    for base, _, files in os.walk(folder, followlinks=True):  # comme copytree, qui suit les liens
        for f in files:
            p = os.path.join(base, f)
            if f.lower().endswith('.png') and USER_MODEL_TAG in open(p, 'rb').read():
                out.append(os.path.relpath(p, folder))
    return sorted(out)


MODEL_EXTS = ('.obj', '.mtl', '.gltf', '.glb')  # maillages 3D ; le <nom>.json d'un maillage est refuse a part
PLAYER_TOOLS = ('render.js', 'arme3d.js', 'vrais-modeles.js', 'vrais-modeles.ps1', 'vrais-modeles.bat')


def box_models():
    """kBoxModel de src/zombie.cpp, lu avec la meme regex que tools/box-render/test/weapons-test.js."""
    with open(os.path.join(ROOT, 'src', 'zombie.cpp'), encoding='utf8') as f:
        cpp = f.read()
    return re.findall(r'"([^"]+)"', re.search(r'kBoxModel\[\] = \{([^}]*)\}', cpp).group(1))


def missing_weapon_images(folder):
    """Images d'armes absentes : loadBoxTextures (src/zombie.cpp) coupe toutes les images s'il en manque une."""
    return [f for n in box_models() for f in ('arme_%s.png' % n, 'arme_%s_lum.png' % n)
            if not os.path.isfile(os.path.join(folder, f))]


def model_files(folder):
    """Modeles 3D et leur <nom>.json dans boite/, sous-dossiers compris (scene.json de render.js reste permis)."""
    cfgs = {n + '.json' for n in box_models()}
    return sorted(os.path.relpath(os.path.join(b, f), folder) for b, _, fs in os.walk(folder, followlinks=True)
                  for f in fs if f.lower().endswith(MODEL_EXTS) or f.lower() in cfgs)


def check_boite(boite):
    """Message d'erreur si boite/ ne peut pas partir en release, sinon None."""
    tagged = user_model_images(boite)
    if tagged:
        return 'images rendues avec des modeles du jeu (render.js --models), refaites-les sans --models : ' + ', '.join(tagged)
    models = model_files(boite)
    if models:
        return 'fichiers de modeles 3D dans boite/, a retirer : ' + ', '.join(models)
    missing = missing_weapon_images(boite)
    if missing:
        return "images d'armes manquantes (render.js --weapons, sans --models) : " + ', '.join(missing)
    return None


OLD_BOX = ('base_*.png', 'light_*.png', 'grain_*.png', 'scene.js*')  # boite a l'ecran, retiree en 1.8.0


def stage_box(boite, staged_box):
    err = check_boite(boite)
    if err:
        sys.exit(err)
    # blocs/ : copie des images en blocs faite chez le joueur par outils\vrais-modeles
    shutil.copytree(boite, staged_box, ignore=shutil.ignore_patterns('blocs', '*.tmp', *OLD_BOX))
    # Le rendu automatique peut avoir remplace une image pendant la copie.
    err = check_boite(staged_box)
    if err:
        sys.exit(err)


# boite mystere 3D : faite par tools\boite3d (nos maillages et nos textures), a cote des fichiers de travail qui restent dehors
BOX3D_DIR = os.path.join(ROOT, 'assets', 'boite3d')
BOX3D_FILES = ('undead_box.zdr', 'undead_lid.zdr')


def check_zdr(path):
    """Message d'erreur si ce n'est pas un modele isole complet (RSC8, version, taille annoncee), sinon None."""
    if not os.path.isfile(path):
        return 'modele 3D de la boite absent : ' + path
    with open(path, 'rb') as f:
        head = f.read(16)
    if len(head) < 16 or head[:8] != b'RSC8\xb1\x1f\x00\x00':
        return "ce n'est pas un modele isole du jeu : " + path
    v, p = struct.unpack('<II', head[8:])
    if v & 15 != 0xB or p & 15 != 1 or os.path.getsize(path) != 16 + (v & ~15) + (p & ~15):
        return 'modele 3D de la boite incomplet : ' + path
    return None


def stage_box3d(folder, dst):
    os.makedirs(dst)
    stage_models(folder, BOX3D_FILES, dst)


def stage_models(folder, files, dst):
    for f in files:  # jamais les undead_arme_*.zdr ni undead_punch_v1_*.zdr, faits chez le joueur avec les modeles de son jeu
        err = check_zdr(os.path.join(folder, f))
        if err:
            sys.exit(err)
        shutil.copy2(os.path.join(folder, f), dst)


# machines et salle de test ; le nom et le look des machines sont d'une autre licence : dans le zip, jamais dans le depot
EXTRA3D = [('punch3d', ['undead_punch.zdr'])] + [('perks3d', ['undead_perk_%s.zdr' % n for n in ('juggernog', 'speedcola', 'doubletap', 'quickrevive')])] + \
          [('bonus3d', ['undead_bonus_%s.zdr' % n for n in ('mort', 'double', 'munitions', 'nuke')])] + \
          [('carte3d', ['undead_map_%s.zdr' % n for n in ('dalle', 'mur4', 'mur12', 'tuyaux', 'cadre', 'pilier', 'caisses', 'lampe', 'banc')])]


def stage_extra(dst):
    for folder, files in EXTRA3D:
        stage_models(os.path.join(ROOT, 'assets', folder), files, os.path.join(dst, 'boite3d'))
    for n in ('juggernog', 'speedcola', 'doubletap', 'quickrevive'):
        shutil.copy2(os.path.join(ROOT, 'assets', 'perks3d', 'perk_%s.png' % n), os.path.join(dst, 'ui'))


# les 8 zombies du mod (faits par nous) et le chargeur de VicePeds qui les met dans le jeu au demarrage
PEOPLE_DIR = os.path.join(ROOT, 'assets', 'personnages')
PEOPLE = ['LU %s.character' % n for n in ('Brule', 'Chirurgien', 'Colosse', 'Fossoyeur', 'Mariee', 'Mineur', 'Noye', 'Soldat')]


def stage_people(dst, folder=PEOPLE_DIR):
    """Jamais le contenu d'un dossier de jeu : game.txt, state.json et rpf\\ y disent ou est le jeu de l'auteur."""
    with open(os.path.join(ROOT, 'src', 'zombie.cpp'), encoding='utf8') as f:
        wanted = {n + '.character' for n in re.findall(r'\{"(LU \w+)", 0x', f.read())}
    wanted.discard('LU Chien.character')  # facultatif, jamais fourni
    if wanted != set(PEOPLE):
        sys.exit('zombies du code et de la release differents : ' + ', '.join(sorted(wanted ^ set(PEOPLE))))
    to = os.path.join(dst, 'Custom Characters')
    os.makedirs(os.path.join(to, 'loader'))
    for f in PEOPLE:
        p = os.path.join(folder, f)
        if not os.path.isfile(p) or open(p, 'rb').read(8) != b'GTA6CHAR':
            sys.exit('zombie absent ou abime : ' + p)
        shutil.copy2(p, to)
    shutil.copy2(os.path.join(folder, 'CustomCharacters.exe'), os.path.join(to, 'loader'))
    for f in ('CustomCharacters.dll', 'vicerpf_mods.dll'):
        shutil.copy2(os.path.join(folder, f), dst)


MAPS_DIR = os.path.join(ROOT, 'assets', 'maps')  # cartes du mod, faites par nous (tools/backrooms)


def check_maps(stage):
    """Seules les cartes du mod (assets/maps) partent ; les cartes perso sont partagees a part, par leurs auteurs."""
    ours = {f for _, _, fs in os.walk(MAPS_DIR) for f in fs}
    bad = [f for _, _, fs in os.walk(stage) for f in fs if f not in ours and (f.lower().endswith('.dat') or 'kino' in f.lower())]
    return 'carte perso dans la release : ' + ', '.join(bad) if bad else None


def main():
    every = '--all-sounds' in sys.argv
    sys.argv = [a for a in sys.argv if a != '--all-sounds']
    mods, ver = sys.argv[1], sys.argv[2]
    name = 'LeonidaUndead-v' + ver
    out = sys.argv[3] if len(sys.argv) > 3 else os.path.join(ROOT, 'release')
    stage = os.path.join(out, name)
    shutil.rmtree(stage, ignore_errors=True)
    dst = os.path.join(stage, 'mods')
    os.makedirs(os.path.join(dst, 'ZombieMode', 'sons'))
    shutil.copy2(os.path.join(mods, 'ZombieMode.asi'), dst)
    shutil.copy2(os.path.join(ROOT, 'dist', 'ZombieMode.ini'), dst)
    shutil.copy2(os.path.join(ROOT, 'dist', 'zones.txt'), os.path.join(dst, 'ZombieMode'))
    os.makedirs(os.path.join(stage, VICEHOOK_DIR))
    for f, data in official_vicehook().items():
        with open(os.path.join(stage, VICEHOOK_DIR, f), 'wb') as h:
            h.write(data)
    shutil.copy2(os.path.join(ROOT, 'dist', 'ViceHook-LISEZMOI.txt'), os.path.join(stage, VICEHOOK_DIR, 'README-LISEZMOI.txt'))
    shutil.copytree(MAPS_DIR, os.path.join(dst, 'ZombieMode', 'maps'))
    # dossier des cartes perso, vide : un zip ne garde pas un dossier sans fichier, d'ou le README
    os.makedirs(os.path.join(dst, 'ZombieMode', 'custom map'))
    shutil.copy2(os.path.join(ROOT, 'dist', 'custom-map-README.txt'), os.path.join(dst, 'ZombieMode', 'custom map', 'README.txt'))
    boite = os.path.join(mods, 'ZombieMode', 'boite')
    # ni rendu ni fichier des modeles du jeu de l'utilisateur (render.js --models), et toutes les images d'armes
    stage_box(boite, os.path.join(dst, 'ZombieMode', 'boite'))
    stage_box3d(BOX3D_DIR, os.path.join(dst, 'ZombieMode', 'boite3d'))
    # langues : une traduction incomplete ou dangereuse arrete la release
    bad = make_lang.problems()
    if bad:
        sys.exit('langues :\n' + '\n'.join(bad))
    shutil.copytree(make_lang.LANG, os.path.join(dst, 'ZombieMode', 'lang'))
    # interface : images faites par tools\uibake.cpp (rien du jeu)
    shutil.copytree(os.path.join(ROOT, 'assets', 'ui'), os.path.join(dst, 'ZombieMode', 'ui'))
    # marche, course et attaque des zombies : tools\anims3d, faites par nous
    shutil.copytree(os.path.join(ROOT, 'assets', 'anims'), os.path.join(dst, 'ZombieMode', 'anims'))
    stage_extra(os.path.join(dst, 'ZombieMode'))
    stage_people(dst)
    os.makedirs(os.path.join(stage, 'Map maker'))
    subprocess.run(['node', os.path.join(ROOT, 'tools', 'convertisseur', 'assembler.js'), os.path.join(stage, 'Map maker', 'map-maker.html')], check=True)
    # rendu des vrais modeles chez le joueur, a partir de son propre jeu (rien du jeu n'est livre)
    os.makedirs(os.path.join(dst, 'ZombieMode', 'outils'))
    for f in PLAYER_TOOLS:
        shutil.copy2(os.path.join(ROOT, 'tools', 'box-render', f), os.path.join(dst, 'ZombieMode', 'outils'))
    kept, left = [], []
    if every:
        shutil.copytree(os.path.join(mods, 'ZombieMode', 'sons'), os.path.join(dst, 'ZombieMode', 'sons'), dirs_exist_ok=True)
    for f in sorted(os.listdir(os.path.join(mods, 'ZombieMode', 'sons'))):
        p = os.path.join(mods, 'ZombieMode', 'sons', f)
        if every:
            kept.append(f)
        elif os.path.isfile(p) and f.endswith('.wav') and f[:-4] in OUR_SOUNDS:
            shutil.copy2(p, os.path.join(dst, 'ZombieMode', 'sons'))
            kept.append(f)
        else:
            left.append(f)
    for f in ('LISEZMOI.txt',):
        shutil.copy2(os.path.join(ROOT, 'dist', f), stage)
    for f in ('LICENSE', 'THIRD-PARTY.md'):
        shutil.copy2(os.path.join(ROOT, f), stage)
    # licences de ce qui est compile dans ZombieMode.asi (en-tetes de ViceHook et table NativeDB ; armes de Kerosene) :
    # MIT et BSD demandent que leur texte accompagne chaque copie, zip compris (issue #5)
    lic = os.path.join(stage, 'licenses')
    os.makedirs(lic)
    for src, dst_name in (('third_party/LICENSE-LeonidaUndead-MIT', 'LeonidaUndead-before-1.7.0-MIT.txt'),
                     ('third_party/vicehook/LICENSE', 'ViceHook-LICENSE.txt'), ('third_party/vicehook/NOTICE.md', 'ViceHook-NOTICE.md'),
                     ('third_party/LICENSE-Kerosene', 'Kerosene-LICENSE.txt'), ('third_party/LICENSE-MenyooDX12', 'MenyooDX12-LICENSE.txt'),
                     ('third_party/LICENSE-LuzLink', 'LuzLink-LICENSE.txt'), ('third_party/LICENSE-VISE', 'VISE-LICENSE.txt'),
                     ('third_party/vicehook/data/LICENSE-nativedb', 'NativeDB-LICENSE.txt')):
        shutil.copy2(os.path.join(ROOT, *src.split('/')), os.path.join(lic, dst_name))
    shutil.copytree(os.path.join(ROOT, 'third_party', 'custom-characters'), os.path.join(lic, 'custom-characters'))
    err = check_maps(stage)
    if err:
        sys.exit(err)
    zp = os.path.join(out, name + '.zip')
    with zipfile.ZipFile(zp, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for base, _, files in os.walk(stage):
            for f in files:
                p = os.path.join(base, f)
                z.write(p, os.path.relpath(p, out))
    h = hashlib.sha256(open(zp, 'rb').read()).hexdigest()
    with open(os.path.join(out, 'SHA256SUMS.txt'), 'w', newline='\n') as f:
        f.write(f'{h}  {name}.zip\n')
    print('sons gardes :', len(kept), '| laisses dehors :', ', '.join(left))
    print(zp, os.path.getsize(zp) // 1024, 'Ko', h)


if __name__ == '__main__':
    main()
