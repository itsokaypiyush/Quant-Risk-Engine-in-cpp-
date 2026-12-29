import { useState, useRef, useEffect } from "react";
import { Play } from "lucide-react";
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
              <div className="scroll">
                <table>
                  <thead>
                    <tr>
                      <th>Session</th>
                      <th>Forecast VaR</th>
                      <th>Realized loss</th>
                      <th>Exceeded</th>
                    </tr>
                  </thead>
                  <tbody>
                    {run.forecasts.map((f) => (
                      <tr key={f.date}>
                        <td>{date(f.date)}</td>
                        <td>{pct(f.value_at_risk)}</td>
                        <td>{pct(-f.actual_return)}</td>
                        <td className={f.exceeded ? "warn" : ""}>{f.exceeded ? "Yes" : "No"}</td>
                      </tr>
                    ))}
                  </tbody>
                </table>
              </div>
            </>
          )}
        </>
      )}
    </section>
  );
}
