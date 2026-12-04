# Collaboration

A Geode mod for Geometry Dash 2.2091, by **HoangphuccGD**.

> **Stage 1: prototype.** The interface works, but everything stays on your device.
> Nothing is uploaded, nobody else can join, and chat messages are not sent anywhere.

## What works in Stage 1
- A **Collab** button in the Create menu opens your collaboration list
- **TURN TO COLLAB** in the editor pause menu (with a Yes / No question) creates a collab and its ID
- Collab IDs look like `ABCD-2345`; copy them from the list or from the chat window
- **SEARCH BY ID** checks an ID (online search is Stage 2)
- Chat window (messages stay on this device)
- Only the name of the logged-in GD account is read. The mod never asks for a password

## Roadmap
See [docs/PLAN.md](docs/PLAN.md).

1. Interface (this version)
2. Small server, sign-in with Argon, chat and rooms by ID
3. Save the level on the server, download it when joining
4. Live editing together (hardest part)

## Development
This mod was written with the help of an AI assistant (Claude, by Anthropic).

## Install
Needs GD 2.2091, Geode 6.0.0+ and Node IDs 1.24.0+.
Android: `Android/media/com.geode.launcher/game/geode/mods/`
Windows: `<Geometry Dash folder>/geode/mods/`

Community: [Discord](https://discord.gg/xppM27hKrt)
Bugs and suggestions: https://github.com/HoangPhucc-GD/Collaboration/issues
