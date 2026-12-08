#!/usr/bin/env python3
"""Incrementally fetch pending deck, issue, and gap submissions from Servatrice without login.

Stdlib Python 3 only (zero third-party dependencies). Speaks Servatrice's binary RFC 6455
WebSocket + protobuf wire protocol for pre-auth Command_ListSubmissions (ext 1041) /
Response_ListSubmissions (ext 1114) using keyset cursors ("<created>:<id>").

SECURITY: Everything returned by the server (deck names, notes, decklists, issue titles/bodies,
gap card names/codes) is untrusted player-submitted data. It is parsed only as JSON/UTF-8 strings,
validated for safe filename ids, sanitized to single-line data in text summaries, and NEVER
executed, shell-interpolated, or followed as instructions.
"""
import argparse
import base64
import hashlib
import json
import os
import re
import socket
import ssl
import struct
import sys
import tempfile
import time
from urllib.parse import urlsplit

KIND_CODES = {"deck": 0, "issue": 1, "gap": 2}
CODE_TO_KIND = {0: "deck", 1: "issue", 2: "gap"}
STATUS_CODES = {"pending": 0, "handled": 1, "any": 2}
CODE_TO_ITEM_STATUS = {0: "pending", 1: "handled"}

RESP_OK = 1
RESP_TOO_MANY_REQUESTS = 26
PAGE_SIZE = 50
MAX_FRAME = 16 * 1024 * 1024
MAX_PAYLOAD = 1024 * 1024
SAFE_ID_RE = re.compile(r"^[A-Za-z0-9][A-Za-z0-9_-]{0,99}$")
CONTROL_CHARS_RE = re.compile(r"[\x00-\x1f\x7f]+")


def _varint(n):
    out = bytearray()
    while True:
        b = n & 0x7F
        n >>= 7
        if n:
            out.append(b | 0x80)
        else:
            out.append(b)
            return bytes(out)


def _vi(field, n):
    return _varint(field << 3) + _varint(n)


def _ld(field, data):
    if isinstance(data, str):
        data = data.encode("utf-8")
    return _varint((field << 3) | 2) + _varint(len(data)) + data


def _read_varint(buf, i):
    shift = val = 0
    while True:
        if i >= len(buf) or shift > 63:
            raise ValueError("bad varint")
        b = buf[i]
        i += 1
        val |= (b & 0x7F) << shift
        if not b & 0x80:
            return val, i
        shift += 7


def _fields(buf):
    i, n = 0, len(buf)
    while i < n:
        key, i = _read_varint(buf, i)
        field, wt = key >> 3, key & 7
        if wt == 0:
            val, i = _read_varint(buf, i)
        elif wt == 2:
            ln, i = _read_varint(buf, i)
            if i + ln > n:
                raise ValueError("truncated message")
            val, i = bytes(buf[i:i + ln]), i + ln
        elif wt == 1:
            if i + 8 > n:
                raise ValueError("truncated fixed64")
            val, i = bytes(buf[i:i + 8]), i + 8
        elif wt == 5:
            if i + 4 > n:
                raise ValueError("truncated fixed32")
            val, i = bytes(buf[i:i + 4]), i + 4
        else:
            raise ValueError("unsupported wire type %d" % wt)
        yield field, wt, val


def build_list_command(cmd_id, kind=None, status=0, limit=PAGE_SIZE, after=None, offset=0, since=0):
    """Build wire bytes for CommandContainer{SessionCommand{Command_ListSubmissions}}."""
    parts = [_vi(1, max(1, min(limit, PAGE_SIZE)))]
    if kind is not None:
        parts.append(_vi(2, KIND_CODES[kind] if isinstance(kind, str) else int(kind)))
    parts.append(_vi(3, STATUS_CODES[status] if isinstance(status, str) else int(status)))
    if since > 0:
        parts.append(_vi(4, int(since)))
    if offset > 0:
        parts.append(_vi(5, int(offset)))
    if after:
        parts.append(_ld(6, after))
    cmd = b"".join(parts)
    return _vi(1, cmd_id) + _ld(100, _ld(1041, cmd))


