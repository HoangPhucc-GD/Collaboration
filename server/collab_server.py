#!/usr/bin/env python3
"""Collaboration server (Stage 2): rooms, chat and sign-in with Argon.

Only the Python standard library is needed.

    python3 collab_server.py

Settings (environment variables):
    HOST        address to listen on          (default 127.0.0.1)
    PORT        port                          (default 8787)
    COLLAB_DB   path of the SQLite database   (default collab.db)
    ARGON_URL   Argon server to ask           (default https://argon.globed.dev)
    TRUST_PROXY set to 1 when the server runs behind ONE reverse proxy that adds the
                X-Forwarded-For header (most hosting platforms do); see README

Safety rules this server follows:
  * it never sees a Geometry Dash password; it only checks an Argon token
  * who the player is comes from Argon's answer, never from what the client says
  * the Argon token is used once and then thrown away (never stored, never logged)
  * after that the player gets a random session token; only its hash is stored
  * every text from a player is cleaned before it is stored
  * every action checks that the player is allowed to do it
"""
import hashlib
import json
import os
import re
import secrets
import sqlite3
import threading
import time
import urllib.error
import urllib.parse
import urllib.request
from dataclasses import dataclass
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

VERSION = "0.2.2"
ALPHABET = "ABCDEFGHJKMNPQRSTUVWXYZ23456789"  # no I, L, O, 0, 1
ID_LENGTH = 8
ID_PATTERN = re.compile("^[" + ALPHABET + "]{%d}$" % ID_LENGTH)

MAX_BODY = 8 * 1024
MAX_TOKEN = 4096
MAX_NAME = 20
MAX_TEXT = 100
MAX_COLLABS_HOSTED = 20
MAX_MEMBERS = 10
MAX_MESSAGES_KEPT = 500
SESSION_SECONDS = 7 * 24 * 3600


@dataclass
class Limits:
    requests_per_window: int = 60     # per session
    window_seconds: float = 10.0
    send_interval: float = 1.0        # minimum seconds between two chat messages
    auth_per_window: int = 10         # per IP address


class ApiError(Exception):
    def __init__(self, status, message):
        super().__init__(message)
        self.status = status
        self.message = message


def clean_text(value, max_len):
    """Printable ASCII only, trimmed, shortened. Returns '' for anything else."""
    if not isinstance(value, str):
        return ""
    text = "".join(c for c in value if 32 <= ord(c) < 127).strip()
    return text[:max_len].strip()


def new_collab_id():
    return "".join(secrets.choice(ALPHABET) for _ in range(ID_LENGTH))


def normalize_id(value):
    if not isinstance(value, str):
        return ""
    return "".join(c for c in value if c not in "- \t").upper()


def hash_token(token):
    return hashlib.sha256(token.encode("utf-8")).hexdigest()


def argon_verify(argon_url):
    """Builds the real verifier: asks the Argon server (v2) who a token belongs to.

    The verifier takes a token and returns
      None                      Argon could not be reached or gave an unusable answer
      False                     the token is not valid
      (account_id, username)    the token is valid; these come from Argon, not from the player
    """

    def verify(token):
        url = "%s/v2/token/validate" % argon_url.rstrip("/")
        request = urllib.request.Request(
            url,
            data=json.dumps({"token": token}).encode("utf-8"),
            method="POST",
            headers={"Content-Type": "application/json", "User-Agent": "collab-server/" + VERSION},
        )
        try:
            with urllib.request.urlopen(request, timeout=10) as response:
                data = json.loads(response.read(65536))
        except (urllib.error.URLError, ValueError, OSError):
            return None
        if not isinstance(data, dict) or data.get("valid") is not True:
            return False  # Argon answers 200 with "valid": false for a bad token
        account = data.get("account_data")
        if not isinstance(account, dict):
            return False
        account_id = account.get("account_id")
        if not isinstance(account_id, int) or isinstance(account_id, bool) or account_id <= 0:
            return False
        return account_id, clean_text(account.get("username"), 32) or "Player%d" % account_id

    return verify


