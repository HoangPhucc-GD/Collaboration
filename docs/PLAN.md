# Collaboration plan

## Where we are
**Stage 1** is a prototype of the interface. It uses data stored on the device only.

## Stages
1. **Interface**: Create menu button, collab list, TURN TO COLLAB, IDs, search, chat window.
2. **Server and sign-in**: a small server for rooms and chat, sign-in with Argon.
3. **Saving**: keep the level on the server, download it when you join.
4. **Live editing**: send every editor action (place, move, rotate, delete, undo, groups, triggers) to the other people in the room.

## Sign-in (Stage 2)
The mod will never ask for a Geometry Dash password. Sign-in will use
[Argon](https://github.com/GlobedGD/argon), which proves who you are without
sending your password to anyone.

## Privacy rules for Stage 2
Stage 2 is the first stage that sends data over the internet, so before the first
connection the mod must:
- show a clear screen saying exactly what is sent (account ID and name, level data, chat messages),
- ask for the player's agreement, and not connect without it,
- allow turning it off again at any time.

## Safety rules
- Everything that comes from the server or other players is untrusted: it is cleaned and checked before use (chat text already goes through `ChatStore::clean`).
- Collab IDs are not secrets. The server will check membership before sending anything.
- Passwords are never handled, stored or logged.

## What Stage 2 needs
A place to run a small server all the time (hosting), and someone responsible for it and for the data it holds.

## Code map
| File | Job |
|---|---|
| `CreatorHook.cpp` | The Collab button in the Create menu |
| `EditorHook.cpp` | TURN TO COLLAB / COLLAB CHAT in the editor pause menu |
| `Popups.cpp` | Collab list, search by ID and chat windows |
| `CollabStore` | The collabs on this device |
| `CollabId` | Making and checking IDs |
| `ChatStore` | Chat messages (in memory) |
| `Account` | Reads the logged-in name |
| `Ui` | Colors and the shared button look |
