<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/logo/fleetforge-for-dark.svg">
    <img src="docs/logo/fleetforge-for-light.svg" alt="FleetForge" width="420">
  </picture>
</p>

<h3 align="center"><a href="https://trikzen.github.io/fleetforge/">▶ Try fleetforge in your browser</a></h3>

<p align="center">
  A warehouse robot fleet simulator, written in C++20.<br>
  Robots bid for orders, plan their routes together, and get measured to see which strategy really wins.
</p>

![Twenty robots delivering orders: the whole warehouse in 3D, following one robot, and from above](docs/demo.gif)

- **Up to 30 robots, live:** switch strategies, break robots and trigger a rush hour while it runs, in 2D or 3D.
- **Measured, not guessed:** a batch tool runs hundreds of seeded simulations, and Python compares them with 95% confidence intervals.
- **Runs anywhere:** the same C++ code is a desktop app and a WebAssembly page. 232 automated tests run before every deploy.

**Built with** C++20, raylib, WebAssembly (Emscripten), CMake, GoogleTest, GitHub Actions, and Python (pandas, SciPy, matplotlib).

## Results

Two questions, each tested on 30 seeds: **who should get each order**, and **how should robots share the floor?**

### Matching all orders at once beats handing them out one by one

![Deliveries per minute and average wait for three strategies, as more orders come in](docs/results/strategies.png)

*Big warehouse, 10 robots, cooperative A\*. Each point is the average of 30 runs of 20 simulated minutes.*

While the fleet can keep up, the strategy hardly matters. At **90 orders per minute** it does:

| Strategy | Delivered per minute | Average wait |
| --- | --- | --- |
| Nearest robot | 84.0 | 42 s |
| Auction, one order at a time | 83.8 | 43 s |
| **Global auction, all orders at once** | **89.3** | **9 s** |

Every strategy gets exactly the same orders, so runs can be compared pair by pair. The global auction
delivered more than nearest robot in **30 out of 30** pairs, by 5.3 orders per minute on average
(95% confidence interval 5.1 to 5.6).

### Planning together stops traffic jams

![Deliveries per minute for plain and cooperative A*, with 5 to 30 robots](docs/results/pathfinding.png)

*Small shop, auction, 150 orders per minute.*

With 30 robots in a small shop, robots that plan alone get stuck behind each other: 98 deliveries per
minute on average, and only 11 in the worst run. Robots that plan together deliver **150 per minute in
every run**, which is every order that comes in.

## How it works

- **Who gets the order?** Each free robot bids its real route length, plus a penalty for traffic on the
  way. The global auction matches all waiting orders and robots together with the **Hungarian algorithm**.
- **One order per trip, or several?** With *Batch orders* on, a robot that has just picked something up can fetch
  more before it drives to the packing station. At 150 orders per minute, 10 robots then deliver 149 per
  minute instead of 100 (big warehouse, global auction, at most 3 orders per trip, 30 seeds).
- **How do they get there?** With **cooperative A\***, robots reserve cells up to 16 ticks ahead, so no two
  want the same cell at the same time. Where it gets too crowded to plan, they push each other out of the way (**PIBT**).
- **What can go wrong?** Batteries, random breakdowns and slow steps can each be switched on.
- **Can they plan ahead?** A **Kalman filter** per shelf estimates demand, and idle robots wait near busy
  shelves. Orders are delivered about 1.8 seconds (30%) sooner when the fleet has time to spare.
- **Can you trust the numbers?** The time step is fixed and all randomness is seeded, so every run can be
  replayed exactly. The engine has no graphics code, so the app, tests and batch tool all run the same simulation.

## Analytics

The Analytics tab charts the run you are watching: deliveries, waiting time, orders per trip,
busy robots, traffic jams, and which shelves are most popular.

![The Analytics tab with batching on: deliveries, waiting time, orders per trip, busy robots, jams and popular shelves](docs/analytics.png)

**Compare runs** answers "what if?" questions. Change a setting, press *Run*, and 20 simulated minutes play in the
background. Tick up to three runs to see them on the same charts, with the differences side by side.
*Run 10 seeds* averages out luck, and *Export CSV* saves the ticked runs in one file, with a row per seed.

![Compare runs: the global auction against nearest robot, on the same 10 seeds](docs/compare-runs.png)

## Map editor

Draw your own warehouse with a brush, lines, boxes or fill, then press *Run this map* to watch robots work in it.
While you draw, it checks for problems, such as shelves that robots can't reach.

![The Map editor, with a small warehouse and a no access zone](docs/map-editor.png)

**A map is just a text file**, with one character per cell. This is the warehouse from the screenshot:

```
########################
#......................#
#..SS..SS..SS..SS..SS..#
#..SS..SS..SS..SS..SS..#
#..SS..SS..SS..SS..SS..#
#......................#
C......................C
C......................C
#..SS..SS..XX..SS..SS..#
#..SS..SS..XX..SS..SS..#
#..SS..SS..XX..SS..SS..#
#......................#
#PPPPPPPPPPPPPPPPPPPPPP#
########################
```

`#` wall · `.` floor · `S` shelf · `P` packing station · `C` charger · `X` no access

