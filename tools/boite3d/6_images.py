# PNG de assets/boite3d -> images brutes BGRA lues par l'adaptateur C#.  py tools\boite3d\6_images.py <dossier de sortie>
# surface = metal (rouge), rugosite (vert), occlusion (bleu), le format des cartes de surface du jeu.
import os, struct, sys
from PIL import Image

src = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'assets', 'boite3d')
out = sys.argv[1]
os.makedirs(out, exist_ok=True)


def save(name, im):
    with open(os.path.join(out, name + '.bgra'), 'wb') as f:
        f.write(struct.pack('<II', *im.size) + im.convert('RGBA').tobytes('raw', 'BGRA'))


for nm in ('caisse', 'couvercle'):
    get = lambda k: Image.open(os.path.join(src, nm + '_' + k + '.png'))
    save(nm + '_couleur', get('couleur').convert('RGB'))
    nr, ng, nb = get('normale').convert('RGB').split()
    save(nm + '_normale', Image.merge('RGB', (nr, ng.point(lambda v: 255 - v), nb)))  # vert inverse : Blender (OpenGL) -> jeu (DirectX)
    m, r = get('metal').convert('L'), get('rugosite').convert('L')
    save(nm + '_surface', Image.merge('RGB', (m, r, Image.new('L', m.size, 255))))
