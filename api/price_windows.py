"""Loopback staging bridge for the pipeline's prices(date, symbol, close) table."""
import argparse
from contextlib import closing
from datetime import date
from hashlib import sha256
from http.server import BaseHTTPRequestHandler, HTTPServer
import json
import math
import os
import re
import secrets
from pathlib import Path
import sqlite3
from uuid import uuid4


# The market profile is provisional until the exchange calendar is confirmed.
PROFILES = {
    "synthetic": ("XXX", "sample-weekdays", "synthetic", "UTC",
                  {"TECH", "BANK", "INDEX", "ENERGY"}),
    "market": ("INR", "XNSE", "split_dividend_adjusted_close", "Asia/Kolkata",
               {"NIFTY50", "RELIANCE", "TCS", "HDFCBANK"}),
}


def unique(items):
    obj = dict(items)
    if len(obj) != len(items):
        raise ValueError("duplicate key")
    return obj


def day(value):
    if not isinstance(value, str) or date.fromisoformat(value).isoformat() != value:
        raise ValueError("Expected ISO session date")
    return value


class Rejected(Exception):
    def __init__(self, status, code, field=None):
        self.status, self.code, self.field = status, code, field


class Snapshot:
    """Read a single SQLite snapshot at startup. Never mix subsequent refreshes."""
    def __init__(self, database, manifest):
        source = manifest["source"]
        currency, calendar, basis, zone, allowed = PROFILES[source]
        self.metadata = dict(source=source, currency=currency, calendar=calendar, basis=basis)
        if any(manifest.get(k) != v for k, v in self.metadata.items()) or manifest.get("timezone") != zone:
            raise ValueError("Incompatible price metadata")
        sessions = [day(d) for d in manifest["sessions"]]
        if not 2 <= len(sessions) <= 10000 or sessions != sorted(set(sessions)):
            raise ValueError("Expected ordered unique sessions")
        self.rows = {d: {} for d in sessions}
        self.symbols = set()
        uri = Path(database).resolve().as_uri() + "?mode=ro"
        with closing(sqlite3.connect(uri, uri=True)) as db:
            for d, symbol, price in db.execute("SELECT date, symbol, close FROM prices"):
                if (d not in self.rows or symbol not in allowed or symbol in self.rows[d]
                        or not isinstance(price, (int, float)) or not math.isfinite(price) or price <= 0):
                    raise ValueError("Invalid quote, symbol or session")
                self.rows[d][symbol] = price
                self.symbols.add(symbol)
        if self.symbols != allowed:
            raise ValueError("Incomplete pipeline universe")
        self.last = sessions[-1]
        payload = json.dumps([self.metadata, zone, self.rows], sort_keys=True, allow_nan=False)
        self.metadata["revision"] = "sqlite-" + sha256(payload.encode()).hexdigest()

    def dashboard(self):
        common = [d for d, row in self.rows.items() if row.keys() == self.symbols]
        if len(common) < 2:
            raise ValueError("Dashboard requires two complete common closes")
        return dict(source=self.metadata["source"], revision=self.metadata["revision"],
                    first=common[1], last=self.last)

    def fetch(self, query):
        if not isinstance(query, dict) or query.keys() - {"symbols", "start", "end", "revision"}:
            raise Rejected(400, "INVALID_REQUEST")
        symbols = query.get("symbols")
        if not isinstance(symbols, list) or not symbols or not all(isinstance(s, str) and s for s in symbols):
            raise Rejected(400, "INVALID_REQUEST", "symbols")
        if len(symbols) > 20:
            raise Rejected(413, "REQUEST_TOO_LARGE")
        if len(set(symbols)) != len(symbols):
            raise Rejected(400, "INVALID_REQUEST", "symbols")
        if not set(symbols) <= self.symbols:
            raise Rejected(404, "UNKNOWN_SYMBOL", "symbols")
        start, end = day(query.get("start")), day(query.get("end"))
        if start > end:
            raise Rejected(400, "INVALID_REQUEST", "end")
        pin = query.get("revision", self.metadata["revision"])
        if not isinstance(pin, str) or not pin:
            raise Rejected(400, "INVALID_REQUEST", "revision")
        if pin != self.metadata["revision"]:
            raise Rejected(410 if pin.startswith("sqlite-") else 404,
                           "REVISION_EXPIRED" if pin.startswith("sqlite-") else "UNKNOWN_REVISION",
                           "revision")
        if end > self.last:
            raise Rejected(503, "DATA_NOT_READY", "end")
        prior, rows, usable = None, [], False
        for d, prices in self.rows.items():
            if d > end:
                break
            complete = all(s in prices for s in symbols)
            if d < start and not complete:
                continue
            row = {"date": d, "prices": {s: prices.get(s) for s in symbols}}
            if d < start:
                prior = row
            else:
                rows.append(row)
                usable |= complete
                if len(rows) > 1000:
                    raise Rejected(413, "REQUEST_TOO_LARGE")
        if prior is None:
            raise Rejected(422, "NO_PRIOR_PRICE", "start")
        if not usable:
            raise Rejected(422, "INSUFFICIENT_HISTORY")
        return dict(self.metadata, prior=prior, rows=rows)


