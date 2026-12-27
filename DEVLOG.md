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

---

## 2. The auction only wins when the fleet is overloaded

**Seen in:** v1.0, steps 9–10. **Status:** understood; auction wins only above capacity, and only on the small shop.

### What I expected

The nearest-robot strategy guesses distance in a straight line, ignoring shelves and walls.
The auction makes every free robot bid its **real** route length to the shelf. So the auction
should pick better robots and deliver faster.

### What I measured

10 seeds each, 60 simulated minutes, 10 robots. Order time = from the order appearing to its delivery.

| Map | Orders/min | Nearest: delivered | Auction: delivered | Nearest: order time | Auction: order time |
| --- | --- | --- | --- | --- | --- |
| Small shop | 20 | 1197 | 1197 | 3.9 s | 2.8 s |
| Small shop | 50 | 2994 | 2995 | 1.9 s | 1.7 s |
| Small shop | 80 | 4780 | 4795 | 1.9 s | 2.6 s |
| Big warehouse | 20 | 1197 | 1197 | 5.7 s | 5.7 s |
| Big warehouse | 50 | 2995 | 2995 | 5.9 s | 5.9 s |
| Big warehouse | 80 | 4787 | 4789 | 8.6 s | 8.6 s |

I also tried a test map with long unbroken shelf rows (where a straight line lies the most):
the same, within 0.1 s.

So: no real difference. The small-shop numbers move around both ways, which is noise.

### Why

After a delivery, a robot goes idle **on the packing row**. So nearly every free robot is
standing in the same row when a new order appears, and the robot that is closest in a straight
line is also the closest by real route. Both strategies pick the same robot almost every time.

The strategy only matters when free robots are spread out with walls between them, and with
distance-only bids that rarely happens.

### Try: add a congestion cost to the bid

Bid = route length + 2 × (robots met along the route: standing on it, or planning to drive
through it). Below capacity (20–80 orders/min) it changed nothing that isn't noise:
the big warehouse stayed within 0.2 s of nearest-robot at every rate, with penalty 2 or 5.

### Then: push the fleet past what it can handle

At 20–80 orders/min, every order gets delivered whichever strategy runs, so "delivered" can't
differ. Above capacity, it shows how many orders the fleet can really get through.
Same setup (10 seeds, 60 min); on the small shop extra orders are dropped while every shelf is busy.

| Map | Orders/min | Nearest: delivered | Auction (distance only) | Auction (+ congestion 2) |
| --- | --- | --- | --- | --- |
| Small shop | 150 | 7811 | 8950 (+15%) | 8995 (**+15%**) |
| Small shop | 300 | 11370 | 14776 (+30%) | 15826 (**+39%**) |
| Big warehouse | 150 | 4931 | — | 4922 (same) |
| Big warehouse | 300 | 4931 | — | 4926 (same) |

So in the small shop, when overloaded, the auction gets **39% more orders through**. Most of
that comes from using the real route instead of a straight line (shelves sit between robots
and the spot next to them); congestion adds the last 9 points.

On the big warehouse there is no gain at any load: every trip ends with a long drive to the
packing row, so the trip is about the same length whichever free robot takes it. The fleet tops
out at about 82 orders/min either way.

### Update (v1.1): most of the 39% was traffic jams

The yield rule fixes in entry 3 changed these numbers. Same setup, measured again:

| Map | Orders/min | Nearest: before | Nearest: v1.1 | Auction: before | Auction: v1.1 | Auction's lead now |
| --- | --- | --- | --- | --- | --- | --- |
| Small shop | 150 | 7811 | 8996 | 8995 | 8996 | none |
| Small shop | 300 | 11370 | 15831 | 15826 | 17793 | **+12%** |
| Big warehouse | 150 | 4931 | 4927 | 4922 | 4918 | none |

Nearest-robot was losing so badly because its robots kept jamming. With better traffic rules it
gains 39% on its own, and the auction gains 12%. The auction still wins when the shop is
overloaded, by 12% instead of 39%. The lesson: check that a win comes from the thing being
tested, not from a bug that hurts the other side more.

### Next

To make the strategy matter on the big warehouse:

- Don't leave idle robots on the packing row: send them to park around the warehouse
  (later: near where orders are likely, v1.3 forecasting).
- Assign several orders at once for the cheapest total (v1.2 "smarter auction").

---

## 3. Robots box each other in, and a doorway freezes the fleet

**Seen in:** v1.1, while testing rush hour and the narrow aisle map. **Fixed:** v1.1, three additions to the yield rule.

![Fleet frozen at the narrow aisle](docs/devlog/doorway-before.gif)

*Narrow aisle, seed 4, 50 orders/min, ticks 40–140, with the v1.0 rules. The last order is delivered at tick 86. After that, robots keep moving in and out of the aisle and nothing gets through.*

### What happens

**Boxed in.** After a rush of 100 orders on the small shop, the free robots stay parked on the
packing row. The yield rule tells a parked robot to step aside, but its neighbours on both sides
are parked robots too, so it can't, and the last loaded robots wait forever:

```
#..2.8.9.#     2, 8 and 9 carry an order and want to go down
#Piiiiiii#     i = parked; each one is boxed in by its neighbours
```

**The doorway.** An empty robot and a loaded one meet in the narrow aisle. The empty one backs
out, as it should. On the next tick, if it has the lower id, it moves first and slips straight
back into the aisle, ahead of the robot it made room for. This repeats forever.

### Try 1 — shuffle up

