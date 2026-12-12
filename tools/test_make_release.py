# Test des refus de make_release (images des modeles du jeu, fichiers de modeles, images d'armes manquantes) :
# py -I tools\test_make_release.py
import os, sys, tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from make_release import USER_MODEL_TAG, box_models, check_boite, user_model_images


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
print('OK')
