export const assets = ["TECH", "BANK", "ENERGY", "INDEX"] as const;
export type Asset = (typeof assets)[number];
export const colors = { TECH: "#54e2bd", BANK: "#709efe", ENERGY: "#b39aff", INDEX: "#f8bb68" };
export const first = "2023-01-03",
  last = "2025-11-24";
export type Inputs = {
  weights: Partial<Record<Asset, number>>;
  start: string;
  end: string;
  confidence: number;
  limits?: { historical_var: number };
};
export const initial: Inputs = {
  weights: { TECH: 0.4, BANK: 0.25, ENERGY: 0.2, INDEX: 0.15 },
  start: "2024-11-25",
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

export async function post<T>(
  route: "analyses" | "backtests",
  body: object,
  signal: AbortSignal,
): Promise<T> {
  const response = await fetch("/api/v1/" + route, {
    method: "POST",
    headers: { "Content-Type": "application/json" },
    body: JSON.stringify(body),
    signal: AbortSignal.any([signal, AbortSignal.timeout(30000)]),
  }).catch(() => {
    throw new Error(
      "Cannot reach the local API. Check that riskforge_api is running on port 8080.",
    );
  });
  const data = await response.json().catch(() => null);
  if (!response.ok || !data)
    throw new Error(
      data?.error?.message ??
        "The local API did not respond. Start riskforge_api on port 8080 and retry.",
    );
  if (data.source !== "synthetic" || data.revision !== "sample-v1")
    throw new Error("Unexpected data source or revision.");
  return data;
}

export function exportMetrics({ result: r, request: q }: Snapshot) {
  const rows = [
    [
      "as_of_date",
      "metric",
      "scope",
      "value",
      "status",
      "note",
      "revision",
      "source",
      "start",
      "end",
      "confidence",
    ],
    ...r.metrics.map((m) => [
      r.as_of_date,
      m.name,
      m.scope,
      m.value ?? "",
      m.value === null ? "unavailable" : "ok",
      m.note,
      r.revision,
      r.source,
      q.start,
      q.end,
      q.confidence,
    ]),
  ];
  const csv = rows
    .map((row) => row.map((cell) => '"' + String(cell).replaceAll('"', '""') + '"').join(","))
    .join("\r\n");
  const link = document.createElement("a");
  link.href = URL.createObjectURL(new Blob([csv], { type: "text/csv" }));
  link.download = "riskforge-" + r.as_of_date + ".csv";
  link.click();
  setTimeout(() => URL.revokeObjectURL(link.href), 1000);
}
