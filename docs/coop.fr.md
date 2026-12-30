[← Retour à la page principale](../README.fr.md) · [English](coop.md)

# Coop

Jouez les mêmes manches avec jusqu'à 3 amis. Il n'y a **aucun serveur et aucun service tiers** : pas de compte, pas de
relais, pas de matchmaking, pas de STUN. Le PC de l'hôte fait tourner la partie et les autres s'y connectent
directement.

1. **F4** → **Paramètres du lobby** → **Créer une partie**. Le mod demande à ta box d'ouvrir le port UDP `27420` (UPnP)
   et affiche un **code d'invitation** du genre `K7F2-9QXA-M3TD-04RB`. **Entrée** sur le code le copie.
2. Tes amis : **F4** → **Paramètres du lobby** → **Rejoindre une partie**, ils tapent ou collent (**Ctrl+V**) le code,
   **Entrée**.
3. Tout le monde voit le même lobby et la même liste de joueurs. L'hôte choisit la **Carte** et appuie sur **Lancer** :
   tous les joueurs partent ensemble dans la zone.

Ce qui est partagé : les manches, les zombies (le PC de l'hôte décide où ils vont et combien de vie ils ont), qui a tué
quoi, et la position, la vie et l'arme de chacun. Chaque joueur garde son argent, sa boutique, ses machines et ses
bonus (une **Nuke** touche tous les zombies pour tout le monde). Un équipier peut relever un joueur à terre : se mettre à côté
et maintenir **E** (4 secondes). Sinon, il revient à la manche suivante. La partie est perdue quand toute l'équipe est à terre. En coop, le menu ne met pas le jeu en pause.

Depuis la v1.7.0, les autres joueurs et les zombies marchent vers leur vraie position avec les animations du jeu, et les positions sont
lissées pour cacher les à-coups de la connexion. **Tout le monde doit avoir la v2.5.0 ou plus récente** : elle ne se connecte pas aux
anciennes. On ne voit pas encore les autres joueurs viser, tirer, sauter ou s'accroupir.

**Si tes amis n'arrivent pas à se connecter :**

- Le code contient seulement l'IP publique et le port de l'hôte. Si la box refuse l'UPnP, ouvre toi-même le port
  **UDP 27420** vers ton PC dans la box (ou change `[coop] port`), ou jouez sur le même réseau avec le **code réseau local**, ou avec Radmin VPN :
  tout le monde rejoint le réseau Radmin de l'hôte et utilise le **code Radmin** affiché dans le lobby (aucun port à ouvrir). On peut aussi taper `IP:port` à la place du code.
- Certains fournisseurs mettent plusieurs clients derrière une même adresse (CGNAT). Le mod le signale ; il ne reste
  alors que le réseau local ou le VPN.
- Le pare-feu Windows peut demander si GTA VI a le droit d'utiliser le réseau la première fois que tu héberges :
  autorise-le.
- Ce qui est envoyé : uniquement les données de la partie (positions, zombies, tirs, ton pseudo et ton personnage), et
  uniquement aux joueurs de ton lobby. L'UPnP ne parle qu'à ta propre box. Fermer le lobby referme le port.

Ton **pseudo** est demandé à la première ouverture du menu et enregistré dans `ZombieMode.ini` ; tu le changes, ainsi que
le corps que voient les autres (**Lucia** ou **Jason**), dans **Paramètres**.