def provider_token(source):
    token = os.getenv("RISKFORGE_PROVIDER_TOKEN")
    if token is None and source == "synthetic":
        return None
    if not token or not re.fullmatch("[a-f0-9]{64}", token):
        raise ValueError("A valid provider credential is required")
    return token


class Handler(BaseHTTPRequestHandler):
    def setup(self):
        super().setup()
        self.connection.settimeout(3)

    def log_message(self, *args):
        pass

    def reply(self, status, body):
        data = json.dumps(body, allow_nan=False).encode()
        self.send_response(status)
        self.send_header("Content-Type", "application/json")
        self.send_header("Cache-Control", "no-store")
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    def do_POST(self):
        try:
            if self.path != "/internal/v1/price-windows":
                raise Rejected(404, "INVALID_REQUEST")
            token = self.server.token
            if token is not None:
                values = self.headers.get_all("Authorization", [])
                if len(values) != 1 or not secrets.compare_digest(
                        values[0].encode(), ("Bearer " + token).encode()):
                    raise Rejected(401, "UNAUTHENTICATED")
            if self.headers.get_content_type() != "application/json":
                raise Rejected(400, "INVALID_REQUEST")
            size = int(self.headers.get("Content-Length", "0"))
            if not 0 < size <= 65536:
                raise Rejected(413, "REQUEST_TOO_LARGE")
            try:
                query = json.loads(self.rfile.read(size).decode(), object_pairs_hook=unique)
            except (ValueError, RecursionError):
                raise Rejected(400, "INVALID_JSON")
            self.reply(200, self.server.snapshot.fetch(query))
            return
        except Rejected as exc:
            error = exc
        except ValueError:
            error = Rejected(400, "INVALID_REQUEST")
        self.reply(error.status, {"error": dict(code=error.code, field=error.field,
                   message="Price request rejected", request_id=uuid4().hex,
                   retryable=error.status in (429, 503, 504))})


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("database", type=Path)
    parser.add_argument("manifest", type=Path)
    parser.add_argument("--port", type=int, default=8090)
    parser.add_argument("--describe", action="store_true", help="Print dashboard configuration and exit")
    args = parser.parse_args()
    snapshot = Snapshot(args.database, json.loads(args.manifest.read_text(encoding="utf-8-sig"),
                                                object_pairs_hook=unique))
    if args.describe:
        print(json.dumps(snapshot.dashboard()))
        raise SystemExit(0)
    with HTTPServer(("127.0.0.1", args.port), Handler) as server:
        server.snapshot = snapshot
        server.token = provider_token(snapshot.metadata["source"])
        print(server.server_port, snapshot.metadata["source"], snapshot.metadata["revision"], flush=True)
        server.serve_forever()
