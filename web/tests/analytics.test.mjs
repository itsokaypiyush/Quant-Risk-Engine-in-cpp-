import test from "node:test";
import assert from "node:assert/strict";
import { drawdownPeriod, lossSeries, plotScale, signedScale } from "../app/analytics.ts";
import { requestHeaders, revision } from "./endpoint.mjs";

const series = (...values) => values.map((value, i) => ({ date: "day " + (i + 1), value }));

test("Initial wealth counts and no recovery date is inferred", () => {
  assert.deepEqual(drawdownPeriod(series(-0.25, 0.1)), {
    peak: undefined,
    trough: "day 1",
    depth: 0.25,
    recovery: undefined,
  });
  assert.equal(drawdownPeriod(series(0, 0.25)), null);
});
test("Deepest decline follows compounded wealth and first recovery", () => {
  assert.deepEqual(drawdownPeriod(series(-0.125, 1, -0.5, -0.5, 3, 0.1)), {
    peak: "day 2",
    trough: "day 4",
    recovery: "day 5",
    depth: 0.75,
  });
});
test("Signed contributions share a zero and accommodate leverage", () => {
  const bar = signedScale([null, -0.5, 1.5], 1);
  assert.deepEqual(bar(-0.5), { marginLeft: "0%", width: "25%" });
  assert.deepEqual(bar(1.5), { marginLeft: "25%", width: "75%" });
  assert.equal(signedScale([0, null])(0).width, "0%");
});
test("A single flat observation stays in the plot", () => {
  const scale = plotScale([0, 0], 1);
  assert.equal(scale.x(0), 50);
  assert.ok(scale.y(0) >= 0 && scale.y(0) <= 100);
});
test("Loss inverts return while preserving engine flags, including at equality", () => {
  const rows = lossSeries([
    { actual_return: -0.02, value_at_risk: 0.02, exceeded: false },
    { actual_return: 0.03, value_at_risk: -0.04, exceeded: true },
  ]);
  assert.deepEqual(
    rows.map((r) => [r.loss, r.exceeded]),
    [
      [0.02, false],
      [-0.03, true],
    ],
  );
});

test(
  "Reconcile charts with synthetic C++ outputs",
  { skip: !process.env.RISKFORGE_TEST_URL },
  async () => {
    const common = {
      revision,
      start: "2024-11-25",
      end: "2025-11-24",
      weights: { TECH: 0.4, BANK: 0.25, ENERGY: 0.2, INDEX: 0.15 },
      confidence: 0.95,
    };
    async function post(path, options) {
      const res = await fetch(process.env.RISKFORGE_TEST_URL + "/v1/" + path, {
        method: "POST",
        headers: requestHeaders(),
        redirect: "error",
        body: JSON.stringify({ ...common, ...options }),
      });
      assert.equal(res.status, 200);
      return res.json();
    }
    const a = await post("analyses", { config: { evt_threshold: 0.01 } });
    const metric = (name) =>
      a.metrics.find((m) => m.name === name && m.scope === "PORTFOLIO").value;
    const near = (one, two) => assert.ok(Math.abs(one - two) < 1e-10);
    near(drawdownPeriod(a.returns).depth, metric("max_drawdown"));
    near(metric("low_vol_probability") + metric("high_vol_probability"), 1);
    const contributions = a.metrics.filter((m) => m.name === "risk_contribution");
    assert.equal(contributions.length, 4);
    near(
      contributions.reduce((sum, m) => sum + m.value, 0),
      metric("volatility"),
    );
    const b = await post("backtests", { window: 60, model: "historical" });
    const rows = lossSeries(b.forecasts);
    assert.deepEqual(
      rows.map((r) => r.date),
      a.returns.slice(60).map((r) => r.date),
    );
    rows.forEach((r, i) => {
      near(r.loss, -a.returns[i + 60].value);
      assert.equal(r.exceeded, r.loss > r.value_at_risk);
    });
    assert.equal(rows.filter((r) => r.exceeded).length, b.exceedances);
  },
);
