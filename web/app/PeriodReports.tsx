import { useEffect, useRef, useState } from "react";
import { Download, ArrowRight } from "lucide-react";
import { analyze, date, first, label, pct, show, type Snapshot, type Metric } from "./risk";
import { compare, exportMetrics, previousPeriod, limitState } from "./reports";

function change(m: Metric, n: number | null) {
  if (n === null) return "—";
  const ratio = m.name === "sharpe" || m.name === "sortino";
  const value = ratio ? n : 100 * n;
  return (value > 0 ? "+" : "") + value.toFixed(2) + (ratio ? "" : " pp");
}
function windowSummary(title: string, s: Snapshot) {
  const { request: q, result: r } = s;
  return (
    <div>
      <b>{title}</b>
      <strong>
        {date(q.start)} – {date(q.end)}
      </strong>
      <span>
        As of {date(r.as_of_date)} · {r.observations} observations
      </span>
      {r.dropped_dates.length > 0 && (
        <details className="warn">
          <summary>{r.dropped_dates.length} dropped</summary>
          {r.dropped_dates.map((d) => date(d)).join(", ")}
        </details>
      )}
    </div>
  );
}
export default function Reports({ snapshot }: { snapshot: Snapshot }) {
  const { request: q, result: r } = snapshot;
  const range = previousPeriod(q.start, q.end, first);
  const [start, setStart] = useState(range?.start ?? "");
  const [end, setEnd] = useState(range?.end ?? "");
  const [prior, setPrior] = useState<Snapshot>();
  const [busy, setBusy] = useState(false);
  const [error, setError] = useState("");
  const controller = useRef<AbortController | null>(null);
  useEffect(() => () => controller.current?.abort(), []);
  async function run() {
    const c = new AbortController();
    controller.current = c;
    setBusy(true);
    setError("");
    setPrior(undefined);
    try {
      const next = await analyze({ ...q, start, end }, r.revision, c.signal);
      if (!c.signal.aborted) setPrior(next);
    } catch (e) {
      if (!c.signal.aborted) setError((e as Error).message);
    } finally {
      if (!c.signal.aborted) setBusy(false);
    }
  }
  function reset() {
    setPrior(undefined);
    setError("");
  }
  const rows = compare(snapshot, prior);
  const limits = rows.filter(({ m }) => limitState(snapshot, m).state);
  return (
    <div className="reports">
      <section className="panel">
        <div className="row">
          <h2>Period comparison</h2>
          {prior && (
            <button className="outline" onClick={() => exportMetrics(snapshot, prior)}>
              <Download size={15} />
              Compare CSV
            </button>
          )}
        </div>
        <p>
          Use the same weights, {pct(q.confidence, 0)} confidence, limits and price revision (
          <span style={{ overflowWrap: "anywhere" }}>{r.revision}</span>) for both periods.
        </p>
        {range ? (
          <form
            className="backform"
            onSubmit={(e) => {
              e.preventDefault();
              void run();
            }}
          >
            <label>
              Previous start
              <input
                required
                type="date"
                min={first}
                max={end || range.end}
                value={start}
                disabled={busy}
                onChange={(e) => {
                  reset();
                  setStart(e.target.value);
                }}
              />
            </label>
            <label>
              Previous end
              <input
                required
                type="date"
                min={start || first}
                max={range.end}
                value={end}
                disabled={busy}
                onChange={(e) => {
                  reset();
                  setEnd(e.target.value);
                }}
              />
            </label>
            <button className="primary" disabled={busy}>
              {busy ? "Comparing…" : "Compare periods"}
              <ArrowRight size={16} />
            </button>
          </form>
        ) : (
          <p className="warn">
            No earlier prices are available. Move the portfolio start date forward to compare
            periods.
          </p>
        )}
        {error && <p role="alert">{error}</p>}
        <div className="periods" role="status">
          {windowSummary("Current", snapshot)}
          {prior && windowSummary("Previous", prior)}
        </div>
      </section>
      <section className="panel">
        <h2>Alert limits</h2>
        {limits.length === 0 ? (
          <p>Open Edit portfolio to set VaR, CVaR, drawdown or regime limits.</p>
        ) : (
          <div className="scroll">
            <table>
              <thead>
                <tr>
                  <th>Metric</th>
                  <th>Limit</th>
                  <th>Current</th>
                  {prior && <th>Previous</th>}
                </tr>
              </thead>
              <tbody>
                {limits.map(({ m, prior: p }) => {
                  const { limit } = limitState(snapshot, m);
                  return (
                    <tr key={m.name}>
                      <td>{label(m.name)}</td>
                      <td>{pct(Number(limit), 4)}</td>
                      {[snapshot, ...(prior ? [prior] : [])].map((s, i) => {
                        const metric = i ? p : m;
                        const state = metric ? limitState(s, metric).state : "Unavailable";
                        return (
                          <td key={i} className={state === "Within limit" ? "" : "warn"}>
                            {state}
                          </td>
                        );
                      })}
                    </tr>
                  );
                })}
              </tbody>
            </table>
          </div>
        )}
      </section>
      <section className="panel">
        <h2>{prior ? "Changes by metric" : "Current metrics"}</h2>
        <p>
          {prior
            ? "Change is current minus previous. Percentages use percentage points (pp). Ratios use absolute differences. "
            : ""}
          CSV files contain full-precision decimal values. The header export covers the current
          period.
        </p>
        <div className="scroll">
          <table>
            <thead>
              <tr>
                <th>Metric</th>
                <th>Current</th>
                {prior && (
                  <>
                    <th>Previous</th>
                    <th>Change</th>
                  </>
                )}
              </tr>
            </thead>
            <tbody>
              {rows.map(({ m, prior: p, delta }) => (
                <tr key={m.name + m.scope}>
                  <td>
                    {m.scope !== "PORTFOLIO" && m.scope + " · "}
                    {label(m.name)}
                  </td>
                  <td>
                    {show(m)}
                    {m.note && <small>{m.note}</small>}
                  </td>
                  {prior && (
                    <>
                      <td>
                        {p ? show(p) : "—"}
                        {p?.note && <small>{p.note}</small>}
                      </td>
                      <td>{change(m, delta)}</td>
                    </>
                  )}
                </tr>
              ))}
            </tbody>
          </table>
        </div>
      </section>
    </div>
  );
}
