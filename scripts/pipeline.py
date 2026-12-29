"""Price pipeline: extract -> raw files -> validate -> SQLite -> engine CSV.

Usage (from the repo root): python scripts/pipeline.py
"""
import datetime as dt
import sqlite3
from pathlib import Path

import pandas as pd

TICKERS = {"^NSEI": "NIFTY50", "RELIANCE.NS": "RELIANCE",
           "TCS.NS": "TCS", "HDFCBANK.NS": "HDFCBANK"}
RAW_DIR = Path("data/raw")
DB_PATH = Path("data/market.db")
OUT_CSV = Path("data/real_prices.csv")


def extract():
    """Download adjusted closes and keep an untouched copy of each run."""
    import yfinance as yf
    data = yf.download(list(TICKERS), period="5y", auto_adjust=True, threads=False)
    if data.empty:
        raise RuntimeError("download returned no data")
    wide = data["Close"].rename(columns=TICKERS)
    RAW_DIR.mkdir(parents=True, exist_ok=True)
    stamp = dt.datetime.now().strftime("%Y%m%d_%H%M%S")
    wide.to_csv(RAW_DIR / f"prices_{stamp}.csv", index_label="date")
    return wide


def transform(wide):
    """Wide table -> long rows (date, symbol, close), dropping bad values."""
    long = wide.rename_axis("date").reset_index().melt(
        id_vars="date", var_name="symbol", value_name="close")
    long["date"] = pd.to_datetime(long["date"]).dt.strftime("%Y-%m-%d")
    bad = long["close"].isna() | (long["close"] <= 0)
    print(f"rejected rows (missing or non-positive): {bad.sum()}")
    clean = long[~bad].drop_duplicates(["date", "symbol"], keep="last")
    clean = clean.sort_values(["symbol", "date"])
    jumps = clean[clean.groupby("symbol")["close"].pct_change().abs() > 0.2]
    if not jumps.empty:
        print("WARNING: moves above 20%, check these:\n", jumps.to_string(index=False))
    return clean


def load(clean, db_path=DB_PATH):
    """Replace each downloaded symbol's history, in one transaction.

    Adjusted prices are restated after dividends and splits, so mixing rows
    from different downloads would create false returns.
    """
    db_path.parent.mkdir(parents=True, exist_ok=True)
    con = sqlite3.connect(db_path)
    with con:
        con.execute("CREATE TABLE IF NOT EXISTS prices (date TEXT, symbol TEXT, "
                    "close REAL NOT NULL, PRIMARY KEY (date, symbol))")
        con.executemany("DELETE FROM prices WHERE symbol = ?",
                        [(s,) for s in clean["symbol"].unique()])
        con.executemany("INSERT INTO prices VALUES (?, ?, ?)",
                        clean[["date", "symbol", "close"]].itertuples(index=False, name=None))
    con.close()


def export(db_path=DB_PATH, out=OUT_CSV):
    """Write date,SYM1,SYM2,... for the C++ engine."""
    con = sqlite3.connect(db_path)
    long = pd.read_sql("SELECT * FROM prices", con)
    con.close()
    wide = long.pivot(index="date", columns="symbol", values="close").sort_index()
    wide = wide[[s for s in TICKERS.values() if s in wide.columns]]
    wide.to_csv(out, float_format="%.4f")
    print(f"wrote {len(wide)} dates to {out}; gaps:\n{wide.isna().sum().to_string()}")


def main():
    wide = extract()
    missing = [s for s in TICKERS.values() if s not in wide or wide[s].isna().all()]
    if missing:
        raise RuntimeError(f"no data for {missing}; nothing was changed")
    load(transform(wide))
    export()


if __name__ == "__main__":
    main()