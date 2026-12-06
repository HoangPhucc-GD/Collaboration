# Collaboration server

A small server for the Collaboration mod: rooms with invite IDs, chat, and sign-in with Argon.
It needs **Python 3.9 or newer and nothing else** (no packages to install). It uses the Argon **v2** API.

## Run it

**On a computer**
```
python3 collab_server.py
```

**On the same Android phone as the game (Termux)**
Install Termux from F-Droid or from its GitHub releases (the Google Play version is old), then:
```
pkg update
pkg install python git
git clone https://github.com/HoangPhucc-GD/Collaboration
cd Collaboration/server
python3 collab_server.py
```
Leave Termux open while you play. In the mod settings set **Server address** to `http://127.0.0.1:8787`.
This is only for testing on your own phone: friends cannot reach it.

## Let friends join
The server must be reachable from the internet over **HTTPS** and keep its database file.
- Use a host that runs Python or Docker 24/7 and has a persistent disk. Many free hosts put the
  service to sleep, or delete files when it restarts, so check this before you rely on one.
- A `Dockerfile` is included. Mount a disk at `/data`.
- Set **Server address** in the mod settings to the HTTPS address you get, for example `https://my-collab.example.com`.
- Do not put a plain `http://` server on the internet: sessions and chat would travel unprotected.
  The mod warns about this on its consent screen.

## Settings (environment variables)
| Name | Default | Meaning |
|---|---|---|
| `HOST` | `127.0.0.1` | address to listen on (`0.0.0.0` for all) |
| `PORT` | `8787` | port |
| `COLLAB_DB` | `collab.db` | path of the SQLite file |
| `ARGON_URL` | `https://argon.globed.dev` | the Argon server that checks sign-in tokens (`/v2/token/validate`) |
| `TRUST_PROXY` | (off) | set to `1` only if the server runs behind **one** reverse proxy that adds `X-Forwarded-For` (most hosting platforms do) |

## What it stores
Account ID and name (the name comes from Argon, not from the player), collabs and their members,
chat messages (the latest 500 per collab), and hashes of session tokens.
It never stores a password or an Argon token. Players can erase everything with **PRIVACY > DELETE MY DATA** in the mod.
Back up the database file if the data matters to you.

## Safety rules it follows
- The Argon token is checked once, then thrown away. After that the player holds a random session token and only its hash is stored.
- Who the player is comes from Argon's answer. An account ID or name sent by the client is ignored, so nobody can sign in as somebody else.
- Every text is cleaned (printable ASCII, limited length) before it is stored.
- Every action checks that the player is allowed to do it (for example, only members can read or write a chat).
- Requests are limited per session and sign-ins per address. Behind a proxy, set `TRUST_PROXY=1`, otherwise every player looks like the same address and sign-ins are limited together. Do not set it when the server is reachable directly: the header could be faked.
- A connection that stays silent for 15 seconds is closed.
- The log shows the method, path and status only, never headers or bodies.

## API
Every call is `POST` with a JSON body, except `GET /v1/status`. All need `Authorization: Bearer <session>` except `/v1/auth` and `/v1/status`.

| Path | Body | Answer |
|---|---|---|
| `/v1/auth` | `argon_token` | `session`, `account_id`, `username`, `expires_in` |
| `/v1/collabs/create` | `name` | `collab` |
| `/v1/collabs/list` | | `collabs` |
| `/v1/collabs/lookup` | `id` | `collab` |
| `/v1/collabs/join` | `id` | `collab` |
| `/v1/collabs/leave` | `id` | `ok` |
| `/v1/collabs/messages` | `id`, `after` | `messages` |
| `/v1/collabs/send` | `id`, `text` | `message` |
| `/v1/me/delete` | | `ok` |

Errors come back as `{"error": "..."}` with a fitting HTTP status.

## Tests
```
python3 -m unittest -v test_server
```
The tests use a fake Argon server, so no internet is needed.