class RateLimiter:
    def __init__(self):
        self._lock = threading.Lock()
        self._hits = {}

    def allow(self, key, limit, window):
        now = time.monotonic()
        with self._lock:
            recent = [t for t in self._hits.get(key, []) if now - t < window]
            if len(recent) >= limit:
                self._hits[key] = recent
                return False
            recent.append(now)
            self._hits[key] = recent
            if len(self._hits) > 5000:  # forget old keys so memory can't grow forever
                for k in [k for k, v in self._hits.items() if not v or now - v[-1] > window]:
                    del self._hits[k]
            return True


class App:
    def __init__(self, db_path, verifier, limits=None, trust_proxy=False):
        self.db_path = db_path
        self.verifier = verifier
        self.limits = limits or Limits()
        self.trust_proxy = trust_proxy
        self.rate = RateLimiter()
        self._last_send = {}
        self._send_lock = threading.Lock()
        with self._db() as db:
            db.executescript(
                """
                CREATE TABLE IF NOT EXISTS users(
                    account_id INTEGER PRIMARY KEY, username TEXT NOT NULL, created INTEGER NOT NULL);
                CREATE TABLE IF NOT EXISTS sessions(
                    hash TEXT PRIMARY KEY, account_id INTEGER NOT NULL, expires INTEGER NOT NULL);
                CREATE TABLE IF NOT EXISTS collabs(
                    id TEXT PRIMARY KEY, name TEXT NOT NULL, host INTEGER NOT NULL, created INTEGER NOT NULL);
                CREATE TABLE IF NOT EXISTS members(
                    collab_id TEXT NOT NULL, account_id INTEGER NOT NULL, joined INTEGER NOT NULL,
                    PRIMARY KEY(collab_id, account_id));
                CREATE TABLE IF NOT EXISTS messages(
                    id INTEGER PRIMARY KEY AUTOINCREMENT, collab_id TEXT NOT NULL,
                    account_id INTEGER NOT NULL, text TEXT NOT NULL, created INTEGER NOT NULL);
                CREATE INDEX IF NOT EXISTS messages_by_collab ON messages(collab_id, id);
                """
            )

    # ------------------------------------------------------------ database
    def _db(self):
        db = sqlite3.connect(self.db_path, timeout=10)
        db.row_factory = sqlite3.Row
        db.execute("PRAGMA foreign_keys = ON")
        return _Connection(db)

    # ------------------------------------------------------------- routing
    def handle(self, method, path, headers, raw_body, client_ip):
        """Returns (http_status, dict). Never raises."""
        try:
            route = path.split("?", 1)[0]
            if route == "/v1/status" and method == "GET":
                return 200, {"ok": True, "version": VERSION}
            if method != "POST":
                raise ApiError(405, "Use POST.")
            if len(raw_body) > MAX_BODY:
                raise ApiError(413, "Request too large.")
            body = self._parse_body(raw_body)

            if route == "/v1/auth":
                return 200, self._auth(body, client_ip)

            handler = {
                "/v1/collabs/create": self._create,
                "/v1/collabs/list": self._list,
                "/v1/collabs/lookup": self._lookup,
                "/v1/collabs/join": self._join,
                "/v1/collabs/leave": self._leave,
                "/v1/collabs/messages": self._messages,
                "/v1/collabs/send": self._send,
                "/v1/me/delete": self._delete_me,
            }.get(route)
            if handler is None:
                raise ApiError(404, "Unknown address.")

            account_id, token_hash = self._session(headers)
            if not self.rate.allow(
                "s:" + token_hash, self.limits.requests_per_window, self.limits.window_seconds
            ):
                raise ApiError(429, "Too many requests. Please slow down.")
            return 200, handler(account_id, body)
        except ApiError as error:
            return error.status, {"error": error.message}
        except Exception:  # a bug must never leak details to the player
            return 500, {"error": "Server error."}

    @staticmethod
    def _parse_body(raw):
        if not raw:
            return {}
        try:
            body = json.loads(raw.decode("utf-8"))
        except (ValueError, UnicodeDecodeError):
            raise ApiError(400, "Body is not valid JSON.")
        if not isinstance(body, dict):
            raise ApiError(400, "Body must be a JSON object.")
        return body

    # ---------------------------------------------------------------- auth
    def _auth(self, body, client_ip):
        if not self.rate.allow("a:" + client_ip, self.limits.auth_per_window, 60):
            raise ApiError(429, "Too many sign-in attempts. Wait a minute.")
        token = body.get("argon_token")
        if not isinstance(token, str) or not 1 <= len(token) <= MAX_TOKEN:
            raise ApiError(400, "argon_token is required.")

        result = self.verifier(token)
        del token  # the Argon token is never stored or logged
        if result is None:
            raise ApiError(502, "Could not reach the Argon server. Try again later.")
        if result is False:
            raise ApiError(401, "Sign-in was not accepted. Try again.")

        # who the player is comes from Argon. Any account_id or username in the
        # request is ignored, so nobody can sign in as somebody else.
        account_id, username = result
        session = secrets.token_urlsafe(32)
        now = int(time.time())
        with self._db() as db:
            db.execute(
                "INSERT INTO users(account_id, username, created) VALUES(?,?,?) "
                "ON CONFLICT(account_id) DO UPDATE SET username = excluded.username",
                (account_id, username, now),
            )
            db.execute("DELETE FROM sessions WHERE expires < ?", (now,))
            db.execute(
                "INSERT INTO sessions(hash, account_id, expires) VALUES(?,?,?)",
                (hash_token(session), account_id, now + SESSION_SECONDS),
            )
        return {
            "session": session,
            "account_id": account_id,
            "username": username,
            "expires_in": SESSION_SECONDS,
        }

    def _session(self, headers):
        auth = headers.get("Authorization", "")
        if not auth.startswith("Bearer ") or len(auth) > 200:
            raise ApiError(401, "Sign in first.")
        token_hash = hash_token(auth[7:].strip())
        with self._db() as db:
            row = db.execute(
                "SELECT account_id, expires FROM sessions WHERE hash = ?", (token_hash,)
            ).fetchone()
        if row is None or row["expires"] < int(time.time()):
            raise ApiError(401, "Your session ended. Sign in again.")
        return row["account_id"], token_hash

    # ------------------------------------------------------------- helpers
    @staticmethod
    def _collab_id(body):
        collab_id = normalize_id(body.get("id"))
        if not ID_PATTERN.match(collab_id):
            raise ApiError(400, "That is not a valid collab ID.")
        return collab_id

    @staticmethod
    def _describe(db, collab_id, account_id):
        row = db.execute(
            "SELECT c.id, c.name, c.host, u.username AS host_name FROM collabs c "
            "LEFT JOIN users u ON u.account_id = c.host WHERE c.id = ?",
            (collab_id,),
        ).fetchone()
        if row is None:
            return None
        members = db.execute(
            "SELECT COUNT(*) AS n FROM members WHERE collab_id = ?", (collab_id,)
        ).fetchone()["n"]
        is_member = db.execute(
            "SELECT 1 FROM members WHERE collab_id = ? AND account_id = ?", (collab_id, account_id)
        ).fetchone() is not None
        return {
            "id": row["id"],
            "name": row["name"],
            "host": row["host_name"] or "Unknown",
            "is_host": row["host"] == account_id,
            "is_member": is_member,
            "members": members,
        }

    @staticmethod
    def _require_member(db, collab_id, account_id):
        if db.execute(
            "SELECT 1 FROM members WHERE collab_id = ? AND account_id = ?", (collab_id, account_id)
        ).fetchone() is None:
            raise ApiError(403, "You are not a member of this collab.")

    # ----------------------------------------------------------- endpoints
    def _create(self, account_id, body):
        name = clean_text(body.get("name"), MAX_NAME)
        if not name:
            raise ApiError(400, "Give the collab a name.")
        now = int(time.time())
        with self._db() as db:
            hosted = db.execute(
                "SELECT COUNT(*) AS n FROM collabs WHERE host = ?", (account_id,)
            ).fetchone()["n"]
            if hosted >= MAX_COLLABS_HOSTED:
                raise ApiError(409, "You host too many collabs. Remove one first.")
            for _ in range(20):  # a random ID can collide, so try again
                collab_id = new_collab_id()
                try:
                    db.execute(
                        "INSERT INTO collabs(id, name, host, created) VALUES(?,?,?,?)",
                        (collab_id, name, account_id, now),
                    )
                    break
                except sqlite3.IntegrityError:
                    continue
            else:
                raise ApiError(500, "Could not make an ID.")
            db.execute(
                "INSERT INTO members(collab_id, account_id, joined) VALUES(?,?,?)",
                (collab_id, account_id, now),
            )
            return {"collab": self._describe(db, collab_id, account_id)}

    def _list(self, account_id, body):
        with self._db() as db:
            ids = [
                r["collab_id"]
                for r in db.execute(
                    "SELECT collab_id FROM members WHERE account_id = ? ORDER BY joined, collab_id",
                    (account_id,),
                )
            ]
            return {"collabs": [self._describe(db, i, account_id) for i in ids]}

    def _lookup(self, account_id, body):
        collab_id = self._collab_id(body)
        with self._db() as db:
            collab = self._describe(db, collab_id, account_id)
        if collab is None:
            raise ApiError(404, "No collab has this ID.")
        return {"collab": collab}

    def _join(self, account_id, body):
        collab_id = self._collab_id(body)
        with self._db() as db:
            if self._describe(db, collab_id, account_id) is None:
                raise ApiError(404, "No collab has this ID.")
            count = db.execute(
                "SELECT COUNT(*) AS n FROM members WHERE collab_id = ?", (collab_id,)
            ).fetchone()["n"]
            already = db.execute(
                "SELECT 1 FROM members WHERE collab_id = ? AND account_id = ?", (collab_id, account_id)
            ).fetchone()
            if not already:
                if count >= MAX_MEMBERS:
                    raise ApiError(409, "This collab is full.")
                db.execute(
                    "INSERT INTO members(collab_id, account_id, joined) VALUES(?,?,?)",
                    (collab_id, account_id, int(time.time())),
                )
            return {"collab": self._describe(db, collab_id, account_id)}

    def _leave(self, account_id, body):
        collab_id = self._collab_id(body)
        with self._db() as db:
            self._require_member(db, collab_id, account_id)
            self._remove_member(db, collab_id, account_id)
        return {"ok": True}

    @staticmethod
    def _remove_member(db, collab_id, account_id):
        db.execute(
            "DELETE FROM members WHERE collab_id = ? AND account_id = ?", (collab_id, account_id)
        )
        rest = db.execute(
            "SELECT account_id FROM members WHERE collab_id = ? ORDER BY joined, account_id LIMIT 1",
            (collab_id,),
        ).fetchone()
        if rest is None:  # last person left: nothing to keep
            db.execute("DELETE FROM messages WHERE collab_id = ?", (collab_id,))
            db.execute("DELETE FROM collabs WHERE id = ?", (collab_id,))
        else:
            db.execute(
                "UPDATE collabs SET host = ? WHERE id = ? AND host = ?",
                (rest["account_id"], collab_id, account_id),
            )

    def _messages(self, account_id, body):
        collab_id = self._collab_id(body)
        after = body.get("after", 0)
        if not isinstance(after, int) or isinstance(after, bool) or after < 0:
            raise ApiError(400, "after must be a number.")
        with self._db() as db:
            self._require_member(db, collab_id, account_id)
            if after == 0:  # first load: the latest 50
                rows = db.execute(
                    "SELECT * FROM (SELECT m.id, m.text, m.created, u.username FROM messages m "
                    "LEFT JOIN users u ON u.account_id = m.account_id "
                    "WHERE m.collab_id = ? ORDER BY m.id DESC LIMIT 50) ORDER BY id",
                    (collab_id,),
                ).fetchall()
            else:
                rows = db.execute(
                    "SELECT m.id, m.text, m.created, u.username FROM messages m "
                    "LEFT JOIN users u ON u.account_id = m.account_id "
                    "WHERE m.collab_id = ? AND m.id > ? ORDER BY m.id LIMIT 100",
                    (collab_id, after),
                ).fetchall()
        messages = [
            {"id": r["id"], "sender": r["username"] or "Unknown", "text": r["text"], "time": r["created"]}
            for r in rows
        ]
        return {"messages": messages}

    def _send(self, account_id, body):
        collab_id = self._collab_id(body)
        text = clean_text(body.get("text"), MAX_TEXT)
        if not text:
            raise ApiError(400, "The message is empty.")
        now = time.monotonic()
        with self._send_lock:
            last = self._last_send.get(account_id, -1e9)
            if now - last < self.limits.send_interval:
                raise ApiError(429, "You are sending messages too fast.")
            self._last_send[account_id] = now
        with self._db() as db:
            self._require_member(db, collab_id, account_id)
            cursor = db.execute(
                "INSERT INTO messages(collab_id, account_id, text, created) VALUES(?,?,?,?)",
                (collab_id, account_id, text, int(time.time())),
            )
            message_id = cursor.lastrowid
            # keep the table small: drop the oldest messages of this collab
            db.execute(
                "DELETE FROM messages WHERE collab_id = ? AND id NOT IN "
                "(SELECT id FROM messages WHERE collab_id = ? ORDER BY id DESC LIMIT ?)",
                (collab_id, collab_id, MAX_MESSAGES_KEPT),
            )
            name = db.execute(
                "SELECT username FROM users WHERE account_id = ?", (account_id,)
            ).fetchone()["username"]
        return {"message": {"id": message_id, "sender": name, "text": text, "time": int(time.time())}}

    def _delete_me(self, account_id, body):
        """Removes everything this player has stored here."""
        with self._db() as db:
            ids = [
                r["collab_id"]
                for r in db.execute("SELECT collab_id FROM members WHERE account_id = ?", (account_id,))
            ]
            for collab_id in ids:
                self._remove_member(db, collab_id, account_id)
            db.execute("DELETE FROM messages WHERE account_id = ?", (account_id,))
            db.execute("DELETE FROM sessions WHERE account_id = ?", (account_id,))
            db.execute("DELETE FROM users WHERE account_id = ?", (account_id,))
        return {"ok": True}


