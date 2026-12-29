import { useState } from "react";
import { drawdownPeriod, signedScale } from "./analytics";
import { colors, date, pct, show, type Snapshot } from "./risk";

export default function Diagnostics({ snapshot: { request, result } }: { snapshot: Snapshot }) {
  const [tail, setTail] = useState(false);
  const metric = (name: string) =>
    result.metrics.find((m) => m.name === name && m.scope === "PORTFOLIO")!;
  const models = [
    ["historical", "Historical"],
    ["parametric", "Parametric"],
    ["monte_carlo", "Monte Carlo"],
    ["evt", "EVT"],
  ].map(([id, title]) => ({ title, m: metric(id + (tail ? "_cvar" : "_var")) }));
  const position = signedScale(models.map(({ m }) => m.value));
  const low = metric("low_vol_probability"),
    high = metric("high_vol_probability");
  const draw = metric("max_drawdown");
  const period = draw.value === null ? null : drawdownPeriod(result.returns);
  return (
    <div className="diagnostics">
      <section className="panel">
        <div className="row">
          <h2>Loss estimates</h2>
          <div className="switch">
            {["VaR", "CVaR"].map((s, i) => (
              <button key={s} aria-pressed={tail === !!i} onClick={() => setTail(!!i)}>
                {s}
              </button>
            ))}
          </div>
        </div>
        <p>One session · {pct(request.confidence, 1)} confidence</p>
        {models.map(({ title, m }, i) => (
          <div className="estimate" key={title}>
            <div className="row">
              {title}
              <b>{show(m)}</b>
            </div>
            {m.value === null ? (
              <small className="warn">{m.note}</small>
            ) : (
              <div className="bar">
                <span style={{ ...position(m.value), background: Object.values(colors)[i] }} />
              </div>
            )}
          </div>
        ))}
      </section>
      <section className="panel">
        <h2>Volatility regime</h2>
        <p>Filtered HMM probabilities · {date(result.as_of_date)}</p>
        <div className="row regime">
          <span>
            Low <b>{show(low)}</b>
          </span>
          <span>
            High <b>{show(high)}</b>
          </span>
        </div>
        {low.value === null || high.value === null ? (
          <p className="warn">{low.note || high.note}</p>
        ) : (
          <div className="bar split">
            <span style={{ width: pct(low.value) }} />
          </div>
        )}
        {["Sample volatility", "EWMA forecast", "GARCH forecast"].map((s, i) => {
          const m = metric(["volatility", "ewma_volatility", "garch_volatility"][i]);
          return (
            <div className="volRow" key={s}>
              <div className="row">
                {s}
                <b>{show(m)}</b>
              </div>
              {m.value === null && <small className="warn">{m.note}</small>}
            </div>
          );
        })}
      </section>
      <section className="panel episode">
        <div>
          <h2>Maximum drawdown</h2>
          <strong>{show(draw)}</strong>
        </div>
        {period ? (
          <>
            <div>
              Peak<b>{period.peak ? date(period.peak) : "Initial wealth"}</b>
            </div>
            <div>
              Trough<b>{date(period.trough)}</b>
            </div>
            <div>
              Recovery<b>{period.recovery ? date(period.recovery) : "Not yet recovered"}</b>
            </div>
          </>
        ) : (
          <p>{draw.note || "No drawdown in this period."}</p>
        )}
      </section>
    </div>
  );
}
