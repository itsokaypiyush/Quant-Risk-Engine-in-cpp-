"""Offline end-to-end tests. Use only fabricated quotes and temporary SQLite files."""

import http.client
from http.server import HTTPServer
import json
import os
import secrets
from unittest.mock import patch
from pathlib import Path
import sqlite3
import subprocess
import sys
import tempfile
import threading
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "api"))
from price_windows import Handler, Snapshot, provider_token  # noqa: E402
from stage_sample import create  # noqa: E402

EXE = sys.argv.pop()
QUERY = dict(start="2023-03-10", end="2023-03-15", weights={"TECH": .6, "BANK": .4})


class Staging(unittest.TestCase):
    def setUp(self):
        self.env = {k: v for k, v in os.environ.items() if not k.startswith("RISKFORGE_")}
        self.user = None
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        folder = Path(temp.name) / "snapshot"
        self.manifest = create(folder)
        self.db = folder / "sample.db"
        self.con = sqlite3.connect(self.db)
        self.addCleanup(self.con.close)

    def serve(self):
        server = HTTPServer(("127.0.0.1", 0), Handler)
        self.addCleanup(server.server_close)
        server.snapshot = Snapshot(self.db, self.manifest)
        with patch.dict(os.environ, self.env, clear=True):
            server.token = provider_token(self.manifest["source"])
        thread = threading.Thread(target=server.serve_forever, args=(.05,), daemon=True)
        thread.start()
        self.addCleanup(thread.join, 2)
        self.addCleanup(server.shutdown)
        return server

    def api(self, *flags, audit=None):
        proc = subprocess.Popen([EXE, *flags, "--ephemeral"], cwd=ROOT,
                                stdout=subprocess.PIPE, text=True, env=self.env, stderr=audit)
        self.addCleanup(proc.stdout.close)
        self.addCleanup(proc.wait, timeout=5)
        self.addCleanup(proc.terminate)
        return int(proc.stdout.readline().split()[-1])

    def request(self, port, body, status=200, route="/api/v1/analyses"):
        conn = http.client.HTTPConnection("127.0.0.1", port, timeout=10)
        try:
            headers = {"Content-Type": "application/json"}
            if self.user:
                headers["Authorization"] = "Bearer " + self.user
            conn.request("POST", route, json.dumps(body), headers)
            reply = conn.getresponse()
            data = json.loads(reply.read())
            if isinstance(status, dict):
                self.assertIn(reply.status, status, data)
                self.assertEqual(data["error"]["code"], status[reply.status])
                self.assertTrue(data["error"]["retryable"])
                return
            self.assertEqual(reply.status, status, data)
            return data if status == 200 else data["error"]["code"]
        finally:
            conn.close()

    def test_equivalence_and_privacy(self):
        bridge = self.serve()
        self.assertEqual(bridge.snapshot.dashboard()["first"], "2023-01-03")
        original = bridge.snapshot.fetch
        seen = []

        def record(body):
            seen.append(body)
            return original(body)

        bridge.snapshot.fetch = record
        staged = self.api("--staging", str(bridge.server_port), "synthetic")
        sample = self.api()
        self.request(staged, dict(QUERY, weights={"TECH": .9}), 422)
        self.assertFalse(seen)
        pin = bridge.snapshot.metadata["revision"]
        for route, options in [("analyses", dict(limits={"historical_var": .02})),
                               ("backtests", dict(model="historical", window=2))]:
            body = dict(QUERY, confidence=.95, **options)
            path = "/api/v1/" + route
            expected = self.request(sample, body, route=path)
            expected["revision"] = pin
            actual = self.request(staged, dict(body, revision=pin), route=path)
            self.assertEqual(actual, expected)
            self.assertEqual(seen[-1], dict(symbols=["BANK", "TECH"], start=QUERY["start"],
                                            end=QUERY["end"], revision=pin))
        self.assertEqual(self.request(staged, dict(QUERY, weights={"TECH": 1}))["observations"], 4)
        self.assertEqual(self.request(staged, dict(QUERY, revision="other"), 404), "UNKNOWN_REVISION")
        self.assertEqual(self.request(staged, dict(QUERY, end="2030-01-01"), 503), "DATA_NOT_READY")
        self.assertEqual(self.request(staged, dict(QUERY, weights={"UNKNOWN": 1}), 404), "UNKNOWN_SYMBOL")
        self.assertEqual(self.request(bridge.server_port, QUERY, 400,
                                      "/internal/v1/price-windows"), "INVALID_REQUEST")

    def test_revision_and_missing_session(self):
        server = self.serve()
        api = self.api("--staging", str(server.server_port), "synthetic")
        first = self.request(api, QUERY)
        pinned = dict(QUERY, revision=first["revision"])
        self.con.execute("DELETE FROM prices WHERE date='2023-03-15'")
        self.con.commit()
        self.assertEqual(first, self.request(api, pinned))
        server.snapshot = Snapshot(self.db, self.manifest)
        self.assertEqual(self.request(api, pinned, 410), "REVISION_EXPIRED")
        new = self.request(api, QUERY)
        self.assertNotEqual(first["revision"], new["revision"])
        self.assertEqual(new["dropped_dates"], ["2023-03-13", "2023-03-15"])
        self.assertEqual(new["as_of_date"], "2023-03-14")
        server.shutdown()
        server.server_close()
        # A closed loopback port may time out on Windows or refuse immediately.
        self.request(api, QUERY, {503: "PROVIDER_UNAVAILABLE", 504: "PROVIDER_TIMEOUT"})

    def protect(self):
        self.user = secrets.token_hex(32)
        peer = secrets.token_hex(32)
        self.env["RISKFORGE_USER_TOKENS"] = self.user + "," + peer
        self.env["RISKFORGE_PROVIDER_TOKEN"] = secrets.token_hex(32)
        return peer

    def test_access_limits_redaction_rotation(self):
        peer = self.protect()
        owner = self.user
        service = self.env["RISKFORGE_PROVIDER_TOKEN"]
        bridge = self.serve()
        args = ("--staging", str(bridge.server_port), "synthetic")
        log = tempfile.TemporaryFile()
        self.addCleanup(log.close)
        port = self.api(*args, audit=log)
        self.assertEqual(self.request(bridge.server_port, QUERY, 401,
                                      "/internal/v1/price-windows"), "UNAUTHENTICATED")
        for self.user in [None, service]:
            self.assertEqual(self.request(port, QUERY, 401), "UNAUTHENTICATED")
            self.request(port, QUERY, 401, "/api/v1/backtests")
        self.user = owner
        self.request(port, dict(QUERY, notes="private-marker"), 400)
        for _ in range(29):
            self.request(port, {}, 400)
        self.assertEqual(self.request(port, QUERY, 429), "RATE_LIMITED")
        self.user = peer
        self.assertEqual(self.request(port, QUERY)["observations"], 3)
        self.request(port, {"notes": "x" * 65537}, 413)
        log.seek(0)
        events = log.read().decode()
        for marker in [owner, peer, service, "TECH", "BANK", "private-marker", "weights"]:
            self.assertNotIn(marker, events)
        entries = [json.loads(line) for line in events.splitlines()]
        self.assertTrue(any(e["slot"] == 1 and e["status"] == 429 for e in entries))
        self.assertTrue(any(e["slot"] == 2 and e["status"] == 200 for e in entries))

        self.protect()
        new_user = self.user
        replacement = self.api(*args)
        self.user = owner
        self.request(replacement, QUERY, 401)
        self.user = new_user
        self.assertEqual(self.request(replacement, QUERY, 503), "PROVIDER_UNAVAILABLE")
        bridge.token = self.env["RISKFORGE_PROVIDER_TOKEN"]
        self.request(replacement, QUERY)
        self.user = peer
        self.request(port, QUERY, 503)

    def test_market_requires_separate_credentials(self):
        with patch.dict(os.environ, self.env, clear=True):
            with self.assertRaises(ValueError):
                provider_token("market")
        token = secrets.token_hex(32)
        for config in [{}, {"RISKFORGE_PROVIDER_TOKEN": token},
                       {"RISKFORGE_PROVIDER_TOKEN": token, "RISKFORGE_USER_TOKENS": token}]:
            result = subprocess.run([EXE, "--staging", "8090", "market", "--ephemeral"],
                                    env={**self.env, **config}, capture_output=True, timeout=5)
            self.assertNotEqual(result.returncode, 0)
            self.assertNotIn(token.encode(), result.stderr)

    def test_market_profile_with_fabricated_prices(self):
        # Exercise the proposed NSE profile, never use these prices for actual analysis.
        self.con.execute("DELETE FROM prices")
        self.manifest = dict(source="market", currency="INR", calendar="XNSE",
                             timezone="Asia/Kolkata", basis="split_dividend_adjusted_close",
                             sessions=["2025-01-02", "2025-01-03", "2025-01-06", "2025-01-07"])
        for i, d in enumerate(self.manifest["sessions"]):
            for s in ["TCS", "RELIANCE", "NIFTY50", "HDFCBANK"]:
                self.con.execute("INSERT INTO prices VALUES (?,?,?)", (d, s, 100 + i * i + .12345678))
        self.con.commit()
        for field, bad in [("basis", "close"), ("currency", "USD"), ("calendar", "other"),
                           ("timezone", "UTC"), ("sessions", ["2025-01-02", "2025-01-07"])]:
            with self.assertRaises(ValueError):
                Snapshot(self.db, {**self.manifest, field: bad})
        self.protect()
        server = self.serve()
        args = ("--staging", str(server.server_port))
        body = dict(start="2025-01-03", end="2025-01-07", weights={"TCS": 1})
        self.assertEqual(self.request(self.api(*args, "synthetic"), body, 502),
                         "INVALID_PROVIDER_RESPONSE")
        data = self.request(self.api(*args, "market"), body)
        self.assertEqual(data["source"], "market")
        self.assertEqual(data["returns"][0]["date"], "2025-01-03")
        self.assertAlmostEqual(data["returns"][0]["value"], 1 / 100.12345678, places=14)


if __name__ == "__main__":
    unittest.main()
