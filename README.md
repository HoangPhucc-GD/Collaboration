# Collaboration

A Geode mod for Geometry Dash 2.2091, by **HoangphuccGD**.

> **Stage 2.** Rooms, invite IDs and chat work through a server. Sharing the level itself and
> editing together are not there yet (Stages 3 and 4).

## What works
- A **Collab** button in the Create menu opens your collab list
- **NEW COLLAB** makes a collab with an ID such as `ABCD-2345`
- **FIND ID** looks up a friend's ID, and **JOIN** adds you
- **CHAT** with everyone in a collab (refreshes every few seconds)
- Sign-in with the [Argon](https://github.com/GlobedGD/argon) mod: nobody asks for your password
- A consent screen before the first connection, and **PRIVACY** to sign out or delete your data

## Set up
1. Run the server in [`server/`](server/README.md), or use the address of one you trust.
2. In the mod settings, type the **Server address** and keep **Online features** ON.
3. Open the Create menu, tap **Collab**, and agree on the consent screen.

**To turn it off:** switch **Online features** OFF (the address is kept) or clear the address.
The blue **i** button in the Collab window explains this in the game and shows what is set now.

## Roadmap
See [docs/PLAN.md](docs/PLAN.md).

## Development
This mod was written with the help of an AI assistant (Claude, by Anthropic).
The server has automated tests (`server/test_server.py`).

## Install
Needs GD 2.2091, Geode 6.0.0+, Node IDs 1.24.0+ and the Argon mod 2.0.0-beta.1 or newer (Geode normally offers to download it; if not, install it from the Geode mod list).
Android: `Android/media/com.geode.launcher/game/geode/mods/`
Windows: `<Geometry Dash folder>/geode/mods/`

Community: [Discord](https://discord.gg/xppM27hKrt)
Bugs and suggestions: https://github.com/HoangPhucc-GD/Collaboration/issues
