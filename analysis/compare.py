"""Paired comparison of two setups, seed by seed (v1.3 step 3).

    .venv/bin/python analysis/compare.py results/demo.csv --vary strategy --a global --b nearest
    .venv/bin/python analysis/compare.py results/demo.csv --vary pathfinding --a cooperative --b plain \
        --metric mean_wait_s --chart docs/results/pathfinding-wait.png

Prints, for each group of other settings: seeds compared, how often A did better, the mean
difference A - B with its 95% confidence interval, and whether that interval excludes 0. With
--chart it also saves a histogram of the per-seed differences.
"""

from __future__ import annotations

import argparse
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))  # so fleetstats is found from anywhere

import fleetstats as fs  # noqa: E402


def short(column: str, value) -> str:
    """A short title piece: "90/min" rather than "orders_per_minute 90.0"."""
    if column == "orders_per_minute":
        return f"{value:g}/min"
    if column == "robots":
        return f"{value} robots"
    if column in ("battery", "breakdowns"):
        return f"{column} {value}"
    return str(value)


def histogram(pairs, metric: str, a: str, b: str, path: str) -> None:
    import matplotlib
    matplotlib.use("Agg")  # no window: draw straight to a file
    import matplotlib.pyplot as plt

    group_keys = [c for c in fs.SETUP_COLUMNS if c in pairs and pairs[c].nunique() > 1]
    groups = list(pairs.groupby(group_keys)) if group_keys else [((), pairs)]
    columns = min(3, len(groups))
    rows = (len(groups) + columns - 1) // columns
    fig, axes = plt.subplots(rows, columns, figsize=(4.2 * columns, 3.2 * rows), squeeze=False)
    for ax in axes.flat[len(groups):]:
        ax.set_visible(False)
    for ax, (key, group) in zip(axes.flat, groups):
        key = key if isinstance(key, tuple) else (key,)
        ax.hist(group["difference"], bins=15, color="#4C78A8", edgecolor="white")
        ax.axvline(0, color="#555555", linewidth=1)
        ax.axvline(group["difference"].mean(), color="#E45756", linewidth=2, label="mean")
        title = ", ".join(short(k, v) for k, v in zip(group_keys, key)) or "all runs"
        ax.set_title(title, fontsize=10)
        ax.set_xlabel(f"{a} minus {b}")
        ax.set_ylabel("seeds")
        ax.spines[["top", "right"]].set_visible(False)
    fig.suptitle(f"{fs.LABELS.get(metric, metric)}: per-seed difference", fontsize=11)
    fig.tight_layout()
    Path(path).parent.mkdir(parents=True, exist_ok=True)
    fig.savefig(path, dpi=150)
    print(f"Saved {path}")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("csv", nargs="+", help="batch CSV files")
    parser.add_argument("--vary", required=True, help="the setting that differs, e.g. strategy")
    parser.add_argument("--a", required=True, help="first value, e.g. global")
    parser.add_argument("--b", required=True, help="second value, e.g. nearest")
    parser.add_argument("--metric", default="deliveries_per_minute", choices=list(fs.HIGHER_IS_BETTER))
    parser.add_argument("--chart", help="save a histogram of the differences here (.png)")
    args = parser.parse_args()

    frame = fs.load(*args.csv)
    table = fs.compare(frame, args.vary, args.a, args.b, args.metric)
    better = "higher" if fs.HIGHER_IS_BETTER[args.metric] else "lower"
    print(f"{fs.LABELS[args.metric]} ({better} is better), {args.a} vs {args.b}, paired by seed\n")
    shown = table.rename(columns={"a_wins": f"{args.a}_wins", "mean_a": f"mean_{args.a}", "mean_b": f"mean_{args.b}"})
    print(shown.to_string(index=False, float_format=lambda x: f"{x:.3f}"))
    if args.chart:
        histogram(fs.paired_differences(frame, args.vary, args.a, args.b, args.metric),
                  args.metric, args.a, args.b, args.chart)


if __name__ == "__main__":
    main()