If a robot that has to step aside is boxed in, the robots around it move up one cell too, like
people in a full lift letting someone out. Only robots that would have to give way anyway are
moved. The search is the same breadth-first search as for routes: the nearest free cell, going
through robots that can be pushed.

Rush of 100 orders on the small shop, 100 seeds with 5, 10 and 15 robots, runs that never
finished: **211 of 300 before, 7 of 300 after**.

### Try 2 — a random step when stuck

A robot blocked for 20 ticks takes one random step and plans again. That breaks patterns that
repeat exactly. The random number comes from the simulation's own generator, so runs still
replay. The 7 left on the small shop went to **0 of 300**. The narrow aisle still froze in
nearly every run at 50 orders/min.

### Try 3 — let the robot with right of way go first

Before driving into a free cell, a robot checks if one with right of way is already waiting for
that cell, and lets it go first. This is what fixed the doorway.

![The same run after the fix](docs/devlog/doorway-after.gif)

*Same map, seed and ticks after the fix: 14 orders delivered by tick 140, and still going (before: 8, and frozen).*

20 seeds with 5, 10, 20 and 30 robots, at 50 and 150 orders/min. "Froze" = fewer than 5
deliveries in the last 5 of 35 simulated minutes.

| Map | Froze: v1.0 rules | Froze: now | Froze: now, but without the random step |
| --- | --- | --- | --- |
| Small shop | 72 of 160 | **5 of 160** | 36 of 160 |
| Big warehouse | 0 of 160 | 0 of 160 | 0 of 160 |
| Narrow aisle | 160 of 160 | **0 of 160** | 112 of 160 |

The random step looks like a hack, but the last column shows it is needed.

### What the narrow aisle shows now

More robots don't help once the aisle is full. At 100 orders/min: 5 robots deliver 34 per
minute, 10 deliver 46, 20 deliver 47 and 30 deliver 48.

### Still open

- The 5 small shop runs that still freeze all have 30 robots on a map with 48 cells to drive on.
- After a rush of 100 orders, 2 of 80 runs on the small shop and 3 of 80 on the narrow aisle
  never finished, all with 20 or 30 robots.
- The real fix is still cooperative A* (v1.2). **Update:** done, see entry 4. These freezes are gone.

### Also found: an order delivered from the shelf

If a broken robot cut off the way to the packing stations, a robot that had just picked up had
no route. Its old route was still there and looked finished, so the order counted as delivered
right at the shelf. Now the old route is thrown away first, and the robot waits for a way
through. `LiveControls.NoDeliveryWhileABrokenRobotCutsOffThePacking` tests it.

---

## 4. Planning together replaces the yield rule

**Seen in:** v1.1, crowded maps. **Fixed:** v1.2, cooperative A\* with pushing as a fallback.

![30 robots frozen in the small shop](docs/devlog/crowded-before.gif)

*Small shop, seed 3, 30 robots, 150 orders/min, ticks 4460–4560, with the v1.1 yield rule. 2 orders are delivered in the clip, and the last one ever is at tick 4485.*

### What happens

Every robot planned its route as if it were alone, and the yield rule sorted out the meetings
afterwards. With 30 robots on 48 cells, nearly every step is a meeting. Each fix in entries 1
and 3 was another rule for one more kind of knot, and there was always a next kind.

### Try 1 — cooperative A\*

Plan time as well as place. Robots plan one after another, 16 ticks ahead, and each one reserves
its cell for every tick of its plan. The next robot treats those reservations as walls that are
only there at that moment. If a robot is left without any plan, it moves to the front and
everybody plans again, up to 10 times. If that fails too, the fleet keeps its old plans.

Great where there is some room, and terrible where there isn't:

| Map | Robots | Orders/min | v1.1 yield rule | Try 1 |
| --- | --- | --- | --- | --- |
| Narrow aisle | 10 | 150 | 46/min | 57/min |
| Small shop | 20 | 150 | 140/min | **28/min, 3 of 3 runs froze** |
| Small shop | 30 | 50 | 50/min | **5/min, 3 of 3 runs froze** |

A boxed-in idle robot that gets to plan first simply stays where it is, and then the robot that
needed its cell can't go anywhere. When no plan is found, nobody moves, so the next tick has the
same problem, for good.

### Try 2 — more attempts, longer or shorter plans

10, 30 and 100 attempts, with windows of 6, 10 and 16 ticks. Still froze in most of the crowded
runs, and a tick took up to 2 ms.

### Try 3 — push when planning fails

When cooperative A\* can't find a plan for everybody after 3 attempts, the fleet makes that tick's
move by pushing (PIBT, *priority inheritance with backtracking*). The most important robot claims
its best next cell. If somebody stands there, that one has to move first and may push the next
one, and so on. If the last in the chain can't move, the chain tries another way. It looks only
one tick ahead, but it always finds an answer, so the fleet never stands still.

A robot carrying an order is more important than one fetching an order, then the oldest order
goes first, and idle robots come last.

![The same run with planning ahead](docs/devlog/crowded-after.gif)

*Same map, seed and ticks: 50 orders delivered in the clip.*

### Numbers

