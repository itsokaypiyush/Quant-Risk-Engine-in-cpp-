import type { Point, Replay } from "./risk";
// Every point is a close. Subranges start at the preceding retained close.
export function performance(rows: Point[], drawdown = false) {
  let wealth = 1,
    peak = 1;
  return rows.map(({ date, value }) => {
    wealth *= 1 + value;
    peak = Math.max(peak, wealth);
    return { date, value: drawdown ? wealth / peak - 1 : wealth - 1 };
  });
}

export function plotScale(values: number[], count: number) {
  const lo = Math.min(0, ...values),
    hi = Math.max(0, ...values);
  const step = Math.pow(10, Math.floor(Math.log10((hi - lo || 0.01) / 4)));
  const unit = [1, 2, 2.5, 5, 10].map((v) => v * step).find((v) => v >= (hi - lo) / 5) ?? step * 10;
  const low = Math.floor(lo / unit) * unit,
    high = Math.ceil(hi / unit) * unit || (lo ? 0 : unit * 4);
  const span = high - low;
  const ticks = Array.from({ length: Math.round(span / unit) + 1 }, (_, i) => low + i * unit);
  const x = (i: number) => (count === 1 ? 50 : (100 * i) / (count - 1));
  const y = (v: number) => (100 * (high - v)) / span;

  return { ticks, x, y };
}
export function signedScale(values: (number | null)[], floor = 0) {
  const valid = values.filter((v) => v !== null);
  const low = Math.min(0, ...valid),
    high = Math.max(floor, ...valid);
  const at = (n: number) => (100 * (n - low)) / (high - low || 1);
  return (n: number) => ({
    marginLeft: Math.min(at(0), at(n)) + "%",
    width: Math.abs(at(n) - at(0)) + "%",
  });
}
export function lossSeries(rows: Replay["forecasts"]) {
  return rows.map((f, index) => ({ ...f, index, loss: -f.actual_return }));
}
export function drawdownPeriod(rows: Point[]) {
  const series = performance(rows, true);
  let peak = -1,
    worst = 0,
    trough = -1,
    start = -1;
  series.forEach(({ value }, i) => {
    if (value === 0) peak = i;
    if (-value > worst) {
      worst = -value;
      start = peak;
      trough = i;
    }
  });
  if (trough < 0) return null;
  return {
    peak: rows[start]?.date,
    trough: rows[trough].date,
    recovery: series.slice(trough + 1).find((d) => d.value === 0)?.date,
    depth: worst,
  };
}