class _Connection:
    """Commits on success, rolls back on error, always closes."""

    def __init__(self, db):
        self.db = db

    def __enter__(self):
        return self.db

    def __exit__(self, kind, value, trace):
        if kind is None:
            self.db.commit()
        else:
            self.db.rollback()
        self.db.close()
        return False


def make_handler(app):
    class Handler(BaseHTTPRequestHandler):
        server_version = "CollabServer/" + VERSION
        protocol_version = "HTTP/1.1"
        timeout = 15  # seconds: a connection that stays silent is closed, so it can't hold a thread forever

        def _client_ip(self):
            ip = self.client_address[0]
            if app.trust_proxy:
                # the proxy appends the address it saw as the LAST entry; earlier ones can be faked
                parts = [p.strip() for p in self.headers.get("X-Forwarded-For", "").split(",") if p.strip()]
                if parts:
                    ip = parts[-1][:64]
            return ip

        def _respond(self, status, payload):
            data = json.dumps(payload).encode("utf-8")
            self.send_response(status)
            self.send_header("Content-Type", "application/json")
            self.send_header("Content-Length", str(len(data)))
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            self.wfile.write(data)

        def _run(self, method):
            length = self.headers.get("Content-Length")
            try:
                size = int(length) if length else 0
            except ValueError:
                size = -1
            if size < 0 or size > MAX_BODY:
                self.close_connection = True  # the body is not read, so don't reuse the connection
                return self._respond(413, {"error": "Request too large."})
            raw = self.rfile.read(size) if size else b""
            status, payload = app.handle(method, self.path, self.headers, raw, self._client_ip())
            self._respond(status, payload)

        def do_GET(self):
            self._run("GET")

        def do_POST(self):
            self._run("POST")

        def log_message(self, format, *args):
            # method, path and status only: never headers or bodies (they hold tokens)
            print("%s %s" % (self.address_string(), format % args), flush=True)

    return Handler


def make_server(app, host, port):
    return ThreadingHTTPServer((host, port), make_handler(app))


def main():
    host = os.environ.get("HOST", "127.0.0.1")
    port = int(os.environ.get("PORT", "8787"))
    argon_url = os.environ.get("ARGON_URL", "https://argon.globed.dev")
    trust_proxy = os.environ.get("TRUST_PROXY") == "1"
    app = App(os.environ.get("COLLAB_DB", "collab.db"), argon_verify(argon_url), trust_proxy=trust_proxy)
    server = make_server(app, host, port)
    print("Collaboration server %s on http://%s:%d (Argon: %s)" % (VERSION, host, port, argon_url), flush=True)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        server.server_close()


if __name__ == "__main__":
    main()
