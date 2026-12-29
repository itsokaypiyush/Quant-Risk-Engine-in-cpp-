import type { Metric, Snapshot, LimitName } from "./risk";

export function previousPeriod(start: string, end: string, first: string) {
  const day = 86400000;
  const before = Date.parse(start) - day;
  if (before < Date.parse(first)) return null;
  const iso = (n: number) => new Date(n).toISOString().slice(0, 10);
  return {
    start: iso(Math.max(Date.parse(first), before - (Date.parse(end) - Date.parse(start)))),
    end: iso(before),
  };
}

export function compare(current: Snapshot, previous?: Snapshot) {
  return current.result.metrics.map((m) => {
    const prior = previous?.result.metrics.find((p) => p.name === m.name && p.scope === m.scope);
    const delta = prior?.value == null || m.value === null ? null : m.value - prior.value;
    return { m, prior, delta };
  });
}
export function limitState(s: Snapshot, m: Metric) {
  const limit = m.scope === "PORTFOLIO" ? s.request.limits?.[m.name as LimitName] : undefined;
  if (limit === undefined) return { limit: "", state: "" };
  const breached = s.result.alerts.some((a) => a.metric === m.name);
  return {
    limit,
    state: m.value === null ? "Unavailable" : breached ? "Exceeded" : "Within limit",
  };
}

export function reportCsv(current: Snapshot, previous?: Snapshot) {
  const rows: (number | string)[][] = [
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
      "observations",
      "dropped_dates",
      "limit",
      "alert_status",
      "period",
      "current_minus_previous",
    ],
  ];
  function append(s: Snapshot, period: string, other?: Snapshot) {
    const { request: q, result: r } = s;
    for (const { m, delta } of compare(s, other)) {
      const { limit, state } = limitState(s, m);
      rows.push([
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
        r.observations,
        r.dropped_dates.join("|"),
        limit,
        state,
        period,
        delta ?? "",
      ]);
    }
  }
  append(current, "current", previous);
  if (previous) append(previous, "previous");
  return rows
    .map((row) => row.map((cell) => '"' + String(cell).replaceAll('"', '""') + '"').join(","))
    .join("\r\n");
}

export function exportMetrics(current: Snapshot, previous?: Snapshot) {
  const link = document.createElement("a");
  link.href = URL.createObjectURL(
    new Blob([reportCsv(current, previous)], { type: "text/csv;charset=utf-8" }),
  );
  link.download =
    "riskforge-" + (previous ? "comparison-" : "metrics-") + current.result.as_of_date + ".csv";
  link.click();
  setTimeout(() => URL.revokeObjectURL(link.href), 1000);
}
