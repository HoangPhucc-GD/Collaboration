"""Tests for collab_server.py. Run:  python3 -m unittest -v test_server

The real Argon server is replaced by a fake one, so no internet is needed.
"""
import json
import os
import tempfile
import threading
import time
import unittest
import urllib.error
import urllib.request
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

import collab_server as cs


def fake_argon(token):
    """'good-<id>' is a valid token of account <id>; 'unreachable' means Argon is down."""
    if token == "unreachable":
        return None
    if token.startswith("good-") and token[5:].isdigit():
        return int(token[5:]), "User%s" % token[5:]
    return False


class ServerTest(unittest.TestCase):
    def setUp(self):
        self.dir = tempfile.TemporaryDirectory()
        self.limits = cs.Limits(send_interval=0.0, requests_per_window=1000, auth_per_window=1000)
        self.app = cs.App(os.path.join(self.dir.name, "t.db"), fake_argon, self.limits)

    def tearDown(self):
        self.dir.cleanup()

    # helpers ---------------------------------------------------------------
    def call(self, path, body=None, session=None, method="POST", raw=None):
        headers = {"Authorization": "Bearer " + session} if session else {}
        data = raw if raw is not None else json.dumps(body or {}).encode()
        return self.app.handle(method, path, headers, data, "1.2.3.4")

    def sign_in(self, account_id):
        status, data = self.call("/v1/auth", {"argon_token": "good-%d" % account_id})
        self.assertEqual(status, 200, data)
        return data["session"]

    def create(self, session, name="My collab"):
        status, data = self.call("/v1/collabs/create", {"name": name}, session)
        self.assertEqual(status, 200, data)
        return data["collab"]

    # status ----------------------------------------------------------------
    def test_status(self):
        status, data = self.call("/v1/status", method="GET", raw=b"")
        self.assertEqual((status, data["ok"]), (200, True))

    def test_only_post_is_allowed_for_actions(self):
        self.assertEqual(self.call("/v1/collabs/list", method="GET", raw=b"")[0], 405)

    def test_unknown_address(self):
        s = self.sign_in(1)
        self.assertEqual(self.call("/v1/nothing", {}, s)[0], 404)

    # sign-in ---------------------------------------------------------------
    def test_sign_in_ok_and_name_comes_from_argon(self):
        status, data = self.call("/v1/auth", {"argon_token": "good-7", "account_id": 999, "username": "Hacker"})
        self.assertEqual(status, 200)
        self.assertEqual((data["account_id"], data["username"]), (7, "User7"))  # what the client says is ignored
        self.assertGreater(len(data["session"]), 30)

    def test_sign_in_wrong_token(self):
        self.assertEqual(self.call("/v1/auth", {"argon_token": "nonsense"})[0], 401)

    def test_account_comes_from_the_token_not_from_the_request(self):
        # a client cannot ask for a session of another account
        session = self.call("/v1/auth", {"argon_token": "good-7", "account_id": 8})[1]["session"]
        self.assertEqual(self.create(session)["host"], "User7")

    def test_sign_in_bad_input(self):
        for body in [{}, {"argon_token": ""}, {"argon_token": 5}, {"argon_token": None},
                     {"argon_token": ["good-1"]}, {"argon_token": "x" * (cs.MAX_TOKEN + 1)}]:
            self.assertEqual(self.call("/v1/auth", body)[0], 400, body)

    def test_long_tokens_are_accepted(self):
        # real Argon tokens are long; anything up to the limit must reach the verifier
        seen = []
        app = cs.App(os.path.join(self.dir.name, "l.db"), lambda t: seen.append(t) or (3, "Long"), cs.Limits())
        token = "x" * cs.MAX_TOKEN
        self.assertEqual(app.handle("POST", "/v1/auth", {}, json.dumps({"argon_token": token}).encode(), "1.1.1.1")[0], 200)
        self.assertEqual(seen, [token])

    def test_sign_in_when_argon_is_down(self):
        self.assertEqual(self.call("/v1/auth", {"argon_token": "unreachable"})[0], 502)

    def test_sign_in_is_rate_limited_per_address(self):
        app = cs.App(os.path.join(self.dir.name, "r.db"), fake_argon, cs.Limits(auth_per_window=3))
        codes = [app.handle("POST", "/v1/auth", {}, json.dumps({"argon_token": "no"}).encode(), "9.9.9.9")[0]
                 for _ in range(5)]
        self.assertEqual(codes, [401, 401, 401, 429, 429])
        other = app.handle("POST", "/v1/auth", {}, json.dumps({"argon_token": "no"}).encode(), "8.8.8.8")[0]
        self.assertEqual(other, 401)  # another address is not blocked

    def test_token_is_not_stored(self):
        self.sign_in(5)
        with open(os.path.join(self.dir.name, "t.db"), "rb") as f:
            self.assertNotIn(b"good-5", f.read())

    def test_session_is_stored_only_as_a_hash(self):
        session = self.sign_in(5)
        with open(os.path.join(self.dir.name, "t.db"), "rb") as f:
            self.assertNotIn(session.encode(), f.read())

    # sessions --------------------------------------------------------------
    def test_requests_need_a_session(self):
        self.assertEqual(self.call("/v1/collabs/list", {})[0], 401)
        self.assertEqual(self.call("/v1/collabs/list", {}, "not-a-real-session")[0], 401)
        status, _ = self.app.handle("POST", "/v1/collabs/list", {"Authorization": "Basic abc"}, b"{}", "1.1.1.1")
        self.assertEqual(status, 401)

    def test_expired_session(self):
        s = self.sign_in(1)
        with self.app._db() as db:
            db.execute("UPDATE sessions SET expires = 1")
        self.assertEqual(self.call("/v1/collabs/list", {}, s)[0], 401)

    def test_requests_are_rate_limited_per_session(self):
        app = cs.App(os.path.join(self.dir.name, "q.db"), fake_argon, cs.Limits(requests_per_window=3))
        s = app.handle("POST", "/v1/auth", {}, json.dumps({"argon_token": "good-1"}).encode(), "1.1.1.1")[1]["session"]
        codes = [app.handle("POST", "/v1/collabs/list", {"Authorization": "Bearer " + s}, b"{}", "1.1.1.1")[0] for _ in range(5)]
        self.assertEqual(codes, [200, 200, 200, 429, 429])

    # request shape ---------------------------------------------------------
    def test_bad_json(self):
        s = self.sign_in(1)
        self.assertEqual(self.call("/v1/collabs/list", session=s, raw=b"{not json")[0], 400)
        self.assertEqual(self.call("/v1/collabs/list", session=s, raw=b"[1,2]")[0], 400)
        self.assertEqual(self.call("/v1/collabs/list", session=s, raw=b"\xff\xfe")[0], 400)

    def test_body_too_large(self):
        s = self.sign_in(1)
        self.assertEqual(self.call("/v1/collabs/create", session=s, raw=b"x" * (cs.MAX_BODY + 1))[0], 413)

    # collabs ---------------------------------------------------------------
    def test_create_and_list(self):
        s = self.sign_in(1)
        collab = self.create(s, "  Cool  level \u00e9\n")
        self.assertRegex(collab["id"], "^[A-HJKMNP-Z2-9]{8}$")
        self.assertEqual(collab["name"], "Cool  level")  # non-ASCII and control characters are removed
        self.assertTrue(collab["is_host"] and collab["is_member"])
        self.assertEqual((collab["members"], collab["host"]), (1, "User1"))
        listed = self.call("/v1/collabs/list", {}, s)[1]["collabs"]
        self.assertEqual([c["id"] for c in listed], [collab["id"]])

    def test_create_needs_a_name(self):
        s = self.sign_in(1)
        for name in ["", "   ", "\u00e9\u00e9", 5, None]:
            self.assertEqual(self.call("/v1/collabs/create", {"name": name}, s)[0], 400, name)

    def test_name_is_shortened(self):
        s = self.sign_in(1)
        self.assertEqual(len(self.create(s, "x" * 100)["name"]), cs.MAX_NAME)

    def test_ids_are_unique(self):
        s = self.sign_in(1)
        ids = {self.create(s, "n%d" % i)["id"] for i in range(15)}
        self.assertEqual(len(ids), 15)

    def test_hosting_limit(self):
        s = self.sign_in(1)
        for i in range(cs.MAX_COLLABS_HOSTED):
            self.create(s, "n%d" % i)
        self.assertEqual(self.call("/v1/collabs/create", {"name": "one more"}, s)[0], 409)

    def test_lookup_by_id_in_any_spelling(self):
        host, guest = self.sign_in(1), self.sign_in(2)
        collab = self.create(host, "Hello")
        typed = collab["id"][:4].lower() + "-" + collab["id"][4:].lower() + " "
        status, data = self.call("/v1/collabs/lookup", {"id": typed}, guest)
        self.assertEqual(status, 200)
        self.assertEqual((data["collab"]["name"], data["collab"]["host"]), ("Hello", "User1"))
        self.assertFalse(data["collab"]["is_member"])

    def test_lookup_errors(self):
        s = self.sign_in(1)
        self.assertEqual(self.call("/v1/collabs/lookup", {"id": "ZZZZZZZZ"}, s)[0], 404)
        for bad in ["", "ABC", "ABCD123I", "ABCD-234O", None, 5, "A" * 50]:
            self.assertEqual(self.call("/v1/collabs/lookup", {"id": bad}, s)[0], 400, bad)

    def test_join_and_member_count(self):
        host, guest = self.sign_in(1), self.sign_in(2)
        cid = self.create(host)["id"]
        status, data = self.call("/v1/collabs/join", {"id": cid}, guest)
        self.assertEqual(status, 200)
        self.assertTrue(data["collab"]["is_member"] and not data["collab"]["is_host"])
        self.assertEqual(data["collab"]["members"], 2)
        # joining twice changes nothing
        self.assertEqual(self.call("/v1/collabs/join", {"id": cid}, guest)[1]["collab"]["members"], 2)
        self.assertEqual(len(self.call("/v1/collabs/list", {}, guest)[1]["collabs"]), 1)

    def test_join_unknown(self):
        self.assertEqual(self.call("/v1/collabs/join", {"id": "ZZZZZZZZ"}, self.sign_in(1))[0], 404)

    def test_collab_can_be_full(self):
        host = self.sign_in(1)
        cid = self.create(host)["id"]
        for account in range(2, cs.MAX_MEMBERS + 1):
            self.assertEqual(self.call("/v1/collabs/join", {"id": cid}, self.sign_in(account))[0], 200)
        self.assertEqual(self.call("/v1/collabs/join", {"id": cid}, self.sign_in(99))[0], 409)

    def test_leave_moves_host_to_the_oldest_member(self):
        host, guest, other = self.sign_in(1), self.sign_in(2), self.sign_in(3)
        cid = self.create(host)["id"]
        with self.app._db() as db:  # make the join order clear
            db.execute("UPDATE members SET joined = 10 WHERE account_id = 1")
        self.call("/v1/collabs/join", {"id": cid}, guest)
        self.call("/v1/collabs/join", {"id": cid}, other)
        with self.app._db() as db:
            db.execute("UPDATE members SET joined = 20 WHERE account_id = 2")
            db.execute("UPDATE members SET joined = 30 WHERE account_id = 3")
        self.assertEqual(self.call("/v1/collabs/leave", {"id": cid}, host)[0], 200)
        collab = self.call("/v1/collabs/lookup", {"id": cid}, guest)[1]["collab"]
        self.assertEqual((collab["host"], collab["members"], collab["is_host"]), ("User2", 2, True))
        self.assertEqual(self.call("/v1/collabs/list", {}, host)[1]["collabs"], [])

    def test_last_member_leaving_removes_the_collab_and_its_chat(self):
        s = self.sign_in(1)
        cid = self.create(s)["id"]
        self.call("/v1/collabs/send", {"id": cid, "text": "hi"}, s)
        self.assertEqual(self.call("/v1/collabs/leave", {"id": cid}, s)[0], 200)
        self.assertEqual(self.call("/v1/collabs/lookup", {"id": cid}, s)[0], 404)
        with self.app._db() as db:
            self.assertEqual(db.execute("SELECT COUNT(*) FROM messages").fetchone()[0], 0)

    def test_leave_needs_membership(self):
        host, stranger = self.sign_in(1), self.sign_in(2)
        cid = self.create(host)["id"]
        self.assertEqual(self.call("/v1/collabs/leave", {"id": cid}, stranger)[0], 403)

    # chat ------------------------------------------------------------------
    def test_non_members_cannot_read_or_write(self):
        host, stranger = self.sign_in(1), self.sign_in(2)
        cid = self.create(host)["id"]
        self.assertEqual(self.call("/v1/collabs/send", {"id": cid, "text": "hi"}, stranger)[0], 403)
        self.assertEqual(self.call("/v1/collabs/messages", {"id": cid}, stranger)[0], 403)

    def test_chat_between_members(self):
        host, guest = self.sign_in(1), self.sign_in(2)
        cid = self.create(host)["id"]
        self.call("/v1/collabs/join", {"id": cid}, guest)
        status, data = self.call("/v1/collabs/send", {"id": cid, "text": " hello! "}, host)
        self.assertEqual(status, 200)
        self.assertEqual((data["message"]["sender"], data["message"]["text"]), ("User1", "hello!"))
        self.call("/v1/collabs/send", {"id": cid, "text": "hi back"}, guest)
        messages = self.call("/v1/collabs/messages", {"id": cid}, host)[1]["messages"]
        self.assertEqual([(m["sender"], m["text"]) for m in messages], [("User1", "hello!"), ("User2", "hi back")])
        # only newer messages after a cursor
        after = self.call("/v1/collabs/messages", {"id": cid, "after": messages[0]["id"]}, host)[1]["messages"]
        self.assertEqual([m["text"] for m in after], ["hi back"])
        self.assertEqual(self.call("/v1/collabs/messages", {"id": cid, "after": messages[1]["id"]}, host)[1]["messages"], [])

    def test_message_text_is_cleaned(self):
        s = self.sign_in(1)
        cid = self.create(s)["id"]
        sent = self.call("/v1/collabs/send", {"id": cid, "text": "caf\u00e9 <b>\tok</b>\n" + "x" * 300}, s)[1]["message"]["text"]
        self.assertTrue(all(32 <= ord(c) < 127 for c in sent))
        self.assertLessEqual(len(sent), cs.MAX_TEXT)
        self.assertTrue(sent.startswith("caf <b>ok</b>"))

    def test_empty_or_wrong_type_messages(self):
        s = self.sign_in(1)
        cid = self.create(s)["id"]
        for text in ["", "   ", "\u00e9", 5, None, ["a"]]:
            self.assertEqual(self.call("/v1/collabs/send", {"id": cid, "text": text}, s)[0], 400, text)

    def test_first_load_returns_the_latest_50(self):
        s = self.sign_in(1)
        cid = self.create(s)["id"]
        for i in range(70):
            self.call("/v1/collabs/send", {"id": cid, "text": "m%d" % i}, s)
        messages = self.call("/v1/collabs/messages", {"id": cid}, s)[1]["messages"]
        self.assertEqual((len(messages), messages[0]["text"], messages[-1]["text"]), (50, "m20", "m69"))

    def test_old_messages_are_dropped(self):
        s = self.sign_in(1)
        cid = self.create(s)["id"]
        old = cs.MAX_MESSAGES_KEPT
        with self.app._db() as db:
            for i in range(old + 10):
                db.execute("INSERT INTO messages(collab_id, account_id, text, created) VALUES(?,?,?,?)", (cid, 1, "m%d" % i, 0))
        self.call("/v1/collabs/send", {"id": cid, "text": "new"}, s)
        with self.app._db() as db:
            self.assertEqual(db.execute("SELECT COUNT(*) FROM messages").fetchone()[0], old)

    def test_messages_bad_cursor(self):
        s = self.sign_in(1)
        cid = self.create(s)["id"]
        for after in [-1, "5", True, 1.5]:
            self.assertEqual(self.call("/v1/collabs/messages", {"id": cid, "after": after}, s)[0], 400, after)

    def test_chat_speed_limit(self):
        app = cs.App(os.path.join(self.dir.name, "c.db"), fake_argon, cs.Limits(send_interval=60.0))
        s = app.handle("POST", "/v1/auth", {}, json.dumps({"argon_token": "good-1"}).encode(), "1.1.1.1")[1]["session"]
        h = {"Authorization": "Bearer " + s}
        cid = app.handle("POST", "/v1/collabs/create", h, b'{"name":"a"}', "1.1.1.1")[1]["collab"]["id"]
        body = json.dumps({"id": cid, "text": "hi"}).encode()
        self.assertEqual(app.handle("POST", "/v1/collabs/send", h, body, "1.1.1.1")[0], 200)
        self.assertEqual(app.handle("POST", "/v1/collabs/send", h, body, "1.1.1.1")[0], 429)

    # privacy ---------------------------------------------------------------
    def test_sql_injection_is_harmless(self):
        s = self.sign_in(1)
        cid = self.create(s, "x'); DROP TABLE collabs;--")["id"]
        self.assertEqual(self.call("/v1/collabs/send", {"id": cid, "text": "'; DELETE FROM messages;--"}, s)[0], 200)
        self.assertEqual(len(self.call("/v1/collabs/list", {}, s)[1]["collabs"]), 1)

    def test_delete_my_data(self):
        host, guest = self.sign_in(1), self.sign_in(2)
        cid = self.create(host)["id"]
        self.call("/v1/collabs/join", {"id": cid}, guest)
        self.call("/v1/collabs/send", {"id": cid, "text": "from host"}, host)
        self.call("/v1/collabs/send", {"id": cid, "text": "from guest"}, guest)
        self.assertEqual(self.call("/v1/me/delete", {}, host)[0], 200)
        # the session is gone and nothing of the host is left
        self.assertEqual(self.call("/v1/collabs/list", {}, host)[0], 401)
        with self.app._db() as db:
            self.assertEqual(db.execute("SELECT COUNT(*) FROM users WHERE account_id = 1").fetchone()[0], 0)
            self.assertEqual(db.execute("SELECT COUNT(*) FROM messages WHERE account_id = 1").fetchone()[0], 0)
            self.assertEqual(db.execute("SELECT COUNT(*) FROM members WHERE account_id = 1").fetchone()[0], 0)
        # the guest keeps the collab, and becomes its host
        collab = self.call("/v1/collabs/lookup", {"id": cid}, guest)[1]["collab"]
        self.assertEqual((collab["host"], collab["is_host"], collab["members"]), ("User2", True, 1))
        # deleting data of the last member removes the whole collab
        self.call("/v1/me/delete", {}, guest)
        with self.app._db() as db:
            self.assertEqual(db.execute("SELECT COUNT(*) FROM collabs").fetchone()[0], 0)
            self.assertEqual(db.execute("SELECT COUNT(*) FROM messages").fetchone()[0], 0)

    # a few tests over real HTTP -----------------------------------------------
    def test_a_silent_connection_is_dropped(self):
        import socket
        handler = cs.make_handler(self.app)
        self.assertEqual(handler.timeout, 15)  # connections that stay silent are closed
        server = cs.make_server(self.app, "127.0.0.1", 0)
        threading.Thread(target=server.serve_forever, daemon=True).start()
        try:
            # a client that connects and sends nothing must not stop the server from answering others
            idle = socket.create_connection(("127.0.0.1", server.server_address[1]), timeout=5)
            with urllib.request.urlopen("http://127.0.0.1:%d/v1/status" % server.server_address[1], timeout=5) as r:
                self.assertEqual(json.loads(r.read())["ok"], True)
            idle.close()
        finally:
            server.shutdown()
            server.server_close()

    def test_over_http(self):
        server = cs.make_server(self.app, "127.0.0.1", 0)
        thread = threading.Thread(target=server.serve_forever, daemon=True)
        thread.start()
        try:
            base = "http://127.0.0.1:%d" % server.server_address[1]

            def post(path, body, session=None, raw=None):
                data = raw if raw is not None else json.dumps(body).encode()
                request = urllib.request.Request(base + path, data=data, method="POST")
                request.add_header("Content-Type", "application/json")
                if session:
                    request.add_header("Authorization", "Bearer " + session)
                try:
                    with urllib.request.urlopen(request, timeout=5) as response:
                        return response.status, json.loads(response.read())
                except urllib.error.HTTPError as error:
                    return error.code, json.loads(error.read())

            with urllib.request.urlopen(base + "/v1/status", timeout=5) as response:
                self.assertEqual(json.loads(response.read())["ok"], True)
            status, auth = post("/v1/auth", {"argon_token": "good-3"})
            self.assertEqual(status, 200)
            status, made = post("/v1/collabs/create", {"name": "Over HTTP"}, auth["session"])
            self.assertEqual((status, made["collab"]["name"]), (200, "Over HTTP"))
            self.assertEqual(post("/v1/collabs/list", {}, "wrong")[0], 401)
            status, error = post("/v1/collabs/create", {}, auth["session"], raw=b"x" * (cs.MAX_BODY + 1))
            self.assertEqual(status, 413)
        finally:
            server.shutdown()
            server.server_close()


