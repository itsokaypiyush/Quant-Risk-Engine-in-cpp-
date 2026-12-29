"use client";

import { useEffect, useRef, useState } from "react";
import {
  CalendarDays,
  ChevronDown,
  Database,
  Download,
  FlaskConical,
  LoaderCircle,
  LockKeyhole,
  LogOut,
  SlidersHorizontal,
  X,
} from "lucide-react";
import {
  date,
  pct,
  initial,
  market,
  setAccessToken,
  sourceLabel,
  shortRevision,
  revision,
  analyze,
  label,
  type Inputs,
  type Snapshot,
} from "./risk";
import Reports from "./PeriodReports";
import { exportMetrics } from "./reports";
import Editor from "./Editor";
import Backtest from "./Backtest";
import { Overview, Metrics } from "./Overview";

const tabs = ["Overview", "Risk metrics", "Backtesting", "Reports"];
export default function Workspace() {
  const [session, setSession] = useState<"preview" | "locked" | "active">(
    market ? "locked" : "preview",
  );
  const [invalid, setInvalid] = useState(false);
  function lock() {
    setAccessToken("");
    setSession("locked");
    setInvalid(false);
  }
  useEffect(() => {
    const reject = () => {
      setInvalid(session === "active");
      setSession("locked");
    };
    window.addEventListener("riskforge:locked", reject);
    return () => window.removeEventListener("riskforge:locked", reject);
  }, [session]);
  if (session !== "locked") return <Dashboard onLock={session === "active" ? lock : undefined} />;
  return (
    <main className="gate">
      <form
        method="post"
        className="panel"
        onSubmit={(e) => {
          e.preventDefault();
          const form = e.currentTarget;
          setAccessToken(String(new FormData(form).get("token")).trim());
          form.reset();
          setSession("active");
        }}
      >
        <div className="brand">
          <LockKeyhole size={22} /> RiskForge
        </div>
        <h1>Unlock workspace</h1>
        <p>
          Enter your personal staging token. Access lasts until you sign out or reload this page.
        </p>
        <label>
          Access token
          <input
            name="token"
            type="password"
            autoComplete="off"
            required
            maxLength={64}
            pattern="[a-f0-9]{64}"
            title="64 lowercase hexadecimal characters"
          />
        </label>
        {invalid && <p role="alert">Token rejected. Check your staging credentials.</p>}
        <button type="submit" className="primary submit">
          Unlock
        </button>
      </form>
    </main>
  );
}

