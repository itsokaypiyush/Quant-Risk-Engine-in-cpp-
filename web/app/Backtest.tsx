import { useState, useRef, useEffect } from "react";
import { lossSeries, plotScale } from "./analytics";
import { Play, ChevronLeft, ChevronRight } from "lucide-react";
import { post, date, pct, type Snapshot, type Replay } from "./risk";

export default function Backtest({ snapshot }: { snapshot: Snapshot }) {
  const { request, result } = snapshot;
  const [model, setModel] = useState("historical");
  const [windowSize, setSize] = useState(String(Math.min(60, result.observations - 1)));
  const [run, setRun] = useState<Replay>();
  const [busy, setBusy] = useState(false);
  const [error, setError] = useState("");
  const controller = useRef<AbortController | null>(null);
  useEffect(() => () => controller.current?.abort(), []);
  const n = Number(windowSize);
  const over = ["hmm", "garch"].includes(model) && n * (result.observations - n) > 5000;
  const invalid = !Number.isInteger(n) || n < 2 || n >= result.observations || over;
  async function replay() {
    const current = new AbortController();
    controller.current = current;
    setBusy(true);
    setRun(undefined);
    setError("");
    try {
      const { start, end, weights, confidence } = request;
      const response = await post<Replay>(
        "backtests",
        { start, end, weights, confidence, revision: result.revision, model, window: n },
        current.signal,
      );
      if (!current.signal.aborted) setRun(response);
    } catch (e) {
      if (!current.signal.aborted) setError((e as Error).message);
    } finally {
      if (!current.signal.aborted) setBusy(false);
    }
  }
  return (
    <section className="panel">
      <h2>Rolling VaR backtest</h2>
      <p>
        Train on prior returns and compare each forecast with the next observed loss. The test uses
        the same portfolio and price revision.
      </p>
      {result.observations < 3 ? (
        <p role="alert">Select at least three complete returns to backtest.</p>
      ) : (
        <>
          <div className="backform">
            <label>
              Forecast model
              <select
                disabled={busy}
                value={model}
                onChange={(e) => {
                  setModel(e.target.value);
                  setRun(undefined);
                  setError("");
                }}
              >
                {["Historical", "Parametric", "EWMA", "GARCH", "HMM"].map((m) => (
                  <option key={m} value={m.toLowerCase()}>
                    {m}
                  </option>
                ))}
              </select>
            </label>
            <label>
              Training observations
              <input
                type="number"
                min="2"
                max={result.observations - 1}
                value={windowSize}
                disabled={busy}
                onChange={(e) => {
                  setSize(e.target.value);
                  setRun(undefined);
                  setError("");
                }}
              />
            </label>
            <button className="primary" disabled={invalid || busy} onClick={replay}>
              <Play size={15} />
              {busy ? "Running…" : "Run backtest"}
            </button>
          </div>
          {invalid && (
            <p role="alert">
              {over
                ? "This model exceeds the local fitting budget. Shorten the date range or adjust the window."
                : "Use a whole number between 2 and " + (result.observations - 1) + "."}
            </p>
          )}
          {error && <p role="alert">{error}</p>}
          {run && (
            <>
              <p role="status">
                <b>
                  {run.exceedances} {run.exceedances === 1 ? "exceedance" : "exceedances"} in{" "}
                  {run.forecasts.length} {run.forecasts.length === 1 ? "forecast" : "forecasts"}
                </b>{" "}
                · Kupiec LR {run.kupiec.likelihood_ratio.toFixed(3)} ·{" "}
                {run.kupiec.reject_at_five_percent ? "Reject" : "Do not reject"} coverage at 5%
              </p>
              <ForecastChart run={run} />
            </>
          )}
        </>
      )}
    </section>
  );
}
function ForecastChart({ run }: { run: Replay }) {
  const rows = lossSeries(run.forecasts);
  const breaches = rows.filter((r) => r.exceeded);
  const last = rows.length - 1;
  const [index, select] = useState(breaches[0]?.index ?? last);
  const [only, filter] = useState(false);
  const current = rows[index];
  const { ticks, x, y } = plotScale(
    rows.flatMap((r) => [r.loss, r.value_at_risk]),
    rows.length,
  );
  const line = (key: "loss" | "value_at_risk") =>
    rows.map((r, i) => (i ? "L" : "M") + x(i) + " " + y(r[key])).join(" ");
  const readout =
    date(current.date) +
    " · Loss " +
    pct(current.loss) +
    " · VaR " +
    pct(current.value_at_risk) +
    (current.exceeded ? " · Breach" : "");
  function inspect(e: React.PointerEvent<HTMLDivElement>) {
    const box = e.currentTarget.getBoundingClientRect();
    select(Math.round(Math.max(0, Math.min(1, (e.clientX - box.left) / box.width)) * last));
  }
  const jump = (forward: boolean) => {
    const choices = forward ? breaches : [...breaches].reverse();
    select(
      (choices.find((r) => (forward ? r.index > index : r.index < index)) ?? choices[0]).index,
    );
  };
  return (
    <>
      <div className="row plotHeader">
        <h2>Realized loss vs. forecast</h2>
        {breaches.length > 0 && (
          <div className="switch">
            <button aria-label="Previous breach" onClick={() => jump(false)}>
              <ChevronLeft size={16} />
            </button>
            <span>Jump to breach</span>
            <button aria-label="Next breach" onClick={() => jump(true)}>
              <ChevronRight size={16} />
            </button>
          </div>
        )}
      </div>
      <div className="readout">
        <b>{date(current.date)}</b>
        <span>
          <i style={{ background: "#709efe" }} />
          Loss <b>{pct(current.loss)}</b>
        </span>
        <span>
          <i style={{ background: "var(--mint)" }} />
          VaR <b>{pct(current.value_at_risk)}</b>
        </span>
        <span className="breach">
          <i style={{ background: "currentColor" }} />
          {current.exceeded ? "Breach on this date" : "Breaches"}
        </span>
      </div>
      <div
        className="plot forecast"
        tabIndex={0}
        role="slider"
        aria-label="Forecast by session"
        aria-valuemin={1}
        aria-valuemax={rows.length}
        aria-valuenow={index + 1}
        aria-valuetext={readout}
        onPointerMove={inspect}
        onPointerDown={inspect}
        onKeyDown={(e) => {
          const next: Record<string, number> = {
            Home: 0,
            End: last,
            ArrowLeft: index - 1,
            ArrowRight: index + 1,
            ArrowUp: index + 1,
            ArrowDown: index - 1,
          };
          if (Object.hasOwn(next, e.key)) {
            e.preventDefault();
            select(Math.max(0, Math.min(last, next[e.key])));
          }
        }}
      >
        {ticks.map((v, i) => (
          <div
            className="gridline"
            key={i}
            style={{ top: y(v) + "%", background: Math.abs(v) < 1e-12 ? "#516279" : undefined }}
          >
            <span>{Number((100 * v).toFixed(3))}%</span>
          </div>
        ))}
        <svg viewBox="0 0 100 100" preserveAspectRatio="none" aria-hidden="true">
          <path
            d={line("loss")}
            fill="none"
            stroke="#709efe"
            strokeWidth="1.5"
            vectorEffect="non-scaling-stroke"
          />
          <path
            d={line("value_at_risk")}
            fill="none"
            stroke="var(--mint)"
            strokeWidth="2"
            vectorEffect="non-scaling-stroke"
          />
        </svg>
        {breaches.map((r) => (
          <span
            key={r.date}
            className="dot breachPin"
            style={{ left: x(r.index) + "%", top: y(r.loss) + "%" }}
          />
        ))}
        <div className="hair" style={{ left: x(index) + "%" }} />
        {[current.loss, current.value_at_risk].map((v, i) => (
          <span
            key={i}
            className="dot"
            style={{
              left: x(index) + "%",
              top: y(v) + "%",
              background: i ? "var(--mint)" : current.exceeded ? "#ff8987" : "#709efe",
            }}
          />
        ))}
        <div className="xaxis">
          {Array.from(new Set([0, Math.round(last / 2), last])).map((i) => (
            <span key={i}>{date(rows[i].date, false)}</span>
          ))}
        </div>
      </div>
      <div className="row plotHeader">
        <h2>Sessions</h2>
        <div className="switch">
          <button aria-pressed={!only} onClick={() => filter(false)}>
            All ({rows.length})
          </button>
          <button aria-pressed={only} onClick={() => filter(true)}>
            Breaches ({breaches.length})
          </button>
        </div>
      </div>
      {only && !breaches.length ? (
        <p>No breaches in this run.</p>
      ) : (
        <div className="scroll">
          <table className="sessionTable">
            <thead>
              <tr>
                <th>Session</th>
                <th>
                  <span className="wide">Forecast </span>VaR
                </th>
                <th>
                  <span className="wide">Realized </span>Loss
                </th>
                <th>Breach</th>
              </tr>
            </thead>
            <tbody>
              {(only ? breaches : rows).map((f) => (
                <tr key={f.date} className={f.index === index ? "selectedSession" : ""}>
                  <td>
                    <button className="link" onClick={() => select(f.index)}>
                      {date(f.date)}
                    </button>
                  </td>
                  <td>{pct(f.value_at_risk)}</td>
                  <td>{pct(f.loss)}</td>
                  <td className={f.exceeded ? "warn" : ""}>{f.exceeded ? "Yes" : "No"}</td>
                </tr>
              ))}
            </tbody>
          </table>
        </div>
      )}
    </>
  );
}