class ProxyTest(unittest.TestCase):
    """Sign-ins are limited per address; behind a proxy the address comes from X-Forwarded-For."""

    def run_attempts(self, trust_proxy, forwarded_values):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        app = cs.App(os.path.join(folder.name, "p.db"), fake_argon, cs.Limits(auth_per_window=2), trust_proxy=trust_proxy)
        server = cs.make_server(app, "127.0.0.1", 0)
        threading.Thread(target=server.serve_forever, daemon=True).start()
        self.addCleanup(lambda: (server.shutdown(), server.server_close()))
        codes = []
        for forwarded in forwarded_values:
            request = urllib.request.Request(
                "http://127.0.0.1:%d/v1/auth" % server.server_address[1],
                data=json.dumps({"argon_token": "nonsense"}).encode(), method="POST")
            request.add_header("X-Forwarded-For", forwarded)
            try:
                urllib.request.urlopen(request, timeout=5)
            except urllib.error.HTTPError as error:
                codes.append(error.code)
        return codes

    def test_without_trust_the_header_is_ignored(self):
        # every request comes from 127.0.0.1, whatever the header says
        self.assertEqual(self.run_attempts(False, ["1.1.1.1", "2.2.2.2", "3.3.3.3"]), [401, 401, 429])

    def test_with_trust_each_player_has_their_own_limit(self):
        self.assertEqual(self.run_attempts(True, ["1.1.1.1", "1.1.1.1", "1.1.1.1", "2.2.2.2"]), [401, 401, 429, 401])

    def test_with_trust_only_the_last_entry_counts(self):
        # a player cannot dodge the limit by writing fake addresses in front of the real one
        self.assertEqual(
            self.run_attempts(True, ["a, 9.9.9.9", "b, 9.9.9.9", "c, 9.9.9.9"]), [401, 401, 429])