function Dashboard({ onLock }: { onLock?: () => void }) {
  const [tab, setTab] = useState(0);
  const [snapshot, setSnapshot] = useState<Snapshot>();
  const [busy, setBusy] = useState(true);
  const [error, setError] = useState("");
  const [editing, setEditing] = useState(false);
  const [attempt, setAttempt] = useState<Inputs>(initial);
  const editor = useRef<HTMLDialogElement>(null);
  const details = useRef<HTMLDialogElement>(null);
  const controller = useRef<AbortController | null>(null);
  async function load(request: Inputs) {
    controller.current?.abort();
    const current = new AbortController();
    controller.current = current;
    setBusy(true);
    setError("");
    setAttempt(request);
    try {
      const next = await analyze(request, revision, current.signal);
      if (!current.signal.aborted) setSnapshot(next);
    } catch (e) {
      if (!current.signal.aborted) setError((e as Error).message);
    } finally {
      if (!current.signal.aborted) setBusy(false);
    }
  }
  useEffect(() => {
    void load(initial);
    return () => controller.current?.abort();
  }, []);
  function edit() {
    setEditing(true);
    editor.current?.showModal();
  }
  function changeTab(t: number) {
    setTab(t);
    window.scrollTo(0, 0);
  }
  const r = snapshot?.result,
    q = snapshot?.request;
  return (
    <>
      <header>
        <div className="shell head">
          <div className="brand">
            <svg width="32" height="32" viewBox="0 0 32 32" fill="currentColor" aria-hidden="true">
              <path d="M1 15h7v15H1zM12 6h7v19h-7zM23 10h7v10h-7zM23 0h7v7h-7z" />
            </svg>
            RiskForge
          </div>
          <nav>
            {tabs.map((name, i) => (
              <button
                key={name}
                aria-current={tab === i ? "page" : undefined}
                onClick={() => changeTab(i)}
              >
                {name}
              </button>
            ))}
          </nav>
          <div className="tools">
            {onLock && (
              <button className="outline" aria-label="Sign out" title="Sign out" onClick={onLock}>
                <LogOut size={16} />
              </button>
            )}
            <span className="badge">
              {market ? <Database size={14} /> : <FlaskConical size={14} />}
              {sourceLabel}
            </span>
            <button
              className="outline"
              disabled={!snapshot || busy}
              onClick={() => snapshot && exportMetrics(snapshot)}
              aria-label="Export current metrics CSV"
              title="Current period metrics"
            >
              <Download size={16} />
              <span>Export CSV</span>
            </button>
          </div>
        </div>
      </header>
      <main className="shell">
        <div className="title row">
          <div>
            <h1>{tab === 0 ? "Portfolio overview" : tabs[tab]}</h1>
            {r && q && (
              <button className="meta" onClick={() => details.current?.showModal()}>
                As of {date(r.as_of_date)} <span>·</span> {r.observations}{" "}
                {r.observations === 1 ? "observation" : "observations"} <span>·</span>
                <span className={r.dropped_dates.length ? "warn" : ""}>
                  {r.dropped_dates.length} dropped
                </span>
                <ChevronDown size={14} />
              </button>
            )}
          </div>
          <div className="controls">
            {q && (
              <button onClick={edit} className="outline">
                <CalendarDays size={16} />
                {date(q.start)} – {date(q.end)}
              </button>
            )}
            <button className="primary" onClick={edit}>
              <SlidersHorizontal size={16} />
              Edit portfolio
            </button>
          </div>
        </div>
        {busy && (
          <div role="status" className="notice">
            <LoaderCircle size={18} className="spin" />
            {snapshot ? "Updating analysis · showing previous results" : "Loading portfolio…"}
          </div>
        )}
        {error && (
          <div role="alert" className="notice">
            {error} {snapshot && "Showing previous results."}
            <button className="outline" onClick={() => load(attempt)}>
              Retry
            </button>
          </div>
        )}
        {snapshot && r && q && (
          <>
            {r.as_of_date !== q.end && (
              <div className="notice warn">
                Last retained session {date(r.as_of_date)} · requested through {date(q.end)}
              </div>
            )}
            {r.alerts.map((a) => (
              <div role="alert" key={a.metric} className="notice">
                {label(a.metric)} of {pct(a.value, 4)} exceeds the {pct(a.limit, 4)} limit on{" "}
                {date(a.date)}.
              </div>
            ))}
            {tab === 0 ? (
              <Overview
                key={JSON.stringify(q)}
                snapshot={snapshot}
                onMetrics={() => changeTab(1)}
              />
            ) : tab === 1 ? (
              <Metrics snapshot={snapshot} />
            ) : tab === 2 ? (
              <Backtest key={JSON.stringify(q)} snapshot={snapshot} />
            ) : (
              <Reports key={JSON.stringify([q, r.revision])} snapshot={snapshot} />
            )}
            <footer>
              <button onClick={() => details.current?.showModal()}>
                <Database size={14} /> {sourceLabel} · {shortRevision}
              </button>
              <span>Daily returns · {q.confidence * 100}% confidence</span>
            </footer>
          </>
        )}
      </main>
      <dialog ref={editor} aria-labelledby="edit-title" onClose={() => setEditing(false)}>
        {editing && (
          <Editor
            value={error || busy ? attempt : (q ?? initial)}
            close={() => editor.current?.close()}
            apply={(next) => {
              editor.current?.close();
              void load(next);
            }}
          />
        )}
      </dialog>
      <dialog ref={details} aria-labelledby="data-title">
        <div className="row">
          <h2 id="data-title">Data details</h2>
          <button onClick={() => details.current?.close()} aria-label="Close data details">
            <X size={18} />
          </button>
        </div>
        {r && q && (
          <>
            <p>
              {sourceLabel} · <span style={{ overflowWrap: "anywhere" }}>{r.revision}</span> ·{" "}
              {q.confidence * 100}% confidence
            </p>
            <p>
              Requested {date(q.start)} – {date(q.end)}. The last retained session is{" "}
              {date(r.as_of_date)}.
            </p>
            <p>
              {r.dropped_dates.length
                ? "Missing prices on " +
                  r.dropped_dates.map((d) => date(d)).join(", ") +
                  ". The next return spans the gap."
                : "No selected sessions were dropped for missing prices."}
            </p>
            <p>
              Weights rebalance each period.{" "}
              {market
                ? "INR · XNSE · Asia/Kolkata · Split and dividend adjusted closes. This is a fixed snapshot."
                : "The sample illustrates the model and contains no live market prices."}
            </p>
          </>
        )}
      </dialog>
    </>
  );
}
