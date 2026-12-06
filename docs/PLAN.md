# Collaboration plan

## Where we are
**Stage 2** is done (not yet tried in the game): rooms, invite IDs and chat run through a small server, and sign-in uses Argon.
Level contents and live editing are **not** there yet.

## Stages
1. **Interface**: done.
2. **Server and sign-in**: done. See `server/README.md`.
3. **Saving**: keep the level on the server and download it when you join.
4. **Live editing**: send every editor action (place, move, rotate, delete, undo, groups, triggers) to the other people in the room.

## How sign-in works
The mod never sees or asks for a Geometry Dash password.
1. The player agrees on the consent screen (what is sent, to which server).
2. [Argon](https://github.com/GlobedGD/argon) (version 2, installed as its own mod) proves who the player is and gives a short-lived token. The token is never cached.
3. The mod sends only that token to our server. The server asks Argon (`POST /v2/token/validate`), takes the account ID and name from Argon's answer (never from the client), forgets the token, and answers with its own random session.
4. The session lives in memory only. Closing the game ends it. A session belongs to the server that gave it out: if the server address is changed, it is dropped and never sent to the new one.

The Argon token works for other Argon-based services too, so it is only ever sent to the server address the player agreed to.

## Privacy rules
- Nothing is sent before the player agrees. Changing the server address asks again.
- The consent screen says what is sent: account ID and name, collab names, chat messages, and whether the address is encrypted.
- **PRIVACY** in the list signs out, forgets the consent, or deletes everything the server holds.

## Safety rules
- Everything that comes from the server is untrusted and checked before use (`NetParse`, `Text`).
- Collab IDs are not secrets. The server checks membership before it shows or accepts anything.
- Passwords are never handled, stored or logged.

## Code map
| File | Job |
|---|---|
| `CreatorHook.cpp` | The Collab button in the Create menu |
| `Popups.hpp`, `NetPopup.cpp`, `ListPopups.cpp`, `ChatPopup.cpp` | All windows |
| `Net.cpp` | Settings, consent, sign-in and requests |
| `NetParse.cpp` | Reads the server's answers safely |
| `CollabId`, `Text` | IDs and text cleaning |
| `Account` | Reads the logged-in name |
| `Ui` | Colors and the shared button look |
| `server/` | The server, its tests and a Dockerfile |