You can make one in the editor or in any text editor, and open it in the app.

## What I learned

The [dev log](DEVLOG.md) has 18 problems I ran into, with GIFs and numbers from before and after. Three favourites:

- [**A 39% win that was really a bug.**](DEVLOG.md#2-the-auction-only-wins-when-the-fleet-is-overloaded) The auction looked amazing until I fixed the traffic jams that were holding back its rival.
- [**The comparison wasn't fair.**](DEVLOG.md#8-the-same-orders-for-every-strategy) Faster fleets were quietly getting different orders, so I gave orders their own random generator.
- [**The peak that wasn't there.**](DEVLOG.md#10-slow-steps-forecasting-and-a-stress-test-peak-that-wasnt) A stress test found the "best" fleet size, but it was only measuring a queue running out.

## Build and run

You only need this to work on the code. You need CMake 3.24+ and a C++20 compiler; raylib and GoogleTest download themselves.

```
cmake -S . -B build && cmake --build build -j4
./build/app                 # the app
ctest --test-dir build      # the tests
```

<details>
<summary>Linux packages, browser build, and repeating the experiments</summary>

**Linux packages for raylib:** `libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libgl1-mesa-dev`

**Browser build**, with the [Emscripten SDK](https://emscripten.org/docs/getting_started/downloads.html) active:

```
emcmake cmake -S . -B build-web && cmake --build build-web -j4
python3 -m http.server 8000 --directory build-web    # open http://localhost:8000
```

**Experiments:** one CSV row per run, then a paired comparison by seed. `./build/batch --help` lists all options.

```
./build/batch --pathfinding cooperative --robots 10 --rates 60,90,120 --seeds 1-30 --out results/demo.csv
python3 -m venv .venv && .venv/bin/pip install -r analysis/requirements.txt
.venv/bin/python analysis/compare.py results/demo.csv --vary strategy --a global --b nearest
```

</details>

## Project structure

<details>
<summary><b>Folders and files</b></summary>

```text
fleetforge/
├── engine/                     the simulation itself, with no graphics code
│   ├── simulation.cpp          one step: orders, assignment, moves, batteries
│   ├── pathfinding.cpp         A*
│   ├── fleet_planner.cpp       cooperative A* and PIBT
│   ├── min_cost_matching.cpp   the Hungarian algorithm
│   ├── batching.cpp            several orders per trip
│   └── strategies/             nearest robot, auction, global auction
├── estimation/                 the Kalman filter
├── loaders/                    turns a .txt file into a map
├── maps/                       the three built-in warehouses
├── render/                     2D drawing, and 3D in render/3d/
├── editor/                     the map editor: logic, screens and its tests
├── apps/
│   ├── app/                    the app: control panel, charts, compare page
│   └── batch/                  the command-line tool for many runs
├── analysis/                   Python statistics and graphs
├── tests/                      GoogleTest tests
├── web/                        the page around the browser version
├── assets/                     fonts and shaders
└── docs/                       images for this README and the dev log
```

</details>

## Limitations

- **Simple driving:** robots don't speed up, brake or take time to turn.
- **Instant picking and packing:** real robots and packers need time for both.
- **All orders are the same:** they have no size, weight or deadline.
- **Good routes, not perfect ones:** cooperative A\* plans robots one after another, so it can miss the best plan for the whole fleet.
- **Crowds can still freeze with plain A\*:** that is why cooperative A\* is the default.

## Future plans

- **Drones (v2.0), the big one:** a second scenario, where drones deliver across a city. They deal with wind, limited battery and noisy GPS, which a Kalman filter cleans up.
- **Conflict-Based Search:** a third way to plan routes, to see how close cooperative A\* gets to the best possible answer.
- **Order sizes, weights and deadlines:** a robot takes many small orders or a few big ones, and late orders count against a strategy.
- **Picking and packing time:** so strategies also have to deal with busy packing stations.
- **Layout optimizer:** try thousands of shelf layouts and show which one delivers the most.

## Changelog

| Version | What changed |
| --- | --- |
| **v1.7** | Robots can carry several orders per trip, and the runs you compare can be exported to CSV |
| **v1.6** | Realistic warehouse in 2D and 3D, with day and night and a camera that follows a robot |
| **v1.5** | Map editor to draw your own warehouse, and a welcome screen |
| **v1.4** | Live charts, and saved runs to compare side by side |
| **v1.3** | Batch mode and paired statistics, slow steps, and demand forecasting |
| **v1.2** | Cooperative A\*, the global auction, batteries and random breakdowns |
| **v1.1** | Control panel, light and dark themes, and three maps |
| **v1.0** | Nearest robot against auction, and the first browser build |
| **v0.4** | Event log, and right-of-way rules that end the first deadlocks |
| **v0.3** | Orders, and a fleet of 10 robots to deliver them |
| **v0.2** | One robot finds its way with A\* |
| **v0.1** | A warehouse loaded from a text file |

---

FleetForge grew out of [PathForge](https://github.com/trikzen/pathforge), my earlier path-planning simulator for a single robot.
Code is under the [MIT licence](LICENSE). Text is set in [JetBrains Mono](https://github.com/JetBrains/JetBrainsMono) (SIL Open Font License).
