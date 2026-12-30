[← Back to the main page](../README.md) · [Français](custom-maps.fr.md)

# Custom maps

**Where to get them:** apart from our own **Backrooms**, already in the mod, maps are not in the zip and not on this page. The community shares them on the **[Discord server](https://discord.gg/pPHJhqWk2c)**,
in the custom maps channel, including classic zombies maps from other games.

**Install a map:** put its folder in `mods\ZombieMode\custom map\`, with all its files (`.dat` and `.zdr`), names unchanged, then
**F4** → **Custom map**. The line only shows when there is at least one map. In co-op every player needs the same map.

**Make a map:** the zip has `Map maker\map-maker.html`. Double-click it: it opens in your browser, works offline and sends nothing. Drop
a Blender export (`.glb`) in it and it gives you the finished map in a zip. The page lists the names to give your objects and
has a sample map to start from. Lamps can flicker, die, pulse or cut out together: name them as the page says. Use models you made yourself or have the right to share.

**Time and weather of a map** (since v2.4.0, optional): put a text file named `map.ini` in the map's folder, with `[map]` on the first line, then
`hour=13` (0 to 23) and `weather=sunny`. Without it, the map is played at night like the others.
