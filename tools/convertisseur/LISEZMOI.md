# Créateur de maps (un seul fichier HTML)

`node assembler.js <sortie.html>` réunit `zdr.js` (modèles du jeu), `carte.js` (scène Blender, sols, portes, `.dat`), `exemple.js` (map d'exemple),
`ouvrier.js` (Worker, zip), `fiches.json` et `page.html`. GPL-3.0 ; l'écriture des modèles vient d'[OpenSix](https://github.com/mybugga/OpenSix) (GPL-3.0).
`fiches.json` : fiches de shaders de quatre objets du jeu, les mêmes que dans `tools/boite3d/README.md` ; ni image, ni maillage.

Essais : `essai_zdr.js` (octet par octet contre OpenSix), `essai_cas.js` (entrées ratées), `essai_plan.cpp` (le `.dat` lu et parcouru par le code du mod),
`essai_page.js` (la page en `file://` dans un vrai navigateur). Si le format du `.dat` change dans `src/theatreplan.h`, changer aussi la fin de `carte.js`.
