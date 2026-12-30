"""Reads batch-mode CSVs and compares setups seed by seed.

The C++ side and this side only meet in the CSV files that `./build/batch` writes.

Why seed by seed: on the same seed every setup gets exactly the same orders (v1.3 step 1), so the
difference between two setups on one seed is the effect of the setting, and nothing else. Seeds
that are hard for everybody (a burst of orders at the far end) then cancel out, which makes the
comparison much sharper than comparing two averages.
"""

from __future__ import annotations

import warnings
from dataclasses import dataclass

import pandas as pd
from scipy import stats

# The columns that describe a setup. Two rows with the same values here and the same seed were
# the same run, except for whatever setting is being compared.
SETUP_COLUMNS = [
    "map",
    "strategy",
    "pathfinding",
    "battery",
    "breakdowns",
    "popular_shelves",
    "shelf_skew",  # empty when popular shelves are off: it doesn't apply then
    "variable_travel",
    "slow_step_percent",  # empty when variable travel times are off
    "forecasting",
    "batching",
    "max_orders_per_trip",  # empty when batching is off
    "robots",
    "orders_per_minute",
    "minutes",
    "plan_attempts",
]

# For each result column: is a bigger number better? Decides who "wins" a seed.
HIGHER_IS_BETTER = {
    "deliveries_per_minute": True,
    "delivered": True,
    "mean_wait_s": False,
    "max_wait_s": False,
    "mean_pickup_wait_s": False,
    "orders_per_trip": True,
    "oldest_open_s": False,
    "longest_gap_s": False,
    "frozen": False,
    "ms_per_tick": False,
}

# Readable names for charts and tables.
LABELS = {
    "deliveries_per_minute": "Deliveries per minute",
    "delivered": "Orders delivered",
    "mean_wait_s": "Mean order-to-delivery time (s)",
    "mean_pickup_wait_s": "Mean wait until pick-up (s)",
    "orders_per_trip": "Orders per trip",
    "max_wait_s": "Longest order-to-delivery time (s)",
    "oldest_open_s": "Oldest open order at the end (s)",
    "longest_gap_s": "Longest time without a delivery (s)",
    "frozen": "Share of runs that froze",
    "ms_per_tick": "Computing time per tick (ms)",
}


def load(*paths: str) -> pd.DataFrame:
    """All rows of one or more batch CSVs. Runs that failed (error column filled) are left out,
    with a warning, because their numbers are all zero."""
    frame = pd.concat([pd.read_csv(p, keep_default_na=False) for p in paths], ignore_index=True)
    failed = frame["error"].astype(str) != ""
    if failed.any():
        warnings.warn(f"{failed.sum()} failed runs left out, e.g.: {frame.loc[failed, 'error'].iloc[0]}")
    frame = frame.loc[~failed].reset_index(drop=True)
    # CSVs from before a setting existed have no column for it: it was off.
    for column, value in {
        "popular_shelves": "off",
        "shelf_skew": "",
        "variable_travel": "off",
        "slow_step_percent": "",
        "forecasting": "off",
        "batching": "off",
        "max_orders_per_trip": "",
    }.items():
        if column not in frame:
            frame[column] = value
    return frame


def paired_differences(frame: pd.DataFrame, vary: str, a: str, b: str, metric: str) -> pd.DataFrame:
    """One row per seed and setup: `metric` with `vary` = a, with `vary` = b, and a - b.

    For example vary="strategy", a="global", b="nearest": every seed that ran both strategies with
    otherwise equal settings gives one difference. Seeds where only one of them ran are skipped.
    """
    columns = [c for c in SETUP_COLUMNS if c != vary and c in frame] + ["seed"]
    left = frame.loc[frame[vary].astype(str) == str(a), columns + [metric]]
    right = frame.loc[frame[vary].astype(str) == str(b), columns + [metric]]
    if left.empty or right.empty:
        raise ValueError(f"no runs with {vary} = {a!r} and {b!r} to compare")
    # A setting that doesn't apply on one side (empty, like the skew with popular shelves off) is
    # not matched on: popular shelves off pairs with every skew that was run with them on.
    empty = lambda side, c: (side[c].astype(str) == "").all()
    keys = [c for c in columns if not (empty(left, c) or empty(right, c))]
    for c in columns:
        if c not in keys:
            # Keep the side that has a value, so results can still be grouped by it.
            if empty(left, c):
                left = left.drop(columns=c)
            else:
                right = right.drop(columns=c)
    pairs = left.merge(right, on=keys, suffixes=("_a", "_b"))
    if pairs.duplicated(subset=[c for c in columns if c in pairs]).any():
        raise ValueError("some runs appear twice in the CSVs; can't pair them")
    pairs["difference"] = pairs[f"{metric}_a"] - pairs[f"{metric}_b"]
    return pairs


@dataclass
class PairedResult:
    """What a paired comparison comes down to, for one group of settings."""

    seeds: int
    a_wins: float      # share of seeds where a did better
    ties: float        # share of seeds with exactly the same number
    mean_a: float
    mean_b: float
    mean_difference: float  # a - b
    low: float         # 95% confidence interval of the mean difference
    high: float

    def significant(self) -> bool:
        """The interval doesn't contain 0: the difference is very unlikely to be luck."""
        return self.low > 0 or self.high < 0


def summarize_pairs(differences: pd.Series, a_values: pd.Series, b_values: pd.Series,
                    higher_is_better: bool, confidence: float = 0.95) -> PairedResult:
    """Wins, mean difference and its confidence interval, from per-seed differences.

    The interval uses Student's t: mean +- t * (standard deviation / sqrt(seeds)). With few seeds
    t is bigger than 1.96, so the interval is honest about how little 10 seeds can tell.
    """
    n = len(differences)
    mean = float(differences.mean())
    better = differences > 0 if higher_is_better else differences < 0
    if n > 1 and differences.std(ddof=1) > 0:
        sem = differences.std(ddof=1) / n**0.5
        low, high = stats.t.interval(confidence, df=n - 1, loc=mean, scale=sem)
    else:
        low = high = mean  # every seed gave the same difference (or there is only one)
    return PairedResult(
        seeds=n,
        a_wins=float(better.mean()),
        ties=float((differences == 0).mean()),
        mean_a=float(a_values.mean()),
        mean_b=float(b_values.mean()),
        mean_difference=mean,
        low=float(low),
        high=float(high),
    )


def compare(frame: pd.DataFrame, vary: str, a: str, b: str, metric: str) -> pd.DataFrame:
    """A paired comparison for every group of other settings (e.g. each order rate), as a table."""
    pairs = paired_differences(frame, vary, a, b, metric)
    group_keys = [c for c in SETUP_COLUMNS if c != vary and c in pairs and pairs[c].nunique() > 1]
    higher = HIGHER_IS_BETTER.get(metric, True)
    rows = []
    groups = pairs.groupby(group_keys) if group_keys else [((), pairs)]
    for key, group in groups:
        result = summarize_pairs(group["difference"], group[f"{metric}_a"], group[f"{metric}_b"], higher)
        key = key if isinstance(key, tuple) else (key,)
        rows.append({**dict(zip(group_keys, key)), **result.__dict__, "significant": result.significant()})
    return pd.DataFrame(rows)


def spread(frame: pd.DataFrame, metric: str, by: list[str]) -> pd.DataFrame:
    """Mean, standard deviation and run count of `metric` for each combination of `by`."""
    return (frame.groupby(by)[metric]
            .agg(mean="mean", std="std", runs="count")
            .reset_index())
