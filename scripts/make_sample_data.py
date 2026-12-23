"""Writes SYNTHETIC correlated daily prices (not real market data)."""
import datetime as dt
import numpy as np

rng = np.random.default_rng(42)
names = ["INDEX", "TECH", "BANK", "ENERGY"]
mu = np.array([0.10, 0.14, 0.11, 0.08]) / 252
vol = np.array([0.15, 0.28, 0.22, 0.25]) / np.sqrt(252)
corr = np.array([[1, .7, .75, .5], [.7, 1, .4, .25], [.75, .4, 1, .3], [.5, .25, .3, 1]])
chol = np.linalg.cholesky(corr)
price = np.array([1000.0, 500.0, 300.0, 200.0])
day, n = dt.date(2023, 1, 2), 0
with open("data/sample_prices.csv", "w") as f:
    f.write("date," + ",".join(names) + "\n")
    while n < 756:
        if day.weekday() < 5:  # weekdays only; holidays ignored
            if n:
                stress = 2.5 if 300 <= n < 360 else 1.0  # a turbulent regime for later modules
                z = chol @ rng.standard_normal(4)
                price = price * np.exp(mu - 0.5 * (vol * stress) ** 2 + vol * stress * z)
            cells = [f"{p:.2f}" for p in price]
            if n in (50, 420):
                cells[2] = ""  # deliberate gaps
            f.write(f"{day}," + ",".join(cells) + "\n")
            n += 1
        day += dt.timedelta(days=1)