class FakeArgon:
    """A tiny local stand-in for https://argon.globed.dev, to test the real argon_verify()."""

    def __init__(self):
        self.requests = []
        outer = self

        class Handler(BaseHTTPRequestHandler):
            def do_POST(self):
                size = int(self.headers.get("Content-Length", 0))
                body = self.rfile.read(size)
                outer.requests.append((self.command, self.path, self.headers.get("Content-Type"), body))
                try:
                    token = json.loads(body)["token"]
                except Exception:
                    token = None
                status, reply = 200, None
                if token == "good":
                    reply = {"valid": True, "account_data": {"account_id": 29843187, "user_id": 5, "username": "Real\u00e9Name"}}
                elif token == "nodata":
                    reply = {"valid": True, "account_data": None}
                elif token == "badid":
                    reply = {"valid": True, "account_data": {"account_id": "12", "username": "x"}}
                elif token == "noname":
                    reply = {"valid": True, "account_data": {"account_id": 42}}
                elif token == "overloaded":
                    status, reply = 429, {"error": "slow down"}
                elif token == "garbage":
                    data = b"<html>not json</html>"
                    self.send_response(200); self.send_header("Content-Length", str(len(data))); self.end_headers()
                    self.wfile.write(data)
                    return
                else:
                    reply = {"valid": False, "account_data": None, "discord_user": None}
                data = json.dumps(reply).encode()
                self.send_response(status)
                self.send_header("Content-Type", "application/json")
                self.send_header("Content-Length", str(len(data)))
                self.end_headers()
                self.wfile.write(data)

            def log_message(self, *args):
                pass

        self.server = ThreadingHTTPServer(("127.0.0.1", 0), Handler)
        self.url = "http://127.0.0.1:%d" % self.server.server_address[1]
        threading.Thread(target=self.server.serve_forever, daemon=True).start()

    def close(self):
        self.server.shutdown()
        self.server.server_close()


