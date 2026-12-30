[← Back to the main page](../README.md) · [Français](coop.fr.md)

# Co-op

Play the same waves with up to 3 friends. There is **no server and no third-party service**: no account, no relay,
no matchmaking, no STUN. The host's PC runs the game and the other players connect straight to it.

1. **F4** → **Lobby settings** → **Create lobby**. The mod asks your router to open UDP port `27420` (UPnP) and shows
   an **invite code** like `K7F2-9QXA-M3TD-04RB`. **Enter** on the code copies it.
2. Your friends: **F4** → **Lobby settings** → **Join lobby**, type or paste (**Ctrl+V**) the code, **Enter**.
3. Everyone sees the same lobby and player list. The host picks the **Map** and presses **Start**: all players are sent
   to the zone together.

What is shared: the rounds, the zombies (the host's PC decides where they go and how much health they have), who
killed what, and everyone's position, health and weapon. Each player keeps their own money, shop, machines and
power-ups (a **Nuke** hits every zombie for everybody). A teammate can revive a downed player: stand
next to them and hold **E** (4 seconds). Otherwise they come back at the next round. The game is over when the whole team is down. In co-op the menu does not pause the game.

Since v1.7.0, remote players and zombies walk to their real position with the game's own animations, and positions are smoothed
to hide connection hiccups. **Everyone needs v2.6.0 or newer**: it cannot connect to older versions. You do not see the other players aim,
shoot, jump or crouch yet.

**If your friends cannot connect:**

- The invite code holds the host's public IP and port, nothing else. If the router refuses UPnP, open **UDP 27420** to
  your PC in the router yourself (or change `[coop] port`), or play on the same network with the **local code**, or with Radmin VPN: everyone
  joins the host's Radmin network and uses the **Radmin code** shown in the lobby (no port to open). Anyone can also type `IP:port` instead of a code.
- Some internet providers put you behind a shared address (CGNAT). The mod tells you so; then only the LAN / VPN way
  works.
- Windows Firewall may ask whether GTA VI can use the network the first time you host: allow it.
- What it sends: game data only (positions, zombies, hits, your nickname and character), only to the players in your
  lobby. UPnP talks to your own router only. Closing the lobby closes the port again.

Your **nickname** is asked the first time you open the menu and saved in `ZombieMode.ini`; change it, and the body
the others see (**Lucia** or **Jason**), in **Settings**.
