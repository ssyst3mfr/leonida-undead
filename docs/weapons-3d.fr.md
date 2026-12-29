[← Retour à la page principale](../README.fr.md) · [English](weapons-3d.md)

# Armes 3D de la boîte mystère

## Vrais modèles des armes dans la boîte mystère (automatique)

La release livre des armes faites de blocs simples : elle ne peut rien contenir du jeu. **Tu n'as rien à faire** : au
premier lancement du jeu avec le mod, il rend les vrais modèles des armes en arrière-plan à partir de ton propre jeu
(sans fenêtre, en priorité basse, sur 2 cœurs, quelques minutes) et fabrique les armes 3D qui flottent au-dessus de la
boîte. Une fois fini, une notification te prévient ; les armes 3D sont là dès la partie suivante.
L'avancement est dans `mods\ZombieMode\outils\vrais-modeles.log`. Après 3 échecs, il n'essaie plus (supprime
`vrais-modeles-2.etat` à côté pour réessayer) ; `real_models=0` dans `ZombieMode.ini` le désactive.

Pour le lancer à la main, ferme le jeu et double-clique sur `mods\ZombieMode\outils\vrais-modeles.bat`.

Le script trouve ton dossier de jeu où qu'il soit : le dossier utilisé la dernière fois, les réglages du lanceur VODKA
(dans `%APPDATA%\app.skuza.vodka` ou à côté de `vodka-launcher.exe`), la liste des jeux de Windows, puis une recherche
sur tes disques. S'il ne le trouve toujours pas, une fenêtre te demande de choisir le dossier, retenu pour la fois suivante.
Tu peux aussi l'indiquer toi-même :
`powershell -ExecutionPolicy Bypass -File mods\ZombieMode\outils\vrais-modeles.ps1 -Game "D:\dossier du jeu"`
(le dossier qui contient `data.rpf`). Il télécharge une seule fois, dans `%LOCALAPPDATA%\LeonidaUndead\outils`
(rien n'est installé dans Windows, et l'empreinte SHA-256 de chaque fichier est vérifiée) :
- l'extracteur [SixNG](https://github.com/holdmysocks/SixNG) v0.49.0 (GPL-3.0, 28 Mo), qui lit les 16 modèles
  d'armes de ton jeu dans un dossier temporaire effacé à la fin ;
- un [Node.js](https://nodejs.org) v26.15.0 portable (41 Mo), seulement si `node` n'est pas déjà installé.

Les nouvelles images remplacent `arme_<nom>.png` / `arme_<nom>_lum.png` dans `mods\ZombieMode\boite\`, et les images
en blocs d'origine sont copiées dans `boite\blocs\`. Si le jeu, un modèle ou le rendu échoue, l'arme garde son image
en blocs. Après une mise à jour du mod (qui remet les images en blocs), le mod les refait tout seul. Pour revenir en arrière, recopie
`boite\blocs\*` dans `boite\`. Les armes 3D sont les 12 fichiers `undead_arme_*.zdr` de `boite3d\` (environ 110 Mo), et leurs couleurs améliorées les 16 `undead_punch_v1_*.zdr` (environ 140 Mo, armes murales comprises) ; une arme qui n'en a
pas garde son image. Ces images et modèles viennent du jeu : garde-les pour toi, ne les partage pas.

## Ce que le mod lance sur ton PC (transparence)

Certains antivirus et assistants IA signalent cette fonction, et ils ont raison de regarder de près : un PowerShell
caché qui télécharge des programmes, c'est aussi ce que font les malwares. Voici exactement ce qui se passe, pour que
tu puisses le vérifier toi-même.

- **Ce qui se lance :** au chargement du jeu, si la boîte a encore les images en blocs ou s'il manque une arme 3D, `ZombieMode.asi` lance
  `powershell.exe -NoProfile -NonInteractive -ExecutionPolicy Bypass -WindowStyle Hidden -File vrais-modeles.ps1 -Auto`
  ([`src/zombie.cpp`](../src/zombie.cpp), `realmodels::start`). Il tourne sans fenêtre, en priorité basse, et hors du
  groupe de processus du jeu pour finir même si tu quittes. `-ExecutionPolicy Bypass` autorise seulement ce script
  non signé ; il ne change aucun réglage de Windows.
- **Ce qu'il télécharge :** seulement SixNG v0.49.0 depuis sa release GitHub et, si `node` manque, Node.js v26.15.0
  depuis nodejs.org. Les deux adresses et empreintes SHA-256 sont figées dans
  [`vrais-modeles.ps1`](../tools/box-render/vrais-modeles.ps1) ; un fichier avec une autre empreinte est supprimé et rien
  ne se lance. Ils vont dans `%LOCALAPPDATA%\LeonidaUndead\outils`.
- **Ce qu'il lit :** pour trouver le jeu, il essaie le dernier dossier utilisé, les réglages du lanceur VODKA et la
  liste des jeux de Windows. Seulement si tout échoue, il liste les **noms de dossiers** de tes disques (C: à Z:,
  profondeur et nombre de dossiers limités) à la recherche de `data.rpf`
  ([`vrais-modeles.js`](../tools/box-render/vrais-modeles.js), `findGame`). Il n'ouvre pas tes fichiers.
- **Ce qu'il écrit :** les 12 images d'armes dans `ZombieMode\boite\` (originaux gardés dans `boite\blocs\`), les 12 armes
  3D dans `ZombieMode\boite3d\`, un
  journal et un compteur d'échecs dans `ZombieMode\outils\`, et le chemin du jeu dans
  `%LOCALAPPDATA%\LeonidaUndead\jeu.txt`.
- **Ce qu'il envoie :** rien. Aucun envoi, aucune télémétrie, aucun compte. Le seul trafic réseau, ce sont les deux
  téléchargements ci-dessus.
- **Comment l'arrêter :** mets `real_models=0` dans `ZombieMode.ini` avant le premier lancement. Le mod ne lance alors
  jamais PowerShell et la boîte garde ses armes en blocs. Tu peux toujours lancer `vrais-modeles.bat` toi-même plus
  tard, avec une fenêtre. Pour effacer ce qui a été téléchargé, supprime `%LOCALAPPDATA%\LeonidaUndead`.