class ArgonVerifierTest(unittest.TestCase):
    def setUp(self):
        self.argon = FakeArgon()
        self.verify = cs.argon_verify(self.argon.url + "/")  # a trailing slash must not matter

    def tearDown(self):
        self.argon.close()

    def test_valid_token_gives_the_account_from_argon(self):
        self.assertEqual(self.verify("good"), (29843187, "RealName"))  # the non-ASCII letter is cleaned
        # exactly what the Argon v2 documentation asks for: POST /v2/token/validate with {"token": ...}
        method, path, content_type, body = self.argon.requests[0]
        self.assertEqual((method, path, content_type), ("POST", "/v2/token/validate", "application/json"))
        self.assertEqual(json.loads(body), {"token": "good"})

    def test_invalid_token(self):
        self.assertIs(self.verify("whatever"), False)

    def test_valid_but_without_usable_account_data(self):
        for token in ["nodata", "badid"]:
            self.assertIs(self.verify(token), False, token)

    def test_missing_name_gets_a_default(self):
        self.assertEqual(self.verify("noname"), (42, "Player42"))

    def test_argon_not_usable_means_none(self):
        self.assertIsNone(self.verify("overloaded"))   # an error answer from Argon
        self.assertIsNone(self.verify("garbage"))      # an answer that is not JSON
        self.argon.close()
        self.assertIsNone(self.verify("good"))         # nobody is listening any more

    def test_the_whole_sign_in_through_the_real_verifier(self):
        with tempfile.TemporaryDirectory() as folder:
            app = cs.App(os.path.join(folder, "a.db"), self.verify, cs.Limits())
            status, data = app.handle("POST", "/v1/auth", {}, json.dumps({"argon_token": "good"}).encode(), "1.1.1.1")
            self.assertEqual((status, data["account_id"], data["username"]), (200, 29843187, "RealName"))
            status, _ = app.handle("POST", "/v1/auth", {}, json.dumps({"argon_token": "no"}).encode(), "1.1.1.1")
            self.assertEqual(status, 401)


class HelperTest(unittest.TestCase):
    def test_clean_text(self):
        self.assertEqual(cs.clean_text("  hi  ", 10), "hi")
        self.assertEqual(cs.clean_text("a\u00e9b", 10), "ab")
        self.assertEqual(cs.clean_text("abcdef", 3), "abc")
        self.assertEqual(cs.clean_text(None, 3), "")
        self.assertEqual(cs.clean_text(12, 3), "")

    def test_normalize_id(self):
        self.assertEqual(cs.normalize_id(" abcd-2345 "), "ABCD2345")
        self.assertEqual(cs.normalize_id(None), "")

    def test_generated_ids_are_valid(self):
        for _ in range(500):
            self.assertTrue(cs.ID_PATTERN.match(cs.new_collab_id()))


if __name__ == "__main__":
    unittest.main()
