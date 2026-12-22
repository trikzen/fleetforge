"""Tests for the paired maths. Run: .venv/bin/python -m pytest analysis"""

import pandas as pd
import pytest

import fleetstats as fs


def runs(strategy: str, values: list[float], rate: float = 50) -> list[dict]:
    """One row per seed (1, 2, 3...), with every setup column filled the same way."""
    return [{"map": "small_shop", "strategy": strategy, "pathfinding": "cooperative",
             "battery": "off", "breakdowns": "off", "robots": 10, "orders_per_minute": rate,
             "minutes": 20.0, "plan_attempts": 3, "seed": seed, "deliveries_per_minute": v,
             "mean_wait_s": 10 - v, "error": ""}
            for seed, v in enumerate(values, start=1)]


def test_pairs_by_seed_not_by_row_order():
    a = runs("global", [5, 6, 7])
    b = runs("nearest", [4, 6, 9])
    frame = pd.DataFrame(a + list(reversed(b)))  # b's rows in another order: must not matter
    pairs = fs.paired_differences(frame, "strategy", "global", "nearest", "deliveries_per_minute")
    assert sorted(zip(pairs["seed"], pairs["difference"])) == [(1, 1), (2, 0), (3, -2)]


def test_wins_ties_and_interval():
    frame = pd.DataFrame(runs("global", [5, 6, 7]) + runs("nearest", [4, 6, 9]))
    table = fs.compare(frame, "strategy", "global", "nearest", "deliveries_per_minute")
    row = table.iloc[0]
    assert row["seeds"] == 3
    assert row["a_wins"] == pytest.approx(1 / 3)
    assert row["ties"] == pytest.approx(1 / 3)
    assert row["mean_difference"] == pytest.approx(-1 / 3)
    # Differences 1, 0, -2: sd 1.528, t(0.975, 2) = 4.303, so +- 3.795 round the mean.
    assert row["low"] == pytest.approx(-1 / 3 - 3.795, abs=1e-3)
    assert row["high"] == pytest.approx(-1 / 3 + 3.795, abs=1e-3)
    assert not row["significant"]


def test_lower_is_better_for_waiting():
    frame = pd.DataFrame(runs("global", [5, 6, 7]) + runs("nearest", [4, 5, 6]))
    table = fs.compare(frame, "strategy", "global", "nearest", "mean_wait_s")
    # global waits 1 s less on every seed: wins all, and the interval is exactly -1.
    assert table.iloc[0]["a_wins"] == 1.0
    assert table.iloc[0]["low"] == table.iloc[0]["high"] == -1.0
    assert table.iloc[0]["significant"]


def test_one_row_per_group_of_other_settings():
    frame = pd.DataFrame(runs("global", [5, 6], rate=50) + runs("nearest", [4, 5], rate=50)
                         + runs("global", [9, 9], rate=100) + runs("nearest", [5, 6], rate=100))
    table = fs.compare(frame, "strategy", "global", "nearest", "deliveries_per_minute")
    assert list(table["orders_per_minute"]) == [50, 100]
    assert list(table["mean_difference"]) == [1.0, 3.5]


def test_failed_runs_are_left_out(tmp_path):
    rows = runs("global", [5, 6])
    rows[1]["error"] = "the map has fewer free cells than robots"
    path = tmp_path / "x.csv"
    pd.DataFrame(rows).to_csv(path, index=False)
    with pytest.warns(UserWarning):
        frame = fs.load(str(path))
    assert len(frame) == 1


def test_popular_off_pairs_with_every_skew():
    on_1 = [dict(r, popular_shelves="on", shelf_skew="1.00") for r in runs("global", [5, 6])]
    on_2 = [dict(r, popular_shelves="on", shelf_skew="2.00") for r in runs("global", [3, 4])]
    off = [dict(r, popular_shelves="off", shelf_skew="") for r in runs("global", [6, 6])]
    table = fs.compare(pd.DataFrame(on_1 + on_2 + off), "popular_shelves", "on", "off",
                       "deliveries_per_minute")
    assert list(table["shelf_skew"]) == ["1.00", "2.00"]
    assert list(table["mean_difference"]) == [-0.5, -2.5]