20 seeds with 5, 10, 20 and 30 robots at 50 and 150 orders/min, on all three maps, 35 simulated
minutes each: **0 of 480 runs froze** (v1.1: 5). A rush of 100 orders was always finished, in
all 90 runs (v1.1: 7 of 120 weren't).

Deliveries per minute at 150 orders/min, 6 seeds, 20 simulated minutes:

| Map | Robots | v1.1 | v1.2 |
| --- | --- | --- | --- |
| Small shop | 20 | 139.8 | **149.9** |
| Small shop | 30 | 53.5 | **149.9** |
| Narrow aisle | 5 | 34.3 | **38.4** |
| Narrow aisle | 10 | 46.1 | **57.3** |
| Narrow aisle | 30 | 48.7 | **62.3** |
| Big warehouse | 10 | 81.8 | 84.9 |
| Big warehouse | 30 | 149.3 | 149.3 |

### The surprise: pushing does most of the work

I also ran it with pushing only, so cooperative A\* switched off (`planAttempts = 0`):

| Map (150 orders/min) | Robots | Both | Pushing only | Time per tick, both | Time per tick, pushing only |
| --- | --- | --- | --- | --- | --- |
| Small shop | 30 | 149.9 | 149.9 | 0.19 ms | 0.03 ms |
| Narrow aisle | 10 | 57.3 | 57.0 | 0.14 ms | 0.01 ms |
| Narrow aisle | 30 | 62.3 | 60.5 | 1.09 ms | 0.03 ms |
| Big warehouse | 10 | 84.9 | 84.0 | 0.11 ms | 0.02 ms |

Looking ahead gains 0 to 3%, and costs 2 to 35 times the computing time. It is still fast enough
to draw smoothly, so both stay in for now. For thousands of batch runs (v1.3), pushing only is
the better setting.

### And the auction's lead shrinks again

With less traffic trouble, the fleet can do more, so the small shop is only overloaded at a much
higher rate. 10 robots, 10 seeds, 60 simulated minutes:

| Small shop, orders/min | Nearest: per min | Auction: per min | Auction's lead |
| --- | --- | --- | --- |
| 150 | 150.0 | 150.0 | none |
| 300 | 294.8 | 299.3 | +2% |
| 600 | 424.2 | 452.9 | **+7%** |

On the big warehouse (150/min) and the narrow aisle (100/min), the two are within 1%.

### Both stay in

The old way is still there: the *Pathfinding* option in the control panel (or P) switches between
*Plain A\** with the yield rule and *Cooperative*, also in the middle of a run. Fill the small shop
with 30 robots at 150 orders/min and switch, and you can watch the jam clear up.

One thing changed. The v1.1 routes came from a breadth-first search; now they really come from A\*.
They are just as short, but where two routes are equally long it can pick the other one, so the
numbers differ a little from the v1.1 column above: 10 seeds of 60 simulated minutes give 61/min
for the small shop with 30 robots, and 47/min for the narrow aisle with 10.

### Still open

- No robot ever waits for good in these tests, but pushing doesn't promise that on every map. A
  long dead end could still trap robots.
- On the narrow aisle, 30 robots deliver no more than 20. The aisle is the limit now, not the
  traffic rules.

---

## 5. Handing out all orders at once

**Seen in:** v1.0 to v1.2, whenever orders pile up. **Added:** v1.2, the global auction.

### What happens

The auction goes order by order, oldest first, and each order takes the robot that is cheapest for
*it*. That has two problems:

- The first order can take a robot that the second one needed much more. With two robots and two
  orders in a corridor: 3 + 14 = 17 steps, while swapping them gives 5 + 6 = 11.
- When all robots are busy and orders pile up, there is usually one free robot at a time. It gets
  the oldest order, wherever that is, and drives past closer ones to reach it. The auction has
  nothing to choose from then, so it does no better than nearest-robot.

### Try 1: match everything together

Every free robot bids on every waiting order. The Hungarian algorithm then finds the set of pairs
with the lowest total. The bids are exactly the auction's, so only the choosing is different.

It delivered 146/min in the big warehouse at 150 orders/min, up from 85. Too good: the longest
wait was 1194 seconds, in a run of 1200. Robots kept taking the closest orders, and far-away ones
were never picked up at all.

### Try 2: waiting makes an order cheaper

Each tick an order has waited takes some steps off its cost. This only matters when there are more
orders than robots. Big warehouse, 10 robots, 150 orders/min, 6 seeds of 20 simulated minutes:

| Steps off per tick waited | Per min | Average wait | 95% wait less than | Longest wait |
| --- | --- | --- | --- | --- |
| (plain auction) | 84.9 | 97 s | 117 s | 123 s |
| 0 | 146.0 | 30 s | 46 s | **1194 s** |
| 0.05 | 127.2 | 60 s | 129 s | 163 s |
| **0.1** | 111.3 | 72 s | 116 s | 133 s |
| 0.3 | 100.6 | 81 s | 108 s | 117 s |
| 1 | 94.3 | 87 s | 108 s | 116 s |

I took 0.1 (`waitingBonus`): the slowest 5% wait no longer than with the plain auction, and the
rest gain.

### Numbers

A rush of 100 orders and nothing after that. Everybody has to do the same work, so this is the
fairest test. 20 seeds:

| Map | Robots | Nearest: done in | Auction: done in | Global: done in | Average wait, auction → global |
| --- | --- | --- | --- | --- | --- |
| Big warehouse | 10 | 74.7 s | 75.3 s | **63.5 s** | 36.5 → 24.0 s |
| Big warehouse | 20 | 40.1 s | 39.9 s | **34.8 s** | 18.5 → 13.2 s |
| Narrow aisle | 10 | 106.2 s | 106.7 s | **94.0 s** | 54.4 → 44.8 s |
| Small shop | 10 | 21.9 s | 21.9 s | 22.3 s | 10.7 → 8.9 s |

A steady stream of orders, 10 seeds of 30 simulated minutes:

| Map | Robots | Orders/min | Nearest | Auction | Global | Average wait, auction → global |
| --- | --- | --- | --- | --- | --- | --- |
| Big warehouse | 10 | 50 | 49.8 | 49.8 | 49.8 | 5.8 → 5.8 s |
| Big warehouse | 10 | 90 | 85.0 | 84.6 | **89.6** | 58.3 → 8.0 s |
| Big warehouse | 10 | 150 | 85.2 | 84.9 | **111.0** | 101.8 → 76.2 s |
| Big warehouse | 30 | 300 | 260.9 | 259.5 | **298.6** | 33.9 → 7.9 s |
| Narrow aisle | 10 | 150 | 58.1 | 57.7 | **72.2** | 70.6 → 56.7 s |
| Small shop | 10 | 600 | 424.0 | 452.7 | 456.4 | 0.8 → 0.8 s |

### Don't trust the biggest numbers

At 150 orders/min the fleet can't deliver everything, so choosing the easy orders looks like
working faster. Orders delivered by the global auction came from shelves 12.9 rows from packing on
average, against 14.3 for the others. So part of that +31% is easier work. At 90 orders/min that
isn't so: all three delivered the same mix (14.3 rows).

### Still open

- On the narrow aisle at 150 orders/min, the slowest 5% do wait longer (104 s instead of 83 s).
- In the small shop everything is close by, so there is little to gain.
- A robot that is already on its way never swaps orders with another one.

---

## 6. Batteries: one empty robot can stop everybody

**Added:** v1.2, with a switch. Off is the default, and then nothing changes at all.

Every step costs battery. A robot that runs low finishes its order, claims a free charging
station, fills up and goes back to work. The stations are bays in the outer wall, so a robot can
stand there for half a minute without being in the way.

### What went wrong

- **Bays next to each other became a side lane.** In a crowd, robots drove through the four
  stations on the side of the big warehouse as a shortcut, even with batteries off. Now a route can
  end in a station, but never go through one, and only the robot that claimed it may enter.
- **A dead robot blocks the fleet.** At first a robot that ran empty stopped where it was. With 30
  robots on the narrow aisle, sooner or later that happened inside the aisle, and nothing could
  pass again: 6 of 6 runs froze, at 17 deliveries a minute. A bigger reserve only made it rarer.
  Now an empty robot crawls on at a quarter of the speed. The same map does 70 a minute, and none
  of 10 runs froze.
- **Nobody let the low robot out.** With plain A\*, a robot leaving the aisle to charge had to give
  way to robots coming in for new orders. They filled the doorway, so nobody moved. A robot on its
  way to charge now has the same right of way as one carrying an order.

### What it costs

Cooperative A\* and the global auction, 10 seeds of 30 simulated minutes:

| Map | Robots | Orders/min | Battery off | Battery on | Time spent charging |
| --- | --- | --- | --- | --- | --- |
| Big warehouse | 10 | 50 | 49.8/min | 49.8/min | 18% |
| Big warehouse | 10 | 75 | 74.7/min | 73.8/min | 24% |
| Big warehouse | 10 | 90 | 89.6/min | **75.5/min** | 24% |
| Small shop | 30 | 150 | 149.9/min | 149.9/min | 7% |
| Narrow aisle | 10 | 50 | 49.7/min | 49.5/min | 23% |

As long as the fleet has time to spare, charging fits in the gaps. After that it costs about as
much as the time spent charging. It also makes a good strategy worth more: at 75 orders/min with
batteries, nearest-robot and the auction only manage 60, and the global auction 74.

### Still open

- *Plain A\** with 20 or more robots on the narrow aisle gets much slower with batteries on
  (46 to 25 a minute with 30 robots), and 1 of 10 runs froze.
- Robots only charge when they are low. Topping up in quiet moments would help before a rush.

---

## 7. Random breakdowns

**Added:** v1.2, with a switch. Off is the default, and then not a single random number is drawn
for it, so runs are exactly what they were.

A driving robot has a 1 in 2000 chance per step to break down. It stops where it is, its order goes
back to its shelf for another robot, and the others plan round it. After 30 seconds it is repaired.
Robots you break by hand still wait for your click.

Global auction, 6 seeds of 20 simulated minutes:

| Map | Robots | Orders/min | Pathfinding | Off | On | Breakdowns per minute |
| --- | --- | --- | --- | --- | --- | --- |
| Big warehouse | 10 | 50 | cooperative | 49.7 | 49.7 | 0.7 |
| Big warehouse | 10 | 90 | cooperative | 89.4 | 89.0 | 1.3 |
| Small shop | 30 | 150 | cooperative | 149.9 | 149.9 | 1.0 |
| Narrow aisle | 10 | 50 | cooperative | 49.6 | 48.6 | 1.0 |
| Narrow aisle | 30 | 100 | cooperative | 65.9 | **55.5** | 2.5 |

None of the 108 runs with breakdowns froze. Where there is a way round, a breakdown hardly matters. The narrow
aisle is the exception: a breakdown inside the one-cell passage stops all traffic through it, and
there the longest wait between two deliveries went from 6 to 63 seconds.

### Still open

- A repair takes the same time (the Repair slider) wherever the robot is. A mechanic who has to walk there, or a broken
  robot that gets towed out of the aisle, would be more realistic.
- ~~Breakdowns use the same random generator as the orders, so switching them on changes which
  orders come in. That is the same problem as in the spec's plan for v1.3 (orders get their own
  generator).~~ Fixed in #8.