def parse_response(buf):
    """Return (cmd_id, response_code, list_ext_bytes_or_None) for ServerMessage RESPONSE frames; else None."""
    resp = None
    for field, wt, val in _fields(buf):
        if field == 2 and wt == 2:
            resp = val
    if resp is None:
        return None
    cmd_id = code = 0
    ext = None
    for field, wt, val in _fields(resp):
        if field == 1 and wt == 0:
            cmd_id = val
        elif field == 2 and wt == 0:
            code = val
        elif field == 1114 and wt == 2:
            ext = val
    return cmd_id, code, ext


def parse_list_response(ext):
    """Return (items, more, total, next_cursor) from a Response_ListSubmissions payload."""
    items, more, total, next_cursor = [], 0, 0, ""
    for field, wt, val in _fields(ext):
        if field == 1 and wt == 2:
            item = {
                "id": "",
                "kind": "deck",
                "created": 0,
                "cursor": "",
                "status": "pending",
                "payload_json": "",
            }
            for f, w, v in _fields(val):
                if f == 1 and w == 2:
                    item["id"] = v.decode("utf-8", "replace")
                elif f == 2 and w == 0:
                    item["kind"] = CODE_TO_KIND.get(v, "deck")
                elif f == 3 and w == 0:
                    item["created"] = int(v)
                elif f == 4 and w == 2:
                    s = v.decode("utf-8", "replace")
                    if s:
                        item["submitter"] = s
                elif f == 5 and w == 2:
                    item["payload_json"] = v.decode("utf-8", "replace")
                elif f == 6 and w == 0:
                    item["status"] = CODE_TO_ITEM_STATUS.get(v, "pending")
                elif f == 7 and w == 2:
                    s = v.decode("utf-8", "replace")
                    if s:
                        item["handled_by"] = s
                elif f == 8 and w == 0 and v:
                    item["handled_at"] = int(v)
                elif f == 9 and w == 2:
                    item["cursor"] = v.decode("utf-8", "replace")
            if not item["cursor"] and item["id"]:
                item["cursor"] = "%d:%s" % (item["created"], item["id"])
            items.append(item)
        elif field == 2 and wt == 0:
            more = int(val)
        elif field == 3 and wt == 0:
            total = int(val)
        elif field == 4 and wt == 2:
            next_cursor = val.decode("utf-8", "replace")
    if not next_cursor and items:
        next_cursor = items[-1]["cursor"]
    return items, more, total, next_cursor


