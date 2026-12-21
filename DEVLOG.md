# FleetForge dev log

One entry per problem: what I saw, why it happened, what I tried, and the numbers before and after.
Short version of each lives in the problems table of the spec.

---

## 1. Robots freeze head-on (fixed in v0.4 by the yield rule)

**Seen in:** v0.3. **Fixed:** v0.4, yield rule.

![Robots stuck head-on in the small shop](docs/devlog/deadlock-before.gif)

*Small shop, seed 1, 50 orders/min. The last order is delivered at tick 1656. From tick 1700 on, nothing moves again.*

### What happens

Every robot plans its route alone (A* / breadth-first search) as if the others weren't there.
The only traffic rule is: *if the next cell is taken, wait a tick.*

Two robots that want each other's cells both wait, forever. This is the small shop at tick 1700
(digits are robots, `8` and `9` are idle and parked):

```
##########
#..S..S..#
#..S..S..#
#...8203.#     0 wants 3's cell, 3 wants 0's cell
#..S.4S.9#     2 wants 4's cell, 4 wants 2's cell
#..S1.S..#     1 wants 6's cell, 6 wants 1's cell
#...65...#     5 and 7 queue behind them
#PPP7PPPP#
##########
```

### The same on the big warehouse: moving in step

![Pairs of robots side-stepping together on the 30x30 map](docs/devlog/livelock-big-warehouse.gif)

*Big warehouse (30×30), seed 3, 50 orders/min. The last order is delivered at tick 1474; this clip is ticks 1580–1660.*

Here the robots don't stand still: they keep moving and still get nowhere. In each red pair,
both robots wait 3 ticks, both re-plan on the **same tick**, and both step sideways into the
other half of the 2-wide aisle, so they end up nose to nose again. It repeats every 4 ticks,
for good. Robot pairs doing this at tick 1600: (2, 6), (3, 9), (4, 7) and (1, 5).
Strictly speaking this is a *livelock* (busy but stuck) rather than a deadlock (still and stuck).

### Try 1 — wait a tick (v0.3 as specced)

Froze almost at once: **0 deliveries in 30 simulated minutes** on the small shop (seed 42, 20 orders/min).
The big warehouse froze within 5 minutes on every seed tried.
Two causes: robots meeting head-on, and idle robots parked in the aisles.

### Try 2 — re-plan around other robots after 3 blocked ticks (v0.3, current)

A robot that has waited 3 ticks in a row looks for a route that treats other robots as walls.

Better, but not fixed. Over 100 simulated minutes on the big warehouse, 5 seeds:

| Orders/min | Seeds that froze for good | When |
| --- | --- | --- |
| 20 | 1 of 5 | seed 7, about 35 min in |
| 50 | 5 of 5 | most within 10–30 min |

Why it still fails: both robots in a pair re-plan **on the same tick**, so they often swing into
the same side aisle and meet again. And once enough robots and parked idle robots fill an area,
there is no free route left to re-plan onto, which is what the small-shop GIF shows.

### Try 3 — the yield rule (v0.4, fixed)

The problem with try 2 was fairness: both robots re-planned, on the same tick. The yield rule
makes exactly one robot give way:

- **An idle robot is in the way:** it steps aside to a free neighbouring cell. Working robots have right of way.
- **Head-on:** a robot carrying an order beats one that isn't; otherwise the lower id wins. The
  loser re-plans around the other robots straight away, or if it can't, backs off a cell and
  re-plans from there. The winner just waits a tick.
- **Anything else** (a queue): wait, and re-plan after 3 ticks, as before.

Measured over 100 simulated minutes, seeds 1–10, 10 robots. "Froze" = no delivery in the last 10 minutes.

| Map | Orders/min | Before: froze | After: froze | Before: mean delivered | After: mean delivered |
| --- | --- | --- | --- | --- | --- |
| Small shop | 20 | 0/10 | 0/10 | 1997 | 1997 |
| Small shop | 50 | 2/10 | **0/10** | 4308 | **4938** |
| Big warehouse | 20 | 1/10 | **0/10** | 1863 | **1997** |
| Big warehouse | 50 | 8/10 | **0/10** | 1940 | **4993** |

(About 2000 and 5000 are the most possible: that's every order that arrives in 100 minutes.)

Same seeds and the same ticks as the GIFs above, after the fix:

![Small shop after the yield rule](docs/devlog/deadlock-after.gif)

*Small shop, seed 1, 50/min, ticks 1625–1745: 18 orders delivered and 4 yields during the clip (before: frozen).*

![Big warehouse after the yield rule](docs/devlog/livelock-big-warehouse-after.gif)

*Big warehouse, seed 3, 50/min, ticks 1580–1660: 14 orders delivered and 7 yields during the clip (before: livelocked).*

### Still open

- Bigger circles of robots (A waits for B, B for C, C for A) are only handled by the 3-tick
  re-plan. None froze in these tests, but nothing rules them out.
- Small shop at 50/min, seed 3, delivered 4505 instead of ~5000: congestion slows it down,
  though it never freezes.
- The real fix is still cooperative A* (robots reserve cells in time), planned for v1.2.
