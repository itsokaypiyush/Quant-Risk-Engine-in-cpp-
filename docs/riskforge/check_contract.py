"""Check the Phase 7 Markdown fixtures using only Python's standard library."""
import argparse
import csv
import json
import math
import re
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]


def require(condition, message):
    if not condition:
        raise ValueError(message)


def unique_keys(pairs):
    result = {}
    for key, value in pairs:
        require(key not in result, f"Duplicate key {key}")
        result[key] = value
    return result


def fixtures():
    text = (HERE / "API_CONTRACTS.md").read_text(encoding="utf-8")
    blocks = re.findall(r"\*\*([A-Za-z ]+)\*\*\s+```json\n(.*?)\n```", text, re.S)
    require(len(blocks) == text.count("```json") == 7, "Expected seven JSON blocks")
    examples = {title.lower().replace(" ", "-"): json.loads(body, object_pairs_hook=unique_keys)
                for title, body in blocks}
    json.dumps(examples, allow_nan=False)
    return examples


def close(actual, expected):
    require(math.isclose(actual, expected, abs_tol=1e-12, rel_tol=0),
            f"Expected {expected}, got {actual}")


def check(examples):
    query = examples["price-request"]
    prices = examples["price-response"]
    request = examples["analysis-request"]
    result = examples["analysis-response"]
    backtest = examples["backtest-request"]
    replay = examples["backtest-response"]
    require(examples["error-response"]["error"]["code"] == "UNKNOWN_SYMBOL", "Error fixture")
    for key in ("start", "end", "revision"):
        require(query[key] == request[key] == backtest[key], key)
    require(prices["revision"] == query["revision"], "Revision mismatch")
    require(request["weights"] == backtest["weights"], "Weights differ")
    weights = request["weights"]
    close(sum(weights.values()), 1)
    require(set(weights) == set(query["symbols"]), "Symbol mismatch")
    require(request["confidence"] == backtest["confidence"] == 0.95, "Confidence mismatch")

    with (ROOT / "data/sample_prices.csv").open(encoding="utf-8-sig", newline="") as stream:
        rows = [{"date": row["date"], "prices": {s: float(row[s]) if row[s] else None
                                                for s in weights}}
                for row in csv.DictReader(stream)]
    prior = [r for r in rows if r["date"] < query["start"] and all(r["prices"].values())][-1]
    window = [r for r in rows if query["start"] <= r["date"] <= query["end"]]
    require(prices["prior"] == prior and prices["rows"] == window, "CSV fixture mismatch")

    previous = prior["prices"]
    dropped, returns = [], []
    for row in prices["rows"]:
        current = row["prices"]
        if None in current.values():
            dropped.append(row["date"])
            continue
        value = sum(w * (current[s] / previous[s] - 1) for s, w in weights.items())
        returns.append((row["date"], value))
        previous = current
    require(len(result["returns"]) == len(returns) == 3, "Return count")
    for actual, (date, value) in zip(result["returns"], returns):
        require(actual["date"] == date, "Return date")
        close(actual["value"], value)
    for response in (result, replay):
        require(response["as_of_date"] == returns[-1][0], "Effective date")
        require(response["observations"] == len(returns), "Observations")
        require(response["dropped_dates"] == dropped, "Dropped dates")
        for key in ("revision", "source"):
            require(response[key] == prices[key], key)

    # For this three-return example the 5th percentile is 10% along
    # the first interval. The historical CVaR tail has one observation.
    worst, second, _ = sorted(value for _, value in returns)
    metrics = {m["name"]: m for m in result["metrics"]}
    require(set(metrics) == set(request["metrics"]), "Metric selection")
    close(metrics["historical_var"]["value"], -(0.9 * worst + 0.1 * second))
    close(metrics["historical_cvar"]["value"], -worst)
    evt = metrics["evt_var"]
    require(evt["status"] == "unavailable" and evt["value"] is None and evt["note"], "EVT")
    alerts = [{"metric": name, "value": metrics[name]["value"],
               "limit": limit, "date": result["as_of_date"]}
              for name, limit in request["limits"].items()
              if metrics[name]["value"] is not None and metrics[name]["value"] > limit]
    require(result["alerts"] == alerts, "Alert mismatch")

    require(backtest["window"] == 2 and backtest["model"] == "historical", "Training window")
    require(all(r > 0 for _, r in returns[:2]), "Expected zero loss forecast")
    require(len(replay["forecasts"]) == 1, "Forecast count")
    forecast = replay["forecasts"][0]
    require(forecast["date"] == returns[2][0], "Forecast date")
    close(forecast["actual_return"], returns[2][1])
    close(forecast["value_at_risk"], 0)
    require(forecast["exceeded"] is True and replay["exceedances"] == 1 and worst == returns[2][1],
            "Expected one exceedance")
    lr = -2 * math.log1p(-backtest["confidence"])
    close(replay["kupiec"]["likelihood_ratio"], lr)
    require(replay["kupiec"]["reject_at_five_percent"] == (lr > 3.841458820694124), "Kupiec")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--export", type=Path, help="Write JSON fixtures into a new directory")
    args = parser.parse_args()
    examples = fixtures()
    check(examples)
    print("Validated 7 JSON bodies, sample prices, 3 returns, VaR, CVaR, alerts and Kupiec.")
    if args.export:
        args.export.mkdir(parents=True, exist_ok=False)
        for name, body in examples.items():
            (args.export / (name + ".json")).write_text(
                json.dumps(body, indent=2, allow_nan=False) + "\n", encoding="utf-8")
        print(f"Exported {len(examples)} fixtures to {args.export}")