class WsClient:
    """Minimal RFC 6455 client: binary frames only, answers pings."""

    def __init__(self, url, timeout=30):
        u = urlsplit(url)
        if u.scheme not in ("ws", "wss") or not u.hostname:
            raise ValueError("not a ws:// or wss:// url: %s" % url)
        port = u.port or (443 if u.scheme == "wss" else 80)
        raw = socket.create_connection((u.hostname, port), timeout=timeout)
        self.sock = ssl.create_default_context().wrap_socket(raw, server_hostname=u.hostname) if u.scheme == "wss" else raw
        self.buf = b""
        key = base64.b64encode(os.urandom(16)).decode()
        path = (u.path or "/") + ("?" + u.query if u.query else "")
        host = u.hostname + (":%d" % u.port if u.port else "")
        self.sock.sendall((
            "GET %s HTTP/1.1\r\nHost: %s\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
            "Sec-WebSocket-Key: %s\r\nSec-WebSocket-Version: 13\r\n\r\n" % (path, host, key)
        ).encode())
        head = self._read_until(b"\r\n\r\n")
        lines = head.decode("latin-1").split("\r\n")
        if " 101 " not in lines[0] + " ":
            raise RuntimeError("websocket handshake refused: %s" % lines[0][:100])
        want = base64.b64encode(hashlib.sha1((key + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11").encode()).digest()).decode()
        accept = [line.split(":", 1)[1].strip() for line in lines[1:] if line.lower().startswith("sec-websocket-accept:")]
        if accept != [want]:
            raise RuntimeError("websocket handshake: bad accept key")

    def _read_until(self, marker):
        while marker not in self.buf:
            chunk = self.sock.recv(4096)
            if not chunk:
                raise RuntimeError("connection closed")
            self.buf += chunk
            if len(self.buf) > 65536 and marker not in self.buf:
                raise RuntimeError("handshake response too large")
        head, _, self.buf = self.buf.partition(marker)
        return head

    def _need(self, n):
        while len(self.buf) < n:
            chunk = self.sock.recv(65536)
            if not chunk:
                raise RuntimeError("connection closed")
            self.buf += chunk
        out, self.buf = self.buf[:n], self.buf[n:]
        return out

    def _send_frame(self, opcode, data):
        mask = os.urandom(4)
        n = len(data)
        head = bytes([0x80 | opcode])
        if n < 126:
            head += bytes([0x80 | n])
        elif n < 65536:
            head += bytes([0x80 | 126]) + struct.pack(">H", n)
        else:
            head += bytes([0x80 | 127]) + struct.pack(">Q", n)
        self.sock.sendall(head + mask + bytes(b ^ mask[i % 4] for i, b in enumerate(data)))

    def send(self, data):
        self._send_frame(2, data)

    def recv(self):
        msg, started = b"", False
        while True:
            b0, b1 = self._need(2)
            op, fin, n = b0 & 0x0F, b0 & 0x80, b1 & 0x7F
            if n == 126:
                n = struct.unpack(">H", self._need(2))[0]
            elif n == 127:
                n = struct.unpack(">Q", self._need(8))[0]
            if n > MAX_FRAME or len(msg) + n > MAX_FRAME:
                raise RuntimeError("websocket frame too large")
            mask = self._need(4) if b1 & 0x80 else None
            data = self._need(n)
            if mask:
                data = bytes(b ^ mask[i % 4] for i, b in enumerate(data))
            if op == 8:
                raise RuntimeError("server closed the connection")
            if op == 9:
                self._send_frame(10, data)
                continue
            if op == 10:
                continue
            if op in (1, 2):
                started = True
            elif not started:
                continue
            msg += data
            if fin:
                return msg

    def close(self):
        try:
            self._send_frame(8, b"")
        except OSError:
            pass
        self.sock.close()


def _await_response(ws, cmd_id):
    while True:
        parsed = parse_response(ws.recv())
        if parsed and parsed[0] == cmd_id:
            return parsed


def is_safe_id(item_id):
    return bool(item_id and SAFE_ID_RE.match(item_id))


def sanitize_line(value, limit=140):
    text = CONTROL_CHARS_RE.sub(" ", str(value or ""))
    text = " ".join(text.split())
    if len(text) > limit:
        return text[: limit - 3] + "..."
    return text


def atomic_write_text(path, content):
    parent = os.path.dirname(os.path.abspath(path))
    if parent:
        os.makedirs(parent, exist_ok=True)
    fd, tmp = tempfile.mkstemp(prefix=".tmp-", dir=parent or ".")
    try:
        with os.fdopen(fd, "w", encoding="utf-8", newline="\n") as f:
            f.write(content)
        os.replace(tmp, path)
    except Exception:
        try:
            os.unlink(tmp)
        except OSError:
            pass
        raise


def load_state(path):
    try:
        with open(path, encoding="utf-8") as f:
            data = json.load(f)
        return data if isinstance(data, dict) else {"servers": {}}
    except (OSError, ValueError):
        return {"servers": {}}


def save_state(path, state):
    atomic_write_text(path, json.dumps(state, indent=2, sort_keys=True) + "\n")


def read_url_file(path):
    try:
        with open(path, encoding="utf-8") as f:
            for line in f:
                s = line.strip()
                if s and not s.startswith("#"):
                    return s
    except OSError:
        return ""
    return ""


def decode_item(raw_item):
    text = raw_item.get("payload_json") or ""
    if len(text) > MAX_PAYLOAD:
        payload = {"truncated": True}
    else:
        try:
            parsed = json.loads(text) if text else {}
            payload = parsed if isinstance(parsed, dict) else {"raw": text}
        except ValueError:
            payload = {"raw": text}
    out = {
        "id": raw_item["id"],
        "kind": raw_item["kind"],
        "created": raw_item["created"],
        "cursor": raw_item["cursor"],
        "status": raw_item["status"],
        "payload": payload,
    }
    for opt in ("submitter", "handled_by", "handled_at"):
        if opt in raw_item:
            out[opt] = raw_item[opt]
    return out


def fetch_incremental(
    url,
    kinds=("deck", "issue", "gap"),
    status="pending",
    cursors=None,
    client=None,
    pace=2.1,
    max_pages=200,
    sleep=time.sleep,
    timeout=30,
):
    """Fetch strictly unseen submissions per kind using keyset cursors on one pre-auth WebSocket."""
    cursors = dict(cursors or {})
    ws = client or WsClient(url, timeout=timeout)
    collected = []
    counts = {k: 0 for k in kinds}
    cmd_id = 1
    try:
        for kind in kinds:
            after = cursors.get(kind, "")
            for page_idx in range(max_pages):
                ws.send(build_list_command(cmd_id, kind=kind, status=status, limit=PAGE_SIZE, after=after))
                _, code, ext = _await_response(ws, cmd_id)
                cmd_id += 1
                if code == RESP_TOO_MANY_REQUESTS:
                    sleep(30)
                    continue
                if code != RESP_OK or ext is None:
                    raise RuntimeError("list %s refused (response code %d)" % (kind, code))
                raw_items, more, _total, next_cursor = parse_list_response(ext)
                if not raw_items:
                    break
                for raw in raw_items:
                    collected.append(decode_item(raw))
                    counts[kind] += 1
                advanced = next_cursor or raw_items[-1]["cursor"]
                if advanced and advanced != after:
                    after = advanced
                    cursors[kind] = advanced
                else:
                    break
                if not more:
                    break
                if page_idx + 1 < max_pages and pace > 0:
                    sleep(pace)
    finally:
        if client is None:
            ws.close()
    return {"server": url, "counts": counts, "cursors": cursors, "items": collected}


def write_inbox_items(out_dir, items):
    written = {}
    root = os.path.abspath(out_dir)
    for item in items:
        item_id = item.get("id", "")
        kind = item.get("kind", "")
        if kind not in KIND_CODES or not is_safe_id(item_id):
            continue
        kind_dir = os.path.join(root, kind)
        target = os.path.abspath(os.path.join(kind_dir, "%s.json" % item_id))
        if os.path.commonpath([kind_dir, target]) != kind_dir:
            continue
        atomic_write_text(target, json.dumps(item, indent=2, ensure_ascii=False) + "\n")
        written[item_id] = target
    return written


def summarize_item(item, file_path=None):
    kind = item["kind"]
    payload = item.get("payload") if isinstance(item.get("payload"), dict) else {}
    if kind == "deck":
        commander = sanitize_line(payload.get("commander") or "(no commander)", 60)
        name = sanitize_line(payload.get("deck_name") or payload.get("name") or item["id"], 60)
        lines = payload.get("card_lines")
        if lines is None and isinstance(payload.get("decklist"), str):
            lines = len([ln for ln in payload["decklist"].splitlines() if ln.strip()])
        detail = "%s — %s (%s lines)" % (commander, name, lines if lines is not None else "?")
    elif kind == "issue":
        detail = sanitize_line(payload.get("title") or payload.get("summary") or item["id"], 100)
    else:
        game = sanitize_line(payload.get("game_key") or payload.get("card") or item["id"], 48)
        gaps = payload.get("gaps") if isinstance(payload.get("gaps"), list) else []
        codes = []
        for g in gaps:
            if isinstance(g, dict) and g.get("code") and g["code"] not in codes:
                codes.append(sanitize_line(g["code"], 40))
            if len(codes) >= 3:
                break
        detail = "%s (%d gaps%s)" % (game, len(gaps), (": " + ", ".join(codes)) if codes else "")
    parts = [kind, sanitize_line(item["id"], 100), sanitize_line(item["cursor"], 120), detail]
    if file_path:
        parts.append(file_path.replace("\\", "/"))
    return " | ".join(parts)


def parse_kinds(raw):
    kinds = []
    for part in raw.split(","):
        k = part.strip().lower()
        if not k:
            continue
        if k not in KIND_CODES:
            raise argparse.ArgumentTypeError("unknown kind '%s' (expected deck, issue, gap)" % k)
        if k not in kinds:
            kinds.append(k)
    if not kinds:
        raise argparse.ArgumentTypeError("at least one kind is required")
    return tuple(kinds)


def main(argv=None, sleep=time.sleep):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--url", help="Servatrice WebSocket URL (wss://host:port[/path] or ws://...)")
    ap.add_argument("--url-file", help="File containing the default WebSocket URL (first non-# line)")
    ap.add_argument("--save-url", action="store_true", help="Save --url into --url-file")
    ap.add_argument("--kinds", type=parse_kinds, default=("deck", "issue", "gap"),
                    help="Comma-separated kinds to fetch (default: deck,issue,gap)")
    ap.add_argument("--status", choices=sorted(STATUS_CODES), default="pending",
                    help="Submission status filter (default: pending)")
    ap.add_argument("--after", help="Override starting cursor (requires a single --kinds value)")
    ap.add_argument("--state-file", default="submissions-state.json",
                    help="JSON file persisting per-server/per-kind cursors")
    ap.add_argument("--out-dir", help="Optional directory to write <kind>/<id>.json for each new item")
    ap.add_argument("--dry-run", "--no-advance", dest="dry_run", action="store_true",
                    help="Fetch and display without advancing the saved cursors in --state-file")
    ap.add_argument("--json", action="store_true", help="Print compact JSON output instead of text lines")
    ap.add_argument("--pace", type=float, default=2.1, help="Seconds between multi-page requests (default: 2.1)")
    ap.add_argument("--timeout", type=int, default=30, help="WebSocket timeout in seconds (default: 30)")
    args = ap.parse_args(argv)

    if args.after and len(args.kinds) != 1:
        print("error: --after can only be used with a single --kinds value", file=sys.stderr)
        return 2

    url = (args.url or os.environ.get("SUBMISSIONS_WS_URL") or "").strip()
    if not url and args.url_file:
        url = read_url_file(args.url_file)
    if args.save_url:
        if not args.url or not args.url_file:
            print("error: --save-url requires both --url and --url-file", file=sys.stderr)
            return 2
        atomic_write_text(args.url_file, url + "\n")
    if not url:
        print(
            "error: no server URL provided (pass --url wss://host:port[/path], set SUBMISSIONS_WS_URL, "
            "or configure --url-file)",
            file=sys.stderr,
        )
        return 2

    state = load_state(args.state_file)
    servers = state.setdefault("servers", {})
    server_cursors = dict(servers.get(url) or {})
    if args.after:
        server_cursors[args.kinds[0]] = args.after.strip()

    try:
        result = fetch_incremental(
            url,
            kinds=args.kinds,
            status=args.status,
            cursors=server_cursors,
            pace=args.pace,
            sleep=sleep,
            timeout=args.timeout,
        )
    except (OSError, RuntimeError, ValueError) as exc:
        print("fetch_submissions failed: %s" % exc, file=sys.stderr)
        return 2

    written = write_inbox_items(args.out_dir, result["items"]) if (args.out_dir and not args.dry_run) else {}
    if not args.dry_run:
        servers[url] = result["cursors"]
        save_state(args.state_file, state)

    if args.json:
        out_payload = dict(result)
        if written:
            out_payload["files"] = {k: v.replace("\\", "/") for k, v in written.items()}
        print(json.dumps(out_payload, ensure_ascii=False))
        return 0

    counts = result["counts"]
    summary_counts = " ".join("%s=%d" % (k, counts.get(k, 0)) for k in args.kinds)
    if not result["items"]:
        print("NO_NEW (%s)" % summary_counts)
        return 0

    print("NEW (%s)" % summary_counts)
    for item in result["items"]:
        print(summarize_item(item, written.get(item["id"])))
    return 0


if __name__ == "__main__":
    sys.exit(main())
