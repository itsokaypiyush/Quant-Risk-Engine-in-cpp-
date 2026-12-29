import { useState } from "react";
import { date, pct, type Point } from "./risk";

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

export default function Chart({ rows }: { rows: Point[] }) {
  const [range, setRange] = useState(0);
  const [draw, setDraw] = useState(false);
  const [hover, setHover] = useState<number | null>(null);
  const choices = [
    ["1M", 21],
    ["3M", 63],
    ["6M", 126],
    ["All", 0],
  ] as const;
  const data = performance(rows.slice(-range), draw);
  const values = data.map((d) => d.value);
  const lo = Math.min(0, ...values),
    hi = Math.max(0, ...values);
  const step = Math.pow(10, Math.floor(Math.log10((hi - lo || 0.01) / 4)));
  const unit = [1, 2, 2.5, 5, 10].map((v) => v * step).find((v) => v >= (hi - lo) / 5) ?? step * 10;
  const low = Math.floor(lo / unit) * unit,
    high = Math.ceil(hi / unit) * unit || (lo ? 0 : unit * 4);
  const span = high - low;
  const ticks = Array.from({ length: Math.round(span / unit) + 1 }, (_, i) => low + i * unit);
  const x = (i: number) => (data.length === 1 ? 50 : (100 * i) / (data.length - 1));
  const y = (v: number) => (100 * (high - v)) / span;
  const line = values.map((v, i) => (i ? "L" : "M") + x(i) + " " + y(v)).join(" ");
  const index = Math.min(hover ?? data.length - 1, data.length - 1);
  const current = data[index];
  const color = draw ? "#ff967e" : "#52e4bc";
  const count = Math.min(data.length, 6);
  return (
    <section className="panel curve">
      <div className="row">
        <h2>Portfolio performance</h2>
        <div className="switch" aria-label="Trading periods">
          {choices.map(([name, n]) => (
            <button
              key={name}
              disabled={n >= rows.length}
              title={n ? "Last " + n + " return observations" : "Full selected period"}
              aria-pressed={range === n}
              onClick={() => {
                setRange(n);
                setHover(null);
              }}
            >
              {name}
            </button>
          ))}
        </div>
      </div>
      <div className="chartModes">
        {["Cumulative return", "Drawdown"].map((s, i) => (
          <button key={s} onClick={() => setDraw(Boolean(i))} aria-pressed={draw === Boolean(i)}>
            <span style={{ background: draw === Boolean(i) ? color : undefined }} />
            {s}
          </button>
        ))}
      </div>
      <div
        className="plot"
        tabIndex={0}
        role="slider"
        aria-label={draw ? "Drawdown by date" : "Return by date"}
        aria-valuemin={1}
        aria-valuemax={data.length}
        aria-valuenow={index + 1}
        aria-valuetext={date(current.date) + " " + pct(current.value)}
        onPointerMove={(e) => {
          const box = e.currentTarget.getBoundingClientRect();
          setHover(
            Math.round(
              Math.max(0, Math.min(1, (e.clientX - box.x) / box.width)) * (data.length - 1),
            ),
          );
        }}
        onPointerLeave={() => setHover(null)}
        onBlur={() => setHover(null)}
        onKeyDown={(e) => {
          if (e.key === "ArrowLeft") setHover(Math.max(index - 1, 0));
          if (e.key === "ArrowRight") setHover(Math.min(index + 1, data.length - 1));
          if (e.key === "Home") setHover(0);
          if (e.key === "End") setHover(data.length - 1);
          if (e.key === "Escape") setHover(null);
        }}
      >
        {ticks.map((v, i) => (
          <div key={i} className="gridline" style={{ top: y(v) + "%" }}>
            <span>{Number((v * 100).toPrecision(3))}%</span>
          </div>
        ))}
        <svg viewBox="0 0 100 100" preserveAspectRatio="none" aria-hidden="true">
          <defs>
            <linearGradient id="fade" x2="0%" y2="100%">
              <stop stopColor={color} stopOpacity=".26" />
              <stop offset="1" stopColor={color} stopOpacity=".008" />
            </linearGradient>
          </defs>
          {data.length > 1 && <path d={line + " L100 100 L0 100 Z"} fill="url(#fade)" />}
          <path
            d={line}
            vectorEffect="non-scaling-stroke"
            stroke={color}
            strokeWidth="2"
            strokeLinejoin="round"
            fill="none"
          />
        </svg>
        <span
          className="dot"
          style={{ background: color, left: x(index) + "%", top: y(current.value) + "%" }}
        />
        {hover !== null && (
          <>
            <div className="hair" style={{ left: x(index) + "%" }} />
            <output style={{ left: "clamp(66px," + x(index) + "%,100% - 66px)" }}>
              {date(current.date)}
              <b style={{ color }}>{pct(current.value)}</b>
            </output>
          </>
        )}
        <div className="xaxis">
          {Array.from({ length: count }, (_, i) => {
            const d = data[Math.round(((data.length - 1) * i) / Math.max(1, count - 1))];
            return <span key={i}>{date(d.date, false)}</span>;
          })}
        </div>
      </div>
    </section>
  );
}
