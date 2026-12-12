# v0.2.6
- New **TEST SERVER** button in the blue **i** window: checks the server address at once, without signing in, and shows the address it tried.
- One-line way to start the server in Termux (`server/termux-start.sh`), which also keeps the phone awake.
- The mod page and the server guide now explain what "Could not connect" means and how to fix it.

# v0.2.5
- New setting **Online features**: a switch that turns all connecting on or off without erasing your server address.
- The Server address setting now explains how to make a server, turn it on and turn it off (tap the **i** next to it in the mod settings).
- New blue **i** button in the Collab window: shows what is set right now and how to turn the server address on and off.
- The mod page text has a full guide to the server address.
- Nothing is sent while Online features is OFF, even if a window forgets to check.

# v0.2.4
- Connection problems are now explained in words ("Could not connect. Is the server running?") instead of "error -7".
- New RETRY button in the collab list. NEW COLLAB and FIND ID: the CREATE and SEARCH buttons are grey until the connection is ready, and pressing them early tries to connect again.
- A problem while a list is shown now appears on the top line, so it never covers the rows.
- The main buttons of the list are centered; the page arrows moved to the sides.
- Buttons have a dark outline and a light shine, closer to the game's own buttons.

# v0.2.3
- Fix: the build could not find the Argon mod. Only Argon 2.0.0-beta.1 is published so far, and the mod asked for 2.0.0 or newer. It now asks for 2.0.0-beta.1 or newer, like Globed does.
- Uploading a .zip to GitHub no longer starts a build by itself.

# v0.2.2
- Full review of the whole mod and server against the current documentation.
- Fix: the collab list was never freed after closing it (its buttons kept it alive).
- Fix: leaving a collab and reloading the list no longer share one network task.
- If you answer "NO THANKS" on the consent screen, the window now says that nothing was sent.
- When sign-in is refused, Argon's token is cleared so the next try starts fresh.
- The server closes silent connections after 15 seconds.
- The server can run behind a hosting proxy (`TRUST_PROXY=1`), where sign-in limits are counted per player instead of for everybody together.

# v0.2.1
- Fix: the mod did not build with the newest Geode. Argon is now used as its own mod (Argon 2) instead of being built into this one.
- Sign-in now sends only the Argon token. The server finds out who you are from Argon itself.
- The server uses the Argon v2 check.

# v0.2.0
- Stage 2: rooms, invite IDs and chat now run through a server. Sign-in uses Argon, so no password is asked for.
- NEW COLLAB in the collab list (the editor button is removed).
- FIND ID can now find and JOIN a friend's collab.
- A consent screen shows what is sent before the first connection.
- PRIVACY: sign out, forget the agreement, or delete your data from the server.
- New setting: Server address.
- Includes the server (`server/`) with tests.

# v0.1.0
- First prototype (Stage 1): interface only, nothing was sent online.
