"""Make an isolated SQLite handoff using the checked-in synthetic fixture."""
import csv
import json
from pathlib import Path
import sqlite3
import sys


def create(folder):
    folder.mkdir(parents=True, exist_ok=False)
    with (Path(__file__).resolve().parents[1] / "data/sample_prices.csv").open() as file:
        rows = list(csv.DictReader(file))
    db = sqlite3.connect(folder / "sample.db")
    try:
        with db:
            db.execute("CREATE TABLE prices (date TEXT, symbol TEXT, close REAL NOT NULL, "
                       "PRIMARY KEY (date, symbol))")
            db.executemany("INSERT INTO prices VALUES (?,?,?)",
                           [(row["date"], symbol, float(value)) for row in rows
                            for symbol, value in row.items() if symbol != "date" and value])
    finally:
        db.close()
    manifest = dict(source="synthetic", currency="XXX", calendar="sample-weekdays",
                    basis="synthetic", timezone="UTC", sessions=[row["date"] for row in rows])
    (folder / "sessions.json").write_text(json.dumps(manifest), encoding="utf-8")
    return manifest


if __name__ == "__main__":
    create(Path(sys.argv[1]))
