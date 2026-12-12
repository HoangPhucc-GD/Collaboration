# Collaboration

Collaboration rooms for the editor with invite IDs and chat, running on a server you choose; live editing is not ready yet.

> **Stage 2.** You can create a collab, send its ID to friends, and chat. Sharing the level itself and editing together are planned for the next stages.

## Quick start

1. Install the **Argon** mod (version 2.0.0-beta.1 or newer). It handles sign-in. Geode normally offers to download it for you.
2. Get a **server address** (see below) and type it in this mod's settings.
3. Open the Create menu, tap **Collab**, and tap **I AGREE** the first time.

Tap the blue **i** button in the Collab window to see these steps and what is set right now.

## The server address (the "IP")

Chat and invite IDs are shared through a small server. The **Server address** setting tells the mod where it is.

### Make one
- **On the same phone as the game:** install Termux (from F-Droid or its GitHub releases), then run the server from the `server` folder of this mod's source code. The steps are in `server/README.md`. The address is `http://127.0.0.1:8787`. This is for testing: friends can't reach your phone.
- **For friends to join:** the server must run all the time on the internet, with `https://`. See `server/README.md`. Or use the address of a server that someone you trust runs for you.

### Turn it on
1. Open this mod's settings.
2. Type the address in **Server address**, for example `http://127.0.0.1:8787` or `https://your-server.com`.
3. Make sure **Online features** is ON.
4. Tap the blue **i** in the Collab window, then **TEST SERVER**: it tells you at once whether the address reaches a server.
5. Open **Create > Collab**. The first time, the mod shows what it will send and waits for your answer.

### Turn it off
- Switch **Online features** OFF. The mod never connects while it is off, and your address is kept.
- Or clear the **Server address** box.
- In the Collab window, **PRIVACY > FORGET ME** makes the mod ask again next time, and **DELETE MY DATA** erases what the server keeps about you.

If the window says *Could not connect*, nothing is listening at that address: the server is not running (Android may have closed Termux) or the address is wrong. Start the server, check it with **TEST SERVER**, then tap **RETRY**.

## What you can do

- **NEW COLLAB:** make a collab and get an ID such as `ABCD-2345`.
- **FIND ID:** type an ID from a friend and **JOIN**.
- **CHAT:** talk with everyone in the collab.
- **COPY:** copy the ID. **X** (tap twice) leaves a collab.
- **PRIVACY:** sign out, forget your agreement, or delete your data from the server.

## Your account and safety

Sign-in uses Argon, so your password is never asked for or sent. The mod only sends your account ID and name, collab names and chat messages, and only to the server address you set and agreed to. Only use servers you trust, and prefer `https://`.

## Community

Questions, ideas and bug reports are welcome on [Discord](https://discord.gg/xppM27hKrt).
