# The Backrooms map

How the map in `assets/maps/Backrooms` is made. Everything is built by script in Blender 5.2, nothing comes from another game or from a
model site. The chalk drawings of the wall weapons are traced from side views of the weapons, so the player recognises them.

```
py -X utf8 textures.py                                              # every texture, in textures/
blender -b --factory-startup -P construire.py                       # backrooms.blend and backrooms.glb
node convertir.js                                                   # sortie/Backrooms: the .dat and the .zdr files, with the converter of the mod
node map_check.js check backrooms.glb --html <map-maker.html>       # size, rooms, doors, spawns, lamps, triangles
blender -b backrooms.blend -P zfight.py                             # surfaces that would flicker
blender -b backrooms.blend -P trous.py                              # holes in the walls
blender -b backrooms.blend -P rendu.py -- depart,piscine,seuil      # pictures at eye height
```

`craie.py` redraws the chalk weapons; it needs side views of the weapons (`craie/*.npz`), which are not in the repository.
Copy the two folders `craie/` and `textures/` next to the scripts before building.
