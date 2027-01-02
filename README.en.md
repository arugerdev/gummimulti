![GummiMulti](docs/media/banner-en.webp)

# GummiMulti

[Español](README.md) · [Download](https://github.com/arugerdev/gummimulti/releases/latest) · [Changes](CHANGELOG.md)

A mod to play the Kingdom Hearts III campaign with a friend, each at home. It is the official multiplayer mod of [GummiHub](https://github.com/arugerdev/gummihub).

![Both players against the same enemies](docs/media/clip-combate.webp)

[Video of the mod running](docs/media/gummimulti.mp4) (51 seconds, no sound)

## Install

You both need Kingdom Hearts III on Steam, [GummiHub](https://github.com/arugerdev/gummihub/releases/latest) 0.1.2 or later, the same version of the mod, and to be friends on GummiNet.

1. Find GummiMulti in the GummiHub community and install it.
2. Open the game from GummiHub.

There are no ports to open. To remove it, turn it off in GummiHub.

## Play

1. In the title menu, enter **Play with friends** and choose your friend.
2. Your friend accepts the invitation in that same menu.
3. Each of you loads your own game. You will see each other when you are in the same area.

During the game, the **Multiplayer** section of the pause menu lets you invite, travel to your friend, trade items, change the settings and disconnect. It is not available in the middle of a fight.

![The Multiplayer section of the pause menu](docs/media/clip-menu.webp)

## Kingdom Hearts (the first one)

There is also a GummiMulti for Kingdom Hearts Final Mix, from HD 1.5+2.5 ReMIX on Steam. It is a separate mod: [download](https://github.com/arugerdev/gummimulti/releases?q=kh1) · [changes](kh1/CHANGELOG.md) · [instructions](kh1/pack/README.txt).

Your friend is another Sora in your party, and you share the story, the enemies, the chests, the Gummi ship and the Coliseum cups. It is played with Steam friends, from **Multiplayer** in the title or in the menu.

The rest of this page is about the Kingdom Hearts III mod.

## What is shared

- Enemies and their health.
- The story, its rewards, and the scenes if you are in the same area. They are skipped by vote.
- The munny and orbs that fall, and whatever gets broken.
- How each player looks: clothes, Keyblade, magic, transformations and attractions.
- Munny, items and Keyblades, by trading.

Chests, the Gummi ship and minigames are separate.

## Before you start

- Your saved games are left alone. The mod uses a copy, in `Documents\My Games\KINGDOM HEARTS III\GummiMulti`.
- It is for two players.
- If one falls, the other keeps fighting. "Continue" brings them back.
- If the connection drops, the mod tries to recover it for two minutes.
- Some areas cannot be reached from the menu and you have to get there by playing.

## Rules

- Respect the other person, and do not ruin their game or the story for them.
- Use a legal copy of the game.
- Do not upload game files or other people's data here.
- If something fails, open an [issue](https://github.com/arugerdev/gummimulti/issues) with the version, the area, who invited and what you were doing.

## Build

On Windows, with Rust and g++ (MinGW-w64):

```powershell
cargo install gummiforge --git https://github.com/arugerdev/gummihub --tag v0.1.2 --locked
.\build.ps1
```

The mod is left in `build\`; add it in GummiHub, in **My mods**. How it works inside is explained in [docs/funcionamiento.md](docs/funcionamiento.md), in Spanish.

The Kingdom Hearts one is built with `.\kh1\build.ps1` and only needs g++. Its number is in `kh1/pack/gummihub.json`, and its changes in `kh1/CHANGELOG.md`.

To publish a version, change the number in `mod/gummihub.json`, add its section to `CHANGELOG.md` and push to `main`. GitHub creates the release.

## Licence

[GPL-3.0](LICENSE). A modified version cannot be presented as official from GummiHub.

A fan project, not related to Square Enix or Disney. Kingdom Hearts and its characters belong to their owners.
