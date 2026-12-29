import { test } from "node:test";
import assert from "node:assert/strict";
import { previousPeriod, compare, reportCsv, limitState } from "../app/reports.ts";
import { requestHeaders, revision } from "./endpoint.mjs";
test("Earlier inclusive dates respect leap days and sample bounds", () => {
  assert.deepEqual(previousPeriod("2024-03-01", "2024-03-03", "2023-01-03"), {
    start: "2024-02-27",
    end: "2024-02-29",
  });
  assert.deepEqual(previousPeriod("2023-01-05", "2024-01-01", "2023-01-03"), {
    start: "2023-01-03",
    end: "2023-01-04",
  });
  assert.equal(previousPeriod("2023-01-03", "2024-01-01", "2023-01-03"), null);
});
const metric = (scope, value) => ({
  scope,
  name: "risk_contribution",
  value,
  note: value === null ? 'missing, "sample"' : "",
});
const fixture = (metrics) => ({
  request: { start: "2025-01-01", end: "2025-01-20", confidence: 0.95 },
  result: {
    metrics,
    alerts: [],
    revision: "sample-v1",
    as_of_date: "2025-01-17",
    source: "synthetic",
    observations: 12,
    dropped_dates: ["2025-01-20"],
  },
});
test("Match scope and metric even after reordering, preserving zero and missing values", () => {
  const a = fixture([metric("A", 0), metric("B", null)]);
  const b = fixture([metric("B", 1), metric("A", 0.01)]);
  assert.deepEqual(
    compare(a, b).map((r) => r.delta),
    [-0.01, null],
  );
  const csv = reportCsv(a, b);
  assert.match(csv, /"A","0","ok"/);
  assert.match(csv, /"B","","unavailable","missing, ""sample"""/);
  assert.match(csv, /"current","-0.01"/);
  assert.equal(csv.split("\r\n").length, 5);
});
test(
  "Reconcile both CSV periods, equality and a breach with C++",
  { skip: !process.env.RISKFORGE_TEST_URL },
  async () => {
    async function run(start, end, limits) {
      const request = {
        start,
        end,
        limits,
        revision,
        weights: { TECH: 0.6, BANK: 0.4 },
        confidence: 0.95,
        config: { evt_threshold: 0.01 },
      };
      const res = await fetch(process.env.RISKFORGE_TEST_URL + "/v1/analyses", {
        method: "POST",
        headers: requestHeaders(),
        redirect: "error",
        body: JSON.stringify(request),
      });
      assert.equal(res.status, 200);
      return { request, result: await res.json() };
    }
    const current = ["2025-01-01", "2025-11-24"];
    const base = await run(...current);
    const names = ["historical_var", "historical_cvar", "max_drawdown", "high_vol_probability"];
    const limits = Object.fromEntries(
      names.map((n) => [n, base.result.metrics.find((m) => m.name === n).value]),
    );
    for (const value of Object.values(limits)) assert.ok(value > 0);
    const a = await run(...current, limits);
    assert.deepEqual(a.result.alerts, []);
    const b = await run("2024-01-01", "2024-11-24", limits);
    const csv = reportCsv(a, b).split("\r\n");
    assert.equal(csv.length, a.result.metrics.length + b.result.metrics.length + 1);
    for (const [i, s] of [a, b].entries())
      for (const m of s.result.metrics) {
        const prefix =
          [s.result.as_of_date, m.name, m.scope, m.value ?? ""]
            .map((v) => '"' + v + '"')
            .join(",") + ",";
        const line = csv.find((l) => l.startsWith(prefix));
        assert.ok(line?.includes(i ? '"previous"' : '"current"'));
        if (!i && names.includes(m.name)) assert.equal(limitState(s, m).state, "Within limit");
      }
    const breached = await run(...current, { historical_var: 0 });
    assert.equal(breached.result.alerts.length, 1);
    assert.match(reportCsv(breached), /"0","Exceeded"/);
  },
);
