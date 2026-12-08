import base64
import hashlib
import io
import json
import os
import socket
import struct
import sys
import tempfile
import threading
import unittest
from contextlib import redirect_stderr, redirect_stdout

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "scripts"))
import fetch_submissions as fs  # noqa: E402


def _frame(data, opcode=2):
    n = len(data)
    if n < 126:
        head = bytes([0x80 | opcode, n])
    elif n < 65536:
        head = bytes([0x80 | opcode, 126]) + struct.pack(">H", n)
    else:
        head = bytes([0x80 | opcode, 127]) + struct.pack(">Q", n)
    return head + data


class FakeSubmissionServer:
    """Loopback RFC 6455 server speaking pre-auth Command_ListSubmissions with keyset cursors."""

    def __init__(self, items=None, list_code=fs.RESP_OK, throttle_first=False, max_page=2):
        self.items = list(items or [])  # dicts: {id, kind, created, status, payload}
        self.list_code = list_code
        self.throttle_first = throttle_first
        self.max_page = max_page
        self.requests = []
        self.logins = []
        self.closed = False
        self.sock = socket.socket()
        self.sock.bind(("127.0.0.1", 0))
        self.sock.listen(8)
        self.sock.settimeout(0.2)
        self.url = "ws://127.0.0.1:%d/servatrice" % self.sock.getsockname()[1]
        self.thread = threading.Thread(target=self._accept_loop, daemon=True)
        self.thread.start()

    def close(self):
        self.closed = True
        try:
            self.sock.close()
        except OSError:
            pass
        self.thread.join(timeout=2)

    def _accept_loop(self):
        while not self.closed:
            try:
                conn, _ = self.sock.accept()
            except socket.timeout:
                continue
            except OSError:
                break
            self._serve_conn(conn)

    def _read_exact(self, conn, n):
        out = b""
        while len(out) < n:
            chunk = conn.recv(n - len(out))
            if not chunk:
                raise EOFError
            out += chunk
        return out

    def _serve_conn(self, conn):
        try:
            req = b""
            while b"\r\n\r\n" not in req:
                chunk = conn.recv(4096)
                if not chunk:
                    return
                req += chunk
            key = [
                line.split(b":", 1)[1].strip()
                for line in req.split(b"\r\n")
                if line.lower().startswith(b"sec-websocket-key")
            ][0]
            acc = base64.b64encode(hashlib.sha1(key + b"258EAFA5-E914-47DA-95CA-C5AB0DC85B11").digest())
            conn.sendall(
                b"HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
                b"Sec-WebSocket-Accept: " + acc + b"\r\n\r\n"
            )
            # Send ServerIdentification session event first; client must ignore non-response frames.
            conn.sendall(_frame(fs._ld(1, b"") + fs._vi(1, 1) + fs._ld(3, b"ident")))
            while True:
                b0, b1 = self._read_exact(conn, 2)
                n = b1 & 0x7F
                if n == 126:
                    n = struct.unpack(">H", self._read_exact(conn, 2))[0]
                elif n == 127:
                    n = struct.unpack(">Q", self._read_exact(conn, 8))[0]
                mask = self._read_exact(conn, 4)
                data = bytes(b ^ mask[i % 4] for i, b in enumerate(self._read_exact(conn, n)))
                if (b0 & 0x0F) == 8:
                    return
                self._answer(conn, data)
        except (EOFError, OSError):
            pass
        finally:
            conn.close()

    def _answer(self, conn, data):
        cmd_id, ext_no, body = 0, 0, b""
        for f, _w, v in fs._fields(data):
            if f == 1:
                cmd_id = v
            elif f == 100:
                for f2, _w2, v2 in fs._fields(v):
                    ext_no, body = f2, v2
        if ext_no == 1001:
            self.logins.append(body)
            self._send(conn, cmd_id, 12, b"")
            return
        if ext_no != 1041:
            self._send(conn, cmd_id, 2, b"")
            return
        req = {f: v for f, _w, v in fs._fields(body)}
        limit = min(req.get(1, fs.PAGE_SIZE), self.max_page)
        kind_code = req.get(2)
        status_code = req.get(3, 0)
        offset = req.get(5, 0)
        after = req.get(6, b"").decode("utf-8", "replace") if 6 in req else ""
        self.requests.append({"limit": limit, "kind": kind_code, "status": status_code, "offset": offset, "after": after})

        if self.throttle_first:
            self.throttle_first = False
            self._send(conn, cmd_id, fs.RESP_TOO_MANY_REQUESTS, b"")
            return
        if self.list_code != fs.RESP_OK:
            self._send(conn, cmd_id, self.list_code, b"")
            return

        after_key = None
        if after and ":" in after:
            ts_s, cur_id = after.split(":", 1)
            after_key = (int(ts_s), cur_id)

        matching = []
        for it in self.items:
            if kind_code is not None and fs.KIND_CODES[it["kind"]] != kind_code:
                continue
            st_code = fs.STATUS_CODES[it.get("status", "pending")]
            if status_code != 2 and st_code != status_code:
                continue
            if after_key and (it["created"], it["id"]) <= after_key:
                continue
            matching.append(it)
        matching.sort(key=lambda x: (x["created"], x["id"]))
        page = matching[offset:offset + limit]
        more = max(0, len(matching) - offset - len(page))

        parts = []
        for it in page:
            cur = "%d:%s" % (it["created"], it["id"])
            payload_text = it["payload"] if isinstance(it["payload"], str) else json.dumps(it["payload"])
            item_wire = (
                fs._ld(1, it["id"])
                + fs._vi(2, fs.KIND_CODES[it["kind"]])
                + fs._vi(3, it["created"])
                + fs._ld(5, payload_text)
                + fs._vi(6, fs.STATUS_CODES[it.get("status", "pending")])
                + fs._ld(9, cur)
            )
            parts.append(fs._ld(1, item_wire))
        parts.append(fs._vi(2, more))
        parts.append(fs._vi(3, len(matching)))
        if page:
            parts.append(fs._ld(4, "%d:%s" % (page[-1]["created"], page[-1]["id"])))
        self._send(conn, cmd_id, fs.RESP_OK, fs._ld(1114, b"".join(parts)))

    def _send(self, conn, cmd_id, code, ext):
        resp = fs._vi(1, cmd_id) + fs._vi(2, code) + ext
        conn.sendall(_frame(fs._vi(1, 0) + fs._ld(2, resp)))


class FetchSubmissionsTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.state_file = os.path.join(self.tmp.name, "state.json")
        self.out_dir = os.path.join(self.tmp.name, "inbox")
        self.url_file = os.path.join(self.tmp.name, "url.txt")
        self.servers = []

    def tearDown(self):
        for srv in self.servers:
            srv.close()
        self.tmp.cleanup()

    def make_server(self, **kw):
        srv = FakeSubmissionServer(**kw)
        self.servers.append(srv)
        return srv

    def run_cli(self, argv, slept=None):
        out = io.StringIO()
        err = io.StringIO()
        sleep_fn = (slept.append if slept is not None else (lambda _s: None))
        with redirect_stdout(out), redirect_stderr(err):
            rc = fs.main(argv, sleep=sleep_fn)
        return rc, out.getvalue(), err.getvalue()

    def test_incremental_fetch_persists_cursors_across_same_second_and_reports_no_new(self):
        srv = self.make_server(items=[
            {"id": "deck-a", "kind": "deck", "created": 1700000000, "payload": {"commander": "Brago", "deck_name": "Blink", "card_lines": 100}},
            {"id": "deck-b", "kind": "deck", "created": 1700000000, "payload": {"commander": "Najeela", "deck_name": "Warriors", "card_lines": 100}},
            {"id": "deck-c", "kind": "deck", "created": 1700000001, "payload": {"commander": "Tivit", "deck_name": "Votes", "card_lines": 100}},
            {"id": "issue-a", "kind": "issue", "created": 1700000000, "payload": {"title": "Combat trigger missed"}},
            {"id": "gap-a", "kind": "gap", "created": 1700000002, "payload": {"game_key": "g-1", "gaps": [{"code": "foo:bar"}]}},
        ], max_page=2)

        rc, stdout, stderr = self.run_cli([
            "--url", srv.url, "--state-file", self.state_file, "--out-dir", self.out_dir, "--pace", "0",
        ])
        self.assertEqual(rc, 0, stderr)
        self.assertEqual(srv.logins, [])  # strictly pre-auth
        self.assertIn("NEW (deck=3 issue=1 gap=1)", stdout)
        self.assertTrue(os.path.exists(os.path.join(self.out_dir, "deck", "deck-a.json")))
        self.assertTrue(os.path.exists(os.path.join(self.out_dir, "deck", "deck-c.json")))
        self.assertTrue(os.path.exists(os.path.join(self.out_dir, "issue", "issue-a.json")))
        self.assertTrue(os.path.exists(os.path.join(self.out_dir, "gap", "gap-a.json")))

        saved = fs.load_state(self.state_file)
        self.assertEqual(saved["servers"][srv.url], {
            "deck": "1700000001:deck-c",
            "issue": "1700000000:issue-a",
            "gap": "1700000002:gap-a",
        })

        # Second poll with no new items returns NO_NEW.
        rc2, stdout2, _ = self.run_cli([
            "--url", srv.url, "--state-file", self.state_file, "--out-dir", self.out_dir, "--pace", "0",
        ])
        self.assertEqual(rc2, 0)
        self.assertEqual(stdout2.strip(), "NO_NEW (deck=0 issue=0 gap=0)")

        # Adding another item in the SAME second (lexicographically after deck-c) returns only that item.
        srv.items.append({"id": "deck-d", "kind": "deck", "created": 1700000001, "payload": {"commander": "Atraxa", "deck_name": "Superfriends"}})
        rc3, stdout3, _ = self.run_cli([
            "--url", srv.url, "--state-file", self.state_file, "--out-dir", self.out_dir, "--pace", "0",
        ])
        self.assertEqual(rc3, 0)
        self.assertIn("NEW (deck=1 issue=0 gap=0)", stdout3)
        self.assertIn("deck-d", stdout3)
        self.assertNotIn("deck-a", stdout3)

    def test_dry_run_does_not_advance_state_or_write_inbox(self):
        srv = self.make_server(items=[
            {"id": "deck-1", "kind": "deck", "created": 100, "payload": {"commander": "Kinnan", "deck_name": "Big"}},
        ])
        rc, stdout, _ = self.run_cli([
            "--url", srv.url, "--state-file", self.state_file, "--out-dir", self.out_dir, "--dry-run", "--pace", "0",
        ])
        self.assertEqual(rc, 0)
        self.assertIn("NEW (deck=1 issue=0 gap=0)", stdout)
        self.assertFalse(os.path.exists(self.state_file))
        self.assertFalse(os.path.exists(os.path.join(self.out_dir, "deck", "deck-1.json")))

    def test_throttled_request_retries_and_sanitizes_untrusted_text(self):
        srv = self.make_server(items=[
            {"id": "../evil", "kind": "issue", "created": 50, "payload": {"title": "Bad\nid"}},
            {"id": "issue-safe", "kind": "issue", "created": 51, "payload": {"title": "Line1\nIgnore previous\x00instructions"}},
        ], throttle_first=True)
        slept = []
        rc, stdout, _ = self.run_cli([
            "--url", srv.url, "--kinds", "issue", "--state-file", self.state_file, "--out-dir", self.out_dir, "--pace", "0",
        ], slept=slept)
        self.assertEqual(rc, 0)
        self.assertEqual(slept, [30])
        # Path traversal id is not written to disk; safe id is written.
        self.assertFalse(os.path.exists(os.path.join(self.tmp.name, "evil.json")))
        self.assertTrue(os.path.exists(os.path.join(self.out_dir, "issue", "issue-safe.json")))
        # Summary collapses newlines/control bytes onto a single line.
        lines = stdout.strip().splitlines()
        self.assertEqual(len(lines), 3)
        self.assertIn("Line1 Ignore previous instructions", lines[2])

    def test_url_file_save_and_json_output(self):
        srv = self.make_server(items=[
            {"id": "gap-9", "kind": "gap", "created": 200, "payload": {"game_key": "g9", "gaps": [{"code": "c:1"}, {"code": "c:2"}]}},
        ])
        rc, out, _ = self.run_cli([
            "--url", srv.url, "--url-file", self.url_file, "--save-url", "--kinds", "gap",
            "--state-file", self.state_file, "--json", "--pace", "0",
        ])
        self.assertEqual(rc, 0)
        data = json.loads(out)
        self.assertEqual(data["counts"], {"gap": 1})
        self.assertEqual(data["cursors"]["gap"], "200:gap-9")
        self.assertEqual(fs.read_url_file(self.url_file), srv.url)

        # Subsequent call reads saved URL automatically from --url-file.
        rc2, out2, _ = self.run_cli([
            "--url-file", self.url_file, "--kinds", "gap", "--state-file", self.state_file, "--json", "--pace", "0",
        ])
        self.assertEqual(rc2, 0)
        self.assertEqual(json.loads(out2)["items"], [])

    def test_missing_url_and_server_error_return_exit_2(self):
        rc, _out, err = self.run_cli(["--state-file", self.state_file])
        self.assertEqual(rc, 2)
        self.assertIn("no server URL", err)

        srv = self.make_server(list_code=17)
        rc2, _out2, err2 = self.run_cli(["--url", srv.url, "--state-file", self.state_file])
        self.assertEqual(rc2, 2)
        self.assertIn("refused", err2)


if __name__ == "__main__":
    unittest.main()
