"""Mean and spread of a result for every strategy and pathfinding method (v1.3 step 4).

    .venv/bin/python analysis/overview.py results/demo.csv
    .venv/bin/python analysis/overview.py results/demo.csv --metric mean_wait_s --chart docs/results/wait.png

Prints a table (mean, standard deviation, runs) and, with --chart, saves a bar chart: one group of
bars per order rate (or robot count, whichever varies), one bar per strategy and pathfinding
method, with a line showing the spread between seeds.
"""

from __future__ import annotations

import argparse
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import fleetstats as fs  # noqa: E402

# One colour per strategy; plain A* is drawn lighter than cooperative A*.
COLOURS = {"nearest": "#4C78A8", "auction": "#F58518", "global": "#54A24B"}


def chart(frame, metric: str, path: str) -> None:
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt

    # The x axis: whichever setting other than strategy and pathfinding varies most.
    candidates = [c for c in fs.SETUP_COLUMNS if c in frame and c not in ("strategy", "pathfinding")]
    x_column = max(candidates, key=lambda c: frame[c].nunique())
    table = fs.spread(frame, metric, [x_column, "strategy", "pathfinding"])
    xs = sorted(table[x_column].unique())
    bars = [(s, p) for s in COLOURS for p in ("plain", "cooperative")
            if ((table["strategy"] == s) & (table["pathfinding"] == p)).any()]
    width = 0.8 / len(bars)

    fig, ax = plt.subplots(figsize=(max(6, 1.6 * len(xs) + 2), 4.4))
    for i, (strategy, pathfinding) in enumerate(bars):
        rows = table[(table["strategy"] == strategy) & (table["pathfinding"] == pathfinding)]
        rows = rows.set_index(x_column).reindex(xs)
        positions = [j + (i - (len(bars) - 1) / 2) * width for j in range(len(xs))]
        ax.bar(positions, rows["mean"], width * 0.92, yerr=rows["std"].fillna(0),
               color=COLOURS[strategy], alpha=1.0 if pathfinding == "cooperative" else 0.5,
               error_kw={"elinewidth": 1, "ecolor": "#333333"},
               label=f"{strategy}, {'cooperative A*' if pathfinding == 'cooperative' else 'plain A*'}")
    ax.set_xticks(range(len(xs)), [f"{x:g}" if isinstance(x, float) else str(x) for x in xs])
    ax.set_xlabel(x_column.replace("_", " "))
    ax.set_ylabel(fs.LABELS.get(metric, metric))
    ax.spines[["top", "right"]].set_visible(False)
    # Below the chart, so it never covers a bar.
    ax.legend(fontsize=8, frameon=False, ncol=3, loc="upper center", bbox_to_anchor=(0.5, -0.18))
    fig.tight_layout()
    Path(path).parent.mkdir(parents=True, exist_ok=True)
    fig.savefig(path, dpi=150)
    print(f"Saved {path}")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("csv", nargs="+", help="batch CSV files")
    parser.add_argument("--metric", default="deliveries_per_minute", choices=list(fs.HIGHER_IS_BETTER))
    parser.add_argument("--chart", help="save a bar chart here (.png)")
    args = parser.parse_args()

    frame = fs.load(*args.csv)
    by = [c for c in fs.SETUP_COLUMNS if c in frame and frame[c].nunique() > 1] or ["strategy"]
    print(fs.LABELS[args.metric], "\n")
    print(fs.spread(frame, args.metric, by).to_string(index=False, float_format=lambda x: f"{x:.3f}"))
    if args.chart:
        chart(frame, args.metric, args.chart)


if __name__ == "__main__":
    main()
