function profile(raw: string | undefined) {
  if (raw === undefined)
    return { source: "synthetic", revision: "sample-v1", first: "2023-01-03", last: "2025-11-24" };
  const p = JSON.parse(raw);
  const validDate = (s: unknown) =>
    typeof s === "string" &&
    /^\d{4}-\d{2}-\d{2}$/.test(s) &&
    new Date(s).toISOString().slice(0, 10) === s;
  if (
    !p ||
    !["synthetic", "market"].includes(p.source) ||
    typeof p.revision !== "string" ||
    !/^sqlite-[0-9a-f]{64}$/.test(p.revision) ||
    !validDate(p.first) ||
    !validDate(p.last) ||
    p.first > p.last
  )
    throw new Error("Invalid RiskForge staging snapshot");
  return p as { source: string; revision: string; first: string; last: string };
}
export const { first, last, source, revision } = profile(
  process.env.NEXT_PUBLIC_RISKFORGE_SNAPSHOT,
);
export const market = source === "market";
export const sourceLabel = market ? "Market snapshot" : "Synthetic data";
export const shortRevision = revision.length > 20 ? revision.slice(0, 15) + "…" : revision;
export const assets = market
  ? (["RELIANCE", "TCS", "HDFCBANK", "NIFTY50"] as const)
  : (["TECH", "BANK", "ENERGY", "INDEX"] as const);
export type Asset = (typeof assets)[number];
const palette = ["#54e2bd", "#709efe", "#b39aff", "#f8bb68"];
export const colors = Object.fromEntries(assets.map((s, i) => [s, palette[i]])) as Record<
  Asset,
  string
>;
const trailingYear = new Date(Date.parse(last) - 364 * 86400000).toISOString().slice(0, 10);
export const alertLabels = {
  historical_var: "Daily VaR",
  historical_cvar: "Daily CVaR",
  max_drawdown: "Maximum drawdown",
  high_vol_probability: "High-volatility probability",
} as const;
export type LimitName = keyof typeof alertLabels;
export const limitNames = Object.keys(alertLabels) as LimitName[];
export type Inputs = {
  weights: Partial<Record<Asset, number>>;
  start: string;
  end: string;
  confidence: number;
  limits?: Partial<Record<LimitName, number>>;
};
export const initial: Inputs = {
  weights: Object.fromEntries(assets.map((s, i) => [s, [0.4, 0.25, 0.2, 0.15][i]])),
  start: first > trailingYear ? first : trailingYear,
  end: last,
  confidence: 0.95,
};
export type Point = { date: string; value: number };
export type Metric = { name: string; scope: string; value: number | null; note: string };
export type Analysis = {
  source: string;
  revision: string;
  as_of_date: string;
  observations: number;
  dropped_dates: string[];
  returns: Point[];
  metrics: Metric[];
  alerts: { metric: string; limit: number; value: number; date: string }[];
};
export type Snapshot = { request: Inputs; result: Analysis };
export type Replay = {
  revision: string;
  exceedances: number;
  forecasts: { date: string; actual_return: number; value_at_risk: number; exceeded: boolean }[];
  kupiec: { likelihood_ratio: number; reject_at_five_percent: boolean };
};

export const pct = (n: number, digits = 2) => (100 * n).toFixed(digits) + "%";
export const date = (iso: string, year = true) =>
  new Date(iso + "T00:00:00Z").toLocaleDateString("en-US", {
    month: "short",
    day: "numeric",
    year: year ? "numeric" : undefined,
    timeZone: "UTC",
  });
export const label = (name: string) =>
  name
    .split("_")
    .map(
      (word) =>
        (
          ({
            var: "VaR",
            cvar: "CVaR",
            ewma: "EWMA",
            garch: "GARCH",
            evt: "EVT",
            vol: "volatility",
          }) as Record<string, string>
        )[word] ?? word,
    )
    .join(" ")
    .replace(/^./, (c) => c.toUpperCase());
export function show(m: Metric) {
  if (m.value === null) return "—";
  return ["sharpe", "sortino"].includes(m.name) ? m.value.toFixed(2) : pct(m.value);
}

// Client-only, in-memory credential. Never persist it or include it in snapshots.
let accessToken = "";
export function setAccessToken(token: string) {
  accessToken = token;
}

export async function post<T>(
  route: "analyses" | "backtests",
  body: object,
  signal: AbortSignal,
): Promise<T> {
  const token = accessToken;
  const response = await fetch("/api/v1/" + route, {
    method: "POST",
    redirect: "error",
    cache: "no-store",
    headers: {
      "Content-Type": "application/json",
      ...(token ? { Authorization: "Bearer " + token } : {}),
    },
    body: JSON.stringify(body),
    signal: AbortSignal.any([signal, AbortSignal.timeout(30000)]),
  }).catch(() => {
    throw new Error("Cannot reach the local API. Check that riskforge_api is running.");
  });
  const data = await response.json().catch(() => null);
  if (response.status === 401 && !signal.aborted && token === accessToken) {
    setAccessToken("");
    window.dispatchEvent(new Event("riskforge:locked"));
    throw new Error("Access token required.");
  }
  if (response.status === 429) throw new Error("Request limit reached. Try again in one minute.");
  if (data?.error?.code === "REVISION_EXPIRED")
    throw new Error("Snapshot expired. Reconfigure the dashboard for the current revision.");
  if (!response.ok || !data)
    throw new Error(
      data?.error?.message ??
        "The local API did not respond. Start riskforge_api on the configured port and retry.",
    );
  if (data.source !== source || data.revision !== revision)
    throw new Error("Unexpected data source or revision.");
  return data;
}

export async function analyze(
  request: Inputs,
  revision: string,
  signal: AbortSignal,
): Promise<Snapshot> {
  const result = await post<Analysis>(
    "analyses",
    { ...request, revision, config: { evt_threshold: 0.01 } },
    signal,
  );
  if (result.revision !== revision)
    throw new Error("Price revision changed. Refresh the portfolio.");
  if (!result.returns?.length)
    throw new Error("No complete observations. Choose a different date range.");
  return { request, result };
}
