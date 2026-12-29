import { useState } from "react";
import {
  ArrowRight,
  ArrowUpRight,
  Activity,
  ChartNoAxesCombined,
  ShieldAlert,
  TrendingDown,
} from "lucide-react";
import { performance, signedScale } from "./analytics";
import Diagnostics from "./Diagnostics";
import Chart from "./Chart";
import { assets, colors, label, pct, show, type Snapshot } from "./risk";

export function Overview({ snapshot, onMetrics }: { snapshot: Snapshot; onMetrics: () => void }) {
  const { request: q, result: r } = snapshot;
  const get = (name: string, scope = "PORTFOLIO") =>
    r.metrics.find((m) => m.name === name && m.scope === scope)!;
  const active = assets.filter((s) => q.weights[s] !== undefined);
  const [focus, setFocus] = useState<string | null>(null);
  const change = performance(r.returns).at(-1)!.value;
  const gross = get("gross_exposure").value!;
  const shorts = active.some((s) => q.weights[s]! < 0);
  const confidence = q.confidence * 100 + "% confidence";
  const down = get("max_drawdown");
  const stats = [
    {
      title: "Total return",
      value: (change > 0 ? "+" : "") + pct(change),
      icon: ChartNoAxesCombined,
      color: change < 0 ? "#ff8987" : colors[assets[0]],
      caption: "Selected period",
    },
    {
      title: "Value at risk",
      value: show(get("historical_var")),
      icon: ShieldAlert,
      color: colors[assets[1]],
      caption: "Historical VaR · " + confidence,
    },
    {
      title: "Expected shortfall",
      value: show(get("historical_cvar")),
      icon: Activity,
      color: colors[assets[2]],
      caption: "Historical CVaR · " + confidence,
    },
    {
      title: "Max drawdown",
      value: show(down),
      icon: TrendingDown,
      color: "#ff8987",
      caption: down.note || "Peak-to-trough loss",
    },
  ];
  let offset = 0;
  const vol = get("volatility").value;
  const shares = active.map((s) => {
    const v = get("risk_contribution", s).value;
    return v !== null && vol ? v / vol : null;
  });
  const position = signedScale(shares, 1);
  const regime = get("high_vol_probability");
  return (
    <>
      <div className="stats">
        {stats.map(({ title, value, icon: Icon, color, caption }) => (
          <section key={title} className="panel stat">
            <div className="row">
              {title}
              <Icon size={19} color={color} />
            </div>
            <strong style={{ color: title === "Total return" ? color : undefined }}>{value}</strong>
            <small>{caption}</small>
          </section>
        ))}
      </div>
      <div className="mainGrid">
        <Chart rows={r.returns} />
        <section className="panel allocation">
          <div className="row">
            <h2>Asset allocation</h2>
            <small>{shorts ? "Gross exposure" : "By weight"}</small>
          </div>
          <div className="ring">
            <svg
              viewBox="0 0 120 120"
              aria-label="Portfolio allocation by absolute weight"
              role="img"
            >
              {active.map((s) => {
                const portion = (Math.abs(q.weights[s]!) / gross) * 100;
                const gap = active.length === 1 ? 0 : Math.min(0.7, portion * 0.12);
                const start = offset;
                offset += portion;
                return (
                  <circle
                    key={s}
                    cx="60"
                    cy="60"
                    r="51"
                    fill="none"
                    strokeWidth="12"
                    pathLength="100"
                    stroke={colors[s]}
                    strokeDasharray={portion - gap + " " + (100 - portion + gap)}
                    strokeDashoffset={-start}
                    opacity={focus && focus !== s ? 0.35 : 1}
                    onPointerEnter={() => setFocus(s)}
                    onPointerLeave={() => setFocus(null)}
                  />
                );
              })}
            </svg>
            <div>
              <strong>
                {focus ? pct(q.weights[focus as keyof typeof colors]!, 1) : active.length}
              </strong>
              <small>{focus ?? (active.length === 1 ? "Asset" : "Assets")}</small>
            </div>
          </div>
          <div className="legend">
            {active.map((s) => (
              <span
                key={s}
                onPointerEnter={() => setFocus(s)}
                onPointerLeave={() => setFocus(null)}
              >
                <i style={{ background: colors[s] }} />
                {s}
                <b>{pct(q.weights[s]!, 1)}</b>
              </span>
            ))}
          </div>
        </section>
        <section className="panel holdings">
          <div className="row">
            <h2>Risk contributions</h2>
            <button className="link" onClick={onMetrics}>
              All metrics <ArrowRight size={14} />
            </button>
          </div>
          <div className="scroll">
            <table>
              <thead>
                <tr>
                  <th>Asset</th>
                  <th>Weight</th>
                  <th>
                    <span className="wide">Daily contribution</span>
                    <span className="narrow">Daily risk</span>
                  </th>
                  <th>
                    <span className="wide">Share of risk</span>
                    <span className="narrow">Share</span>
                  </th>
                </tr>
              </thead>
              <tbody>
                {active.map((s, i) => {
                  const m = get("risk_contribution", s);
                  const share = shares[i];
                  return (
                    <tr key={s}>
                      <td>
                        <i style={{ background: colors[s] }} />
                        {s}
                      </td>
                      <td>{pct(q.weights[s]!, 1)}</td>
                      <td title={m.note}>{m.value === null ? "—" : pct(m.value, 3)}</td>
                      <td>
                        <span className="bar">
                          <span
                            style={{
                              background: colors[s],
                              ...position(share ?? 0),
                            }}
                          />
                        </span>
                        {share === null ? "—" : pct(share, 1)}
                      </td>
                    </tr>
                  );
                })}
              </tbody>
            </table>
          </div>
        </section>
        <section className="panel signals">
          <div className="row">
            <h2>Risk signals</h2>
            <button className="link" aria-label="Show risk signal metrics" onClick={onMetrics}>
              <ArrowUpRight size={18} />
            </button>
          </div>
          <div className="row">
            <span>High-volatility probability</span>
            <b>{show(regime)}</b>
          </div>
          {regime.value === null ? (
            <p>{regime.note}</p>
          ) : (
            <div className="bar">
              <span style={{ width: pct(regime.value) }} />
            </div>
          )}
          <div className="row">
            <span>Daily volatility</span>
            <b>{show(get("volatility"))}</b>
          </div>
          <div className="row">
            <span>Sharpe ratio</span>
            <b>{show(get("sharpe"))}</b>
          </div>
          <div className="row">
            <span>Sortino ratio</span>
            <b>{show(get("sortino"))}</b>
          </div>
        </section>
      </div>
    </>
  );
}

export function Metrics({ snapshot }: { snapshot: Snapshot }) {
  return (
    <>
      <Diagnostics snapshot={snapshot} />
      <section className="panel">
        <h2>Metric details</h2>
        <p>
          Returns, losses and volatility are per observation unless labeled otherwise. Ratios are
          annualized. EVT uses a 1% loss threshold.
        </p>
        <div className="scroll">
          <table>
            <thead>
              <tr>
                <th>Metric</th>
                <th>Scope</th>
                <th>Value</th>
                <th>Availability</th>
              </tr>
            </thead>
            <tbody>
              {snapshot.result.metrics.map((m) => (
                <tr key={m.name + m.scope}>
                  <td>{label(m.name)}</td>
                  <td>{m.scope}</td>
                  <td>{show(m)}</td>
                  <td className={m.note ? "warn" : ""}>{m.note || "Available"}</td>
                </tr>
              ))}
            </tbody>
          </table>
        </div>
      </section>
    </>
  );
}
