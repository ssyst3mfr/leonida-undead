# Test du refus des images rendues avec les modeles du jeu : py -I tools\test_make_release.py
import os, sys, tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from make_release import USER_MODEL_TAG, user_model_images

with tempfile.TemporaryDirectory() as d:
    os.makedirs(os.path.join(d, '_models'))
    open(os.path.join(d, 'arme_pm.png'), 'wb').write(b'\x89PNG plain')
    open(os.path.join(d, '_models', 'arme_pm.PNG'), 'wb').write(b'\x89PNG tEXtComment\0' + USER_MODEL_TAG)
    open(os.path.join(d, 'notes.txt'), 'wb').write(USER_MODEL_TAG)
    got = user_model_images(d)
    assert got == [os.path.join('_models', 'arme_pm.PNG')], got
print('OK')
