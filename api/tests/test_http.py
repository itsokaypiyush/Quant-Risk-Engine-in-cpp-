"""Run against a spawned executable or an already-running local container port."""
import http.client
import json
import os
from pathlib import Path
import subprocess
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "docs/riskforge"))
from check_contract import fixtures  # noqa: E402

EXAMPLES = fixtures()
ANALYSIS = EXAMPLES["analysis-request"]
BACKTEST = EXAMPLES["backtest-request"]


class ApiTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        if target.isdecimal():
            cls.port = int(target)
            return
        server = subprocess.Popen([target, "--ephemeral"], cwd=ROOT,
                                  env={k: v for k, v in os.environ.items()
                                       if not k.startswith("RISKFORGE_")},
                                  stdout=subprocess.PIPE, text=True)
        cls.addClassCleanup(server.stdout.close)
        cls.addClassCleanup(server.wait, timeout=5)
        cls.addClassCleanup(server.terminate)
        line = server.stdout.readline()
        if not line.startswith("RiskForge synthetic API port "):
            raise RuntimeError(f"API failed to start: {line}")
        cls.port = int(line.split()[-1])

    def call(self, body, status=200, route="analyses", mime="application/json"):
        conn = http.client.HTTPConnection("127.0.0.1", self.port, timeout=20)
        try:
            if not isinstance(body, str):
                body = json.dumps(body)
            conn.request("POST", "/api/v1/" + route, body, {"Content-Type": mime})
            reply = conn.getresponse()
            raw = reply.read()
            self.assertEqual(reply.status, status, raw[:300])
            self.assertEqual(reply.getheader("Content-Type"), "application/json")
            result = json.loads(raw)
            if status != 200:
                error = result["error"]
                self.assertTrue(error["request_id"])
                self.assertEqual(error["retryable"], status in (429, 503, 504))
                return error["code"]
            return result
        finally:
            conn.close()

    def compare(self, actual, expected):
        if isinstance(expected, dict):
            self.assertEqual(actual.keys(), expected.keys())
            for key in expected:
                self.compare(actual[key], expected[key])
        elif isinstance(expected, list):
            self.assertEqual(len(actual), len(expected))
            for left, right in zip(actual, expected):
                self.compare(left, right)
        elif type(expected) in (float, int):
            self.assertAlmostEqual(actual, expected, delta=1e-12)
        else:
            self.assertEqual(actual, expected)

    def test_contract(self):
        self.compare(self.call(ANALYSIS), EXAMPLES["analysis-response"])
        self.compare(self.call(BACKTEST, route="backtests"), EXAMPLES["backtest-response"])

    def test_weight_order_gaps_and_boundaries(self):
        result = self.call(dict(ANALYSIS, weights={"BANK": 0.4, "TECH": 0.6}))
        self.compare(result, EXAMPLES["analysis-response"])
        limits = {"historical_var": result["metrics"][0]["value"]}
        self.assertEqual(self.call(dict(ANALYSIS, limits=limits))["alerts"], [])
        self.assertEqual(self.call(dict(ANALYSIS, weights={"TECH": 1}))["observations"], 4)
        self.assertEqual(self.call(dict(ANALYSIS, end="2023-03-13"))["as_of_date"], "2023-03-10")

    def test_provider_errors(self):
        for change, status, code in [
            (dict(weights={"UNKNOWN": 1}), 404, "UNKNOWN_SYMBOL"),
            (dict(revision="other"), 404, "UNKNOWN_REVISION"),
            (dict(start="2023-01-02"), 422, "NO_PRIOR_PRICE"),
            (dict(start="2023-03-13", end="2023-03-13"), 422, "INSUFFICIENT_HISTORY"),
            (dict(end="2030-01-01"), 503, "DATA_NOT_READY"),
            (dict(weights={"UNKNOWN": 0.7}), 422, "INVALID_WEIGHTS"),
        ]:
            with self.subTest(code=code):
                self.assertEqual(self.call(dict(ANALYSIS, **change), status), code)

    def test_validation(self):
        for change in [dict(confidence=95), dict(config={"seed": -1}), dict(start="2023-02-29"),
                       dict(metrics=["bad"]), dict(config={"compound": 1}), dict(config=None),
                       dict(limits={"volatility": 0}), dict(dataFile="invalid"), dict(weights=[])]:
            with self.subTest(change=change):
                self.assertEqual(self.call(dict(ANALYSIS, **change), 400), "INVALID_REQUEST")
        for raw in ['{"weights":{"A":1,"A":2}}', '{"value":NaN}', '{', '{"a":1e999}']:
            self.assertEqual(self.call(raw, 400), "INVALID_JSON")
        self.assertEqual(self.call(ANALYSIS, 400, mime="text/plain"), "INVALID_REQUEST")
        self.assertEqual(self.call("x" * 65537, 413), "REQUEST_TOO_LARGE")
        self.assertEqual(self.call(dict(ANALYSIS, config={"paths": 100001}), 413), "REQUEST_TOO_LARGE")

    def test_backtest_options(self):
        for model in ("historical", "parametric", "ewma", "arch", "garch", "hmm"):
            request = dict(BACKTEST, start="2023-03-10", end="2023-04-12", window=20, model=model)
            if model == "arch":
                request["arch"] = {"omega": 0.0001, "alpha": 0.15}
            with self.subTest(model=model):
                result = self.call(request, route="backtests")
                self.assertEqual(len(result["forecasts"]), result["observations"] - 20)
        self.assertEqual(self.call(dict(BACKTEST, window=3), 422, "backtests"), "INSUFFICIENT_HISTORY")
        self.assertEqual(self.call(dict(BACKTEST, model="arch"), 400, "backtests"), "INVALID_REQUEST")

    def test_full_analysis(self):
        request = {"start": "2023-01-03", "end": "2025-11-24", "weights": ANALYSIS["weights"],
                   "config": {"evt_threshold": 0.01, "compound": True, "seed": 17, "horizon": 2}}
        result = self.call(request)
        self.assertEqual(result["observations"], 753)
        self.assertEqual(len(result["metrics"]), 22)
        self.assertTrue(all(m["value"] is not None or m["note"] for m in result["metrics"]))


if __name__ == "__main__":
    target = sys.argv.pop(1)
    unittest.main(verbosity=2)