---

## 8. The same orders for every strategy

**Changed:** v1.3, step 1. This is a fix, not a switch: from now on every run gets different
orders than before, so the numbers in the entries above can't be repeated exactly.

### What was wrong

To say "the global auction beats nearest robot", both should get the same work. They didn't, for
two reasons:

- **One random generator for everything.** Orders, the yield rule's random steps and random
  breakdowns all drew from it. One extra draw by the fleet, and every order after it went to a
  different shelf.
- **Orders looked at the fleet.** A new order only went to a shelf without an open order, and was
  dropped when every shelf was busy. A faster fleet frees shelves sooner, so it got other orders.

A new test runs every strategy with both pathfinding methods (6 setups), with breakdowns on and a
rush hour, and compares every order: tick, number and shelf. On the old code 5 of the 5 others got
different orders than the first. Now all 6 are identical.

### The fix

- Orders have their own generator, started from the same seed (mixed with `std::seed_seq`, so
  the two generators don't give the same numbers). The rush hour button uses it too.
- Any shelf can get an order, even one that already has one. Nothing is dropped: when orders come
  in faster than the fleet delivers, the queue grows. That is honest: it shows the fleet can't
  keep up.

### What that broke

- **A long queue made the global auction slow.** It looks at every waiting order with every free
  robot. Big warehouse, 30 robots, 300 orders a minute (more than they can do), after an hour of
  simulated time: 559 orders waiting, 4.1 ms a tick on average, worst 43 ms. A frame has 12 ms.
  Now strategies are shown only the oldest 60 waiting orders (`ordersOffered` in the config):
  1.1 ms on average, worst 6.6 ms. At 250 a minute, which the fleet can handle, deliveries didn't
  change (4980 before, 4976 after, 20 minutes).
- **A robot shut in at a charging station.** This one was there before; the new orders only made a
  test hit it. With cooperative A\*, a robot that finished charging (or was charging when
  batteries were switched off) planned last, with the idle robots. An idle robot parked right
  outside the station planned first, chose to stay put, and the robot inside waited behind it
  for good. In the battery on/off test it happened on 8 of 60 seeds. Now a robot leaving a
  station plans together with the robots fetching orders, before the idle ones, and the idle
  robot gets pushed out of the way: 0 of 60. The GIFs below use the old orders with and without
  just this change (seed 4, batteries switched off at tick 860). The robot on the left is in the
  station, which is drawn as wall while batteries are off.

| Before | After |
| --- | --- |
| ![Robot stays in the station](docs/devlog/station-shut-in-before.gif) | ![Robot drives out](docs/devlog/station-shut-in-after.gif) |

### Still open

- With orders allowed to pile up on one shelf, two robots can be sent to the same shelf at
  the same time and get in each other's way. Real warehouses have this too.

---

## 9. Batch mode and the paired comparison

**Added:** v1.3, steps 2 to 4. `./build/batch` runs many simulations with no window and writes one
CSV row per run; the Python in `analysis/` reads the CSVs and compares setups seed by seed.

### What came out

Big warehouse, 10 robots, cooperative A\*, 30 seeds of 20 simulated minutes (540 runs in 20 s on
14 threads). On the same seed every setup gets the same orders (#8), so each seed gives one
difference:

| Orders/min | Global minus nearest, deliveries/min | 95% interval | Seeds global won |
| --- | --- | --- | --- |
| 60 | 0.0 | -0.02 to 0.01 | none (20 ties) |
| 90 | **+5.3** | 5.1 to 5.6 | 30 of 30 |
| 120 | **+15.2** | 15.1 to 15.4 | 30 of 30 |

Pairing by seed helps most where seeds differ a lot for everybody: at 120 a minute the interval is
0.36 wide paired and 0.89 wide comparing the two averages (2.5 times narrower). At 90 a minute
both are 0.55, because there the seeds hardly differ.

### What went wrong

- **Auction and global gave identical rows.** The first test (20 robots, 100 orders a minute) showed
  exactly the same numbers for both on every seed. Not a bug: below capacity there is hardly ever
  more than one order waiting, and with one order both pick the same robot. The difference only
  shows once orders pile up, so the experiments now go past capacity.
- **The average wait looks better than it is when the fleet is overloaded.** It only counts
  delivered orders, and the ones that waited longest are still waiting at the end. The CSV has
  `oldest_open_s` for that, and the README says which one it shows.
- **The charts vanished from git.** `results/` in `.gitignore` (for the CSVs) also matched
  `docs/results/`, where the README charts live. Now it is `/results/`: only the folder at the top.
- **No `venv` on this machine.** Ubuntu's Python comes without `ensurepip`, so
  `python3 -m venv .venv` failed. Made with `--without-pip` plus `get-pip.py`; with
  `sudo apt install python3.14-venv` the usual way works.

### Still open

- `ms_per_tick` is measured while other runs share the CPU, so it is noisy. Compare computing
  time with `--threads 1`.

## 10. Slow steps, forecasting, and a stress test peak that wasn't

**Added:** v1.3, steps 6 to 8. Three switches, all off by default; off gives exactly the same
event logs as before (checked on 36 setups).

### What came out

- **Variable travel times** (V): each step a robot drives has a 10% chance of holding it for 2
  extra ticks. Big warehouse, 10 robots, global auction, 90 orders a minute, 30 seeds: deliveries
  drop from 89.3 to 81.9 a minute, which is past what the fleet can do, so the average wait goes
  from 8.6 s to 56 s. Cooperative A\* plans on exact timing, so it could have suffered most, but it
  still waits less than plain A\* on every seed.
- **Forecasting** (F): a one-number Kalman filter per shelf turns noisy 30-second order counts into
  an estimate of each shelf's orders per minute. Idle robots wait next to the busiest shelves. Big
  warehouse, 10 robots, 30 or 60 orders a minute, 20 seeds: orders are delivered about 1.8 s sooner
  (5.7 s to 3.9 s) on every seed, for every strategy. Past capacity nobody is idle, so it changes
  nothing.
- **Stress test** (button): adds 2 robots a round and measures deliveries per minute until more
  robots stop helping. Narrow aisle: peak at 16 robots (87 a minute).

### What went wrong

**The stress test found a peak that wasn't there.** First try, big warehouse at 150 orders a minute,
from 6 robots:

| Robots | 30 | 32 | 34 | 36 |
| --- | --- | --- | --- | --- |
| Deliveries/min | 230 | **237** | 197 | 150 |

More than 150 a minute is more than the customers asked for, so the early rounds were clearing a
queue: while the fleet was small, orders piled up, and bigger fleets delivered the backlog. Once it
was gone, deliveries fell to the order rate. The "peak" was the moment the queue ran out, not
traffic jams.

**Fix:** while the test runs, it keeps 2 orders waiting per robot, so the robots never run out of
work and the count measures the fleet. The same run then keeps rising: 400 a minute at 60
robots, the limit. Run further (to 200 robots) the big warehouse still hadn't peaked, at 1273 a
minute. No GIF for this one: it is a number going wrong, not robots moving wrong.

### Still open

- The big warehouse has so many aisles and packing stations that the stress test runs into its
  60-robot limit; the panel says "still rising" then.
- The stress test isn't in batch mode yet ("how many robots does each strategy need?" would be a
  good experiment).

---

## 11. Everything looks low resolution

**Seen in:** v1.4, on a 2560×1600 laptop screen at 200% scaling, in the browser and on the desktop. **Fixed:** browser yes; desktop needs a few packages.

![Top: stretched. Bottom: drawn at the screen's own resolution](docs/devlog/sharp-before-after.png)

*The same frame at 200%. Top: drawn at 1360×880 and stretched. Bottom: drawn with twice the pixels.*

### Why

The app always drew a picture of 1360×880 pixels. At 200% scaling that picture covers twice as
many real pixels in each direction, so every pixel became a 2×2 block, letters included.

### What I tried

- raylib's `FLAG_WINDOW_HIGHDPI` alone. It does not resize the canvas in the browser. Under WSL it
  does nothing for an X11 window: that is told the screen is 1280×800 at 100%.
- Browser: ask the page how many real pixels the canvas covers, make the canvas exactly that big,
  and enlarge the drawing with a camera zoom. Fonts are loaded again at the new size.
- Desktop: a Wayland window is told about the 200%, and raylib then does the rest.

### Before and after

| | Before | After |
|---|---|---|
| Browser, 1280 wide window at 200% | 1360×880, stretched | 2414×1562, one to one |
| Desktop, full screen on the laptop, X11 → Wayland | 1280×800, stretched | 2560×1600, one to one |

Four times the pixels cost time on the desktop, where WSL draws on the processor by default:
33 frames per second, against 60 before. On the NVIDIA card it is 58
(`GALLIUM_DRIVER=d3d12 MESA_D3D12_DEFAULT_ADAPTER_NAME=NVIDIA`).

---

## 12. Picking a smaller map closes the app

**Seen in:** v1.4, found by reading the code, then reproduced. **Fixed.**

| Before | After |
|---|---|
| ![60 robots in the big warehouse, then the small shop: the app closes](docs/devlog/small-map-before.gif) | ![The same, fixed: the small shop opens with the 40 robots that fit](docs/devlog/small-map-after.gif) |

*Same seed (42), same 60 robots in the big warehouse, then the small shop is picked. Before, the
window closes (the last frames show what the terminal said). After, the small shop opens with 40.*

### Why

The stress test adds robots, up to 200, so the big warehouse can end up with 60. Picking another
map builds a new `Simulation` with the same robot count. The small shop only has room for 40, so
the constructor throws "the map has fewer free cells than robots". Nothing in the frame catches
it, so it reaches `main`, which prints it and ends the app. In the browser the page stops.

Changing the robot count on a running simulation never had this problem: `setRobotCount()` just
stops when the map is full. And a new seed keeps the map, so the robots always fit.

### What I tried

- Letting the constructor place as many as fit instead of throwing. No: batch mode would then
  quietly run fewer robots than asked for, and its CSV would be wrong.
- What I did: `Simulation::roomForRobots(map, scenario)` counts the cells a robot may start on
  (the same check the constructor uses), and the app lowers its robot count to that before it
  builds the new simulation. The robots slider shows the new count.
- Found on the way: with more robots than the slider's top (30), the slider was drawn past the
  edge of its card. It now stops at the end.

### Before and after

| | Before | After |
|---|---|---|
| 60 robots, big warehouse → small shop | app closes | small shop, 40 robots |
| 60 robots → narrow aisle, → big warehouse | fine | fine |
| Tests | 119 | 120 (room for robots is exactly where the constructor stops) |

---

## 13. In the browser, clicking Play presses Reset

**Seen in:** v1.4, in the live demo, on a screen with scaling above 100%. **Fixed.**

![Top: Play was clicked and the run was reset. Bottom: Play was clicked and the run is paused](docs/devlog/browser-clicks-before-after.png)

*Screen scaling 125%. The red ring is where the mouse clicked, on Pause/Play. Top: before, it
pressed Reset (lit up) and the run went on. Bottom: after, it paused the run.*

### Why

The app turns the mouse position into its own layout units by comparing two sizes from raylib: the
real pixels it draws, and the "screen size" the mouse is counted in. The app asked raylib for a
high-DPI window everywhere. In the browser that flag doesn't add any pixels, but it does make
raylib divide its screen size by the screen's scaling. The mouse was still counted in real pixels,
so every position came out 1.25 times too far from the top left corner at 125%, and 2 times at
200%. The mouse on Play (480) counted as 600, which is Reset. At 100% the factor is 1, so nothing
was wrong there, and that was the only scaling the clicks had been checked at.

### What I tried

- Clicking Play, Analytics and Light in headless Edge at five scalings, to see it happen first.
- What I did: ask for the high-DPI window only on the desktop. In the browser the app already
  sizes the canvas to the real pixels itself (see #11), so the picture stays just as sharp.

### Before and after

| | Before | After |
|---|---|---|
| Click Play at 125% | Reset | Pause |
| Click Analytics at 125% | Pause | Analytics |
| Setups where all three clicks worked (100% to 200%, narrow window, scrolled page) | 1 of 7 | 7 of 7 |
| Scaling changes from 100% to 200% while the page is open | not checked | works |

---

## 14. In the browser, the R key doesn't reset

**Seen in:** v1.4, in the browser build, while testing the map editor. **Fixed.** On the desktop it worked, and
so did the Reset button in both.

### Why

raylib says a key is "just pressed" by comparing two lists: the keys down now, and the keys down in the
last frame. `EndDrawing()` copies the first list over the second and then asks the window for new keys.
All other shortcuts are read at the start of a frame, but R was read at the end, after `EndDrawing()`.

On the desktop, new keys come in during that call, so a fresh R was still seen. In the browser they come in
between frames, so after the copy both lists already had it: never "just pressed".

### What I did

Read R at the start of the frame with the other keys, and still do the reset at the end.

### Before and after

| | Before | After |
|---|---|---|
| R in the browser (Edge) | nothing | fresh run on the Big warehouse |
| Reset button | works | works |

---

## 15. A few shelves out of reach stop the whole fleet

**Seen in:** v1.5, on maps drawn in the map editor. **Fixed.**

| Before | After |
|---|---|
| ![All robots parked while 173 orders wait](docs/devlog/unreachable-shelves-before.gif) | ![The same map and seed, robots working](docs/devlog/unreachable-shelves-after.gif) |

*30×20 map, 10 robots, seed 42, 50 orders/min, auction, from minute 5. The two blocks are 4 shelves deep, so
robots can't get to the 16 shelves in the middle.*

### Why

Every shelf got orders, also the ones no robot can get to. Nobody ever takes those orders, so they stay in the
queue. The strategies only look at the oldest 60 waiting orders, to keep a tick quick. After a few minutes all
60 were for shelves out of reach. New orders for good shelves came in behind them, and no robot ever saw them.
That is why a few bad shelves stopped every robot, and not only their own orders.

The runs were very slow too: every tick, all robots worked out bids for 60 orders they couldn't take.

### What I tried

- Only a warning in the editor. That was the first version. The fleet still stops, and a map from a file or in
  batch mode gets no warning at all.
- Not letting such a map run. Too strict: the rest of the map works fine, and you may want to try a map that is
  only half drawn.
- Leaving those orders out of the 60. The fleet would keep going, but the queue would still grow for ever, and
  every number about waiting would be wrong.
- What I did: no orders for shelves robots can't reach. The other shelves get those orders instead, so the order
  rate stays the same. The editor still warns, and only blocks Run if no shelf at all can be reached.

It is a safety net. A real warehouse wouldn't normally have a shelf that nobody can get to, so it is nearly always a
mistake made while drawing the map. A mistake like that shouldn't stop all the robots.

### How it works

When a run starts, the engine splits the map into areas that robots can drive between. A shelf can get orders if a
robot can pick up from it in an area with a packing station. The editor's warning uses the same code
(`engine/areas.cpp`), so the two always agree.

- **There is no "unreachable shelf" cell type.** Whether robots can reach a shelf depends on the walls and zones
  around it. A mark saved on the shelf would be wrong as soon as you move a wall, so it is worked out from the map.
- **Robots that break down don't change it.** Only the map counts. A broken robot can be in the way for a while, but
  it can be repaired; the shelf behind it is not out of reach for good.
- **Maps split into separate rooms** needed more. Only rooms with a robot in them get orders, and that is checked
  again during the run, because robots can be added or removed. A long queue in one room could also fill the 60 and
  stop the other room, so the limit is now per area. And a robot in a room without packing could pick up from a
  shelf in the wall and then hold the order for ever, so it gets none.

### Is an unreachable shelf the same as a no access zone?

For the simulation, yes. Robots can't enter either one, and neither gets orders. I replaced every unreachable shelf
with a no access zone on two maps (16 of 51 shelves, and 7 of 23) and ran both versions on the same seeds, with all
strategies, both ways to plan routes, and popular shelves on and off: the event logs were exactly the same in all
480 pairs of runs. An unreachable shelf doesn't take a place in the popularity ranking either.

The difference is what you see: it is drawn as a shelf, and the editor counts it as one and marks it as a problem.
So to block a place on purpose, use a no access zone.

### Left out for now

- No number for how many shelves are skipped. The editor's check already says it.
- Skipped shelves look like any other shelf on the Simulation tab. A special look comes later.

### Before and after

Deliveries in each of the first 10 minutes, nearest-robot strategy:

| Seed | Before | After |
|---|---|---|
| 42 | 27, 27, 31, 0, 0, 0, 0, 0, 0, 0 | 45, 50, 49, 51, 51, 50, 47, 52, 50, 50 |
| 43 | 35, 32, 30, 21, 0, 0, 0, 0, 0, 0 | 45, 50, 49, 52, 49, 50, 48, 50, 52, 50 |
| 44 | 26, 32, 36, 23, 0, 0, 0, 0, 0, 0 | 46, 49, 50, 49, 51, 49, 50, 50, 51, 50 |

| Seed 42, after 10 minutes | Before | After |
|---|---|---|
| Delivered | 85 | 495 |
| Orders waiting | 415 | 0 |
| Time to compute | 48 s | 0.2 s |

On maps where robots can reach every shelf nothing changed: 432 runs on the three built-in maps have exactly the
same event log as before.

---

## 16. One click can stop the whole fleet

**Seen in:** v1.5, while listing edge cases. **Fixed.**

| Before | After |
|---|---|
| ![A broken robot in the aisle, everything stands still](docs/devlog/manual-break-before.gif) | ![The same break, repaired after 30 seconds](docs/devlog/manual-break-after.gif) |

*Narrow aisle, 10 robots, seed 42, 50 orders/min. After 2 minutes I break the robot in the aisle.*

### Why

Clicking a robot breaks it. A robot that broke down at random was repaired after 30 seconds, but one you broke
yourself waited for another click. If it stood in the only way through, nobody could pass until then. In a demo, one
click in the wrong place was enough, and nothing on the screen said what to do.

### What I did

Both kinds of breakdown now use the same code, so a robot you break is repaired after the same time. The *Repair
time* slider works for both, also with random breakdowns off. Clicking a broken robot still fixes it at once.

### Before and after

Deliveries per minute on the Narrow aisle, with the break after minute 2:

| Seed | Before | After, repair time 30 s | After, repair time 120 s |
|---|---|---|---|
| 42 | 40, 47, 0, 0, 0, 0, 0, 0, 0, 0 | 40, 47, 28, 60, 50, 58, 53, 57, 49, 48 | 40, 47, 0, 0, 55, 61, 54, 52, 55, 58 |
| 43 | 43, 49, 0, 0, 0, 0, 0, 0, 0, 0 | 43, 49, 29, 56, 59, 52, 54, 51, 49, 52 | 43, 49, 0, 0, 57, 57, 56, 62, 58, 62 |
| 44 | 43, 47, 0, 0, 0, 0, 0, 0, 0, 0 | 43, 47, 33, 57, 62, 50, 49, 50, 53, 49 | 43, 47, 0, 0, 60, 61, 61, 57, 61, 57 |

A long repair still holds everybody up while it lasts. Runs where nobody breaks a robot by hand didn't change: 432
runs have exactly the same event log as before.

---

## 17. The full-page app made the text smaller, and zoom did nothing

**Seen in:** v1.5, right after the welcome screen. **Fixed:** v1.5, three columns of cards.

### What I saw

In the browser the app now fills the page, but the text on the cards was small, and zooming in with
<kbd>Ctrl</kbd> <kbd>+</kbd> changed nothing.

### Why

Everything is drawn at one scale: real pixels per layout pixel. It was the smallest of three numbers:
what the screen asks for (1.25 on a screen at 125%, times the zoom), window width / 1360, and window
height / 880. The last two make sure that all cards fit.

A browser window is wide and low: 1902 x 867 pixels here. So the height won, 867 / 880 = 0.985, and
whatever the screen or the zoom asked for was thrown away. Before the welcome screen the page let the
app be higher than the window and scrolled, which hid this: there it was 1.25.

### The fix

The limit was the height of the cards, while there was empty space left and right of the map. So in a
wide, low window the cards now stand in three columns instead of two. They need 608 pixels of height
instead of 822, and the scale can be 1.25 again. The zoom is now counted on top of that, and if it
makes the cards higher than the window, they scroll.

Browser window of 1902 x 867, screen at 125%:

| | Scale | Text on the cards | Map |
| --- | --- | --- | --- |
| Before the welcome screen (page scrolls) | 1.25 | 17 px | 860 px, not all in view |
| With the welcome screen | 0.985 | 13.4 px | 678 px |
| Three columns | 1.25 | 17 px | 672 px |
| The same, zoomed to 125% | 1.56 | 21 px | 606 px |

---

## 18. Dropping a map file on the window was refused

**Seen in:** v1.5, the Map editor on the desktop. **Fixed:** v1.6.

### What I saw

The Open screen said "Or drop a .txt map here". Dragging a file there from Windows Explorer showed the
"not allowed" sign, and letting go did nothing.

### Why

The app is a Linux program, and Windows shows its window through WSL. The app does ask for dropped
files, but that request never gets to Windows. With the app open, I asked Windows which windows accept
drops: Explorer and VS Code are on the list, the FleetForge window is not. So Windows refuses the file
before the app hears about it. For WSL this is an
[open request since 2021](https://github.com/microsoft/wslg/issues/84), and nothing in the app can change it.

I had only tested dropping by handing the app a file from a test program. That proved that the code after a drop
worked, not that a drop could happen.

### The fix

A click on the same place now opens a file window. Under WSL it is the normal Windows one, on Linux the one of
zenity or kdialog if that is installed. It is a separate program, and the app looks once per frame whether it has
answered, so the simulation goes on: the slowest frame with the file window open took 29 ms. The file name is
passed on as an argument and never becomes part of a command, so any name is safe.

The text on the Open screen now only offers what works: under WSL it no longer mentions dropping. In the
browser both work, as before.
