import { useState } from "react";
import { ArrowRight, X } from "lucide-react";
import { assets, alertLabels, limitNames, colors, date, first, last, type Inputs } from "./risk";

export default function Editor({
  value,
  apply,
  close,
}: {
  value: Inputs;
  apply: (next: Inputs) => void;
  close: () => void;
}) {
  const [start, setStart] = useState(value.start);
  const [end, setEnd] = useState(value.end);
  const [confidence, setConfidence] = useState(value.confidence);
  const [limits, setLimits] = useState(() =>
    Object.fromEntries(
      limitNames.map((name) => {
        const v = value.limits?.[name];
        return [name, v === undefined ? "" : String(Number((v * 100).toFixed(10)))];
      }),
    ),
  );
  const [amounts, setAmounts] = useState(
    assets.map((s) => String(Number(((value.weights[s] ?? 0) * 100).toFixed(10)))),
  );
  const total = amounts.reduce((sum, x) => sum + Number(x), 0);
  const invalid =
    Math.abs(total - 100) > 1e-10
      ? "Weights must add up to 100%."
      : !start || !end || start > end || start < first || end > last
        ? "Choose dates within the snapshot, in chronological order."
        : "";
  return (
    <form
      onSubmit={(e) => {
        e.preventDefault();
        if (!invalid)
          apply({
            start,
            end,
            confidence,
            limits: Object.fromEntries(
              limitNames
                .filter((name) => limits[name] !== "")
                .map((name) => [name, Number(limits[name]) / 100]),
            ),
            weights: Object.fromEntries(
              assets.flatMap((s, i) => (Number(amounts[i]) ? [[s, Number(amounts[i]) / 100]] : [])),
            ),
          });
      }}
    >
      <div className="row">
        <h2 id="edit-title">Edit portfolio</h2>
        <button type="button" aria-label="Close editor" onClick={close}>
          <X size={18} />
        </button>
      </div>
      <p>Set an asset to zero to exclude it. Negative weights represent short positions.</p>
      <div className="row">
        <b>Allocation</b>
        <button
          className="link"
          type="button"
          onClick={() => setAmounts(assets.map(() => String(100 / assets.length)))}
        >
          Equal weights
        </button>
      </div>
      {assets.map((s, i) => (
        <label className="weight row" key={s}>
          <span>
            <i style={{ background: colors[s] }} />
            {s}
          </span>
          <span>
            <input
              type="number"
              step="any"
              required
              value={amounts[i]}
              onChange={(e) => setAmounts(amounts.map((x, j) => (i === j ? e.target.value : x)))}
            />
            %
          </span>
        </label>
      ))}
      <div className="row total">
        <b>Total weight</b>
        <strong>{Number(total.toFixed(8))}%</strong>
      </div>
      <div className="dates">
        <label>
          Start date
          <input
            required
            type="date"
            min={first}
            max={last}
            value={start}
            onChange={(e) => setStart(e.target.value)}
          />
        </label>
        <label>
          End date
          <input
            required
            type="date"
            min={first}
            max={last}
            value={end}
            onChange={(e) => setEnd(e.target.value)}
          />
        </label>
      </div>
      <p>
        Available dates {date(first)} – {date(last)}
      </p>
      <label className="row">
        Confidence level
        <select value={confidence} onChange={(e) => setConfidence(Number(e.target.value))}>
          {[0.9, 0.95, 0.99].map((v) => (
            <option key={v} value={v}>
              {v * 100}%
            </option>
          ))}
        </select>
      </label>
      <details className="limits" open={Object.keys(value.limits ?? {}).length > 0}>
        <summary>Alert limits (%)</summary>
        <p>Leave blank to disable. Only values strictly above a limit trigger alerts.</p>
        {limitNames.map((name) => (
          <label className="row limit" key={name}>
            {alertLabels[name]}
            <input
              type="number"
              placeholder="Off"
              step="any"
              min="0"
              max={name === "max_drawdown" || name === "high_vol_probability" ? 100 : undefined}
              value={limits[name]}
              onChange={(e) => setLimits({ ...limits, [name]: e.target.value })}
            />
          </label>
        ))}
      </details>
      {invalid && <p role="alert">{invalid}</p>}
      <button className="primary submit" disabled={!!invalid}>
        Run analysis <ArrowRight size={16} />
      </button>
    </form>
  );
}
