# Test des refus de make_release (images des modeles du jeu, fichiers de modeles, images d'armes manquantes) :
# py -I tools\test_make_release.py
import os, sys, tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from make_release import USER_MODEL_TAG, box_models, check_boite, official_vicehook, user_model_images, stage_box, stage_box3d, BOX3D_DIR
from unittest.mock import patch
import shutil


def put(d, f, data=b'\x89PNG plain'):
    os.makedirs(os.path.dirname(os.path.join(d, f)), exist_ok=True)
    with open(os.path.join(d, f), 'wb') as h:
        h.write(data)


with tempfile.TemporaryDirectory() as d:
    put(d, 'arme_pm.png')
    put(d, os.path.join('_models', 'arme_pm.PNG'), b'\x89PNG tEXtComment\0' + USER_MODEL_TAG)
    put(d, 'notes.txt', USER_MODEL_TAG)
    got = user_model_images(d)
    assert got == [os.path.join('_models', 'arme_pm.PNG')], got
    assert 'render.js --models' in check_boite(d)

names = box_models()
assert len(names) == 12 and 'pistolet_es9' in names and 'precision_m306' in names, names
with tempfile.TemporaryDirectory() as d:
    for n in names:
        put(d, 'arme_%s.png' % n)
        put(d, 'arme_%s_lum.png' % n)
    put(d, 'scene.json', b'{}')  # ecrit par render.js : permis
    assert check_boite(d) is None, check_boite(d)
    # une seule image manquante coupe toute l'animation de la boite (loadBoxTextures)
    os.remove(os.path.join(d, 'arme_akulus_lum.png'))
    err = check_boite(d)
    assert err and "manquantes" in err and err.endswith('arme_akulus_lum.png'), err
    put(d, 'arme_akulus_lum.png')
    for f in ('pistolet.obj', 'x.MTL', os.path.join('sub', 'w.gltf'), 'w.glb', 'pistolet.json'):
        put(d, f, b'')
        err = check_boite(d)
        assert err and 'modeles 3D' in err and err.endswith(f), (f, err)
        os.remove(os.path.join(d, f))
    assert check_boite(d) is None
    # lien vers un dossier : copytree copie son contenu, il doit donc etre verifie aussi
    with tempfile.TemporaryDirectory() as ext:
        put(ext, 'gun.obj', b'')
        try:
            os.symlink(ext, os.path.join(d, 'lien'), target_is_directory=True)
        except OSError as e:  # Windows sans mode developpeur ni droits admin
            print('lien symbolique indisponible, cas ignore :', e)
        else:
            err = check_boite(d)
            assert err and err.endswith(os.path.join('lien', 'gun.obj')), err
            os.remove(os.path.join(d, 'lien')) if os.name != 'nt' else os.rmdir(os.path.join(d, 'lien'))
    # Simule un rendu qui se termine entre la validation et la copie.
    copy = shutil.copytree
    def race(src, dst, *args, **kwargs):
        if src == d:
            put(src, 'arme_pm.png', USER_MODEL_TAG)
        return copy(src, dst, *args, **kwargs)

    with tempfile.TemporaryDirectory() as out, patch('shutil.copytree', race):
        try:
            stage_box(d, os.path.join(out, 'boite'))
        except SystemExit as exc:
            assert 'arme_pm.png' in str(exc)
        else:
            raise AssertionError('Tagged image accepted during staging')
# ViceHook : seulement l'officiel, avec ses licences ; un zip absent ou modifie est refuse
files = official_vicehook()
assert sorted(files) == ['LICENSE', 'NOTICE.md', 'ViceHook.dll'] and b'MinHook' in files['NOTICE.md'], sorted(files)
with tempfile.TemporaryDirectory() as d:
    put(d, 'faux.zip', b'PK')
    for f in ('faux.zip', 'absent.zip'):
        try:
            official_vicehook(os.path.join(d, f))
        except SystemExit as exc:
            assert f in str(exc)
        else:
            raise AssertionError('ViceHook accepte : ' + f)
# Boite 3D : seulement les deux modeles, complets ; les fichiers de travail restent dehors
def refuse3d(folder, f):
    with tempfile.TemporaryDirectory() as o:
        try:
            stage_box3d(folder, os.path.join(o, 'boite3d'))
        except SystemExit as exc:
            assert f in str(exc), exc
        else:
            raise AssertionError('boite 3D acceptee : ' + f)


with tempfile.TemporaryDirectory() as d:
    out = os.path.join(d, 'out')
    stage_box3d(BOX3D_DIR, out)
    assert sorted(os.listdir(out)) == ['undead_box.zdr', 'undead_lid.zdr'], os.listdir(out)
    good = open(os.path.join(out, 'undead_lid.zdr'), 'rb').read()
    for bad in (good[:-1], b'RSC7' + good[4:], b''):
        put(out, 'undead_lid.zdr', bad)
        refuse3d(out, 'undead_lid.zdr')
    os.remove(os.path.join(out, 'undead_lid.zdr'))
    refuse3d(out, 'undead_lid.zdr')
# Machines et salle de test presentes, aucune carte perso
from make_release import stage_extra, check_maps
with tempfile.TemporaryDirectory() as d:
    os.makedirs(os.path.join(d, 'boite3d')), os.makedirs(os.path.join(d, 'ui'))
    stage_extra(d)
    assert len(os.listdir(os.path.join(d, 'boite3d'))) == 18 and len(os.listdir(os.path.join(d, 'ui'))) == 4
    assert check_maps(d) is None
    put(d, os.path.join('custom map', 'X', 'x.dat'))
    assert 'x.dat' in check_maps(d)
    os.remove(os.path.join(d, 'custom map', 'X', 'x.dat'))
    put(d, os.path.join('maps', 'Backrooms', 'undead_map_backrooms.dat'))
    assert check_maps(d) is None  # la carte du mod part dans le zip
print('OK')
