# FleetForge

A multi-agent task allocation engine in C++20. Ten warehouse robots win orders in an auction,
plan their routes with A*, and get out of each other's way. How orders are handed out and how
routes are planned can both be switched while it runs, to see what difference it makes. It is
drawn with raylib and also compiled to WebAssembly to run in the browser.

FleetForge grew out of an earlier project of mine, [**PathForge**](https://github.com/trikzen/pathforge), a 2D robot path-planning
simulation in Python. PathForge was the first version of the idea: one robot finding its way
on a grid. FleetForge takes it further, to a whole fleet sharing a warehouse, rewritten in C++
with an engine built to compare strategies.

![Ten robots picking and delivering orders in the big warehouse](docs/demo.gif)

**Live demo:** https://trikzen.github.io/fleetforge/

## Results so far

The point of the project: try several strategies for handing out orders, and show with numbers
which one wins and why.

**Matching all orders and robots together beats handing out orders one by one.** In the big
warehouse with 10 robots and 90 orders per minute, just past what the other strategies can keep
up with:

| Strategy | Delivered per minute | Average wait | Longest wait |
| --- | --- | --- | --- |
| Nearest robot, order by order | 84.0 | 42 s | 85 s |
| Auction, order by order | 83.8 | 43 s | 87 s |
| **Global auction, all at once** | **89.3** | **9 s** | **35 s** |

Every strategy gets exactly the same orders on the same seed, so they can be compared seed by seed.
Over 30 seeds the global auction delivered more than nearest robot on **every one of them**: 5.3 more
per minute on average (95% confidence interval 5.1 to 5.6). At 120 orders per minute the gap is
15.2 (15.1 to 15.4). At 60 per minute, which every strategy can handle, there is no difference.

![Deliveries per minute for each strategy and pathfinding method](docs/results/deliveries.png)

![Per-seed difference, global auction minus nearest robot](docs/results/global-vs-nearest.png)

And 100 orders that come in at once are finished 15% sooner (64 s instead of 75 s). It is not a
free win: with fewer orders than the fleet can handle, all three do equally well, because there
is hardly ever more than one order to choose from.

**How robots share the floor matters just as much.** With 30 robots in the small shop, switching
from plain A\* with right-of-way rules to cooperative A\* takes it from 61 to 150 deliveries per
minute, which is every order that came in.

The strategy numbers above are 30 seeds of 20 simulated minutes, cooperative A\*, from
`./build/batch --robots 10 --rates 60,90,120 --seeds 1-30` and the scripts in `analysis/`.
Older numbers are averages over 10 or 20 seeds. [DEVLOG.md](DEVLOG.md) has the measurements, the
reasons, and the times a result turned out to be something else.

## How it works

- **Two ways to plan routes**, switchable during a run:
  - **Cooperative A\*** (the default): the whole fleet plans together, 16 ticks ahead. Each robot
    reserves its cells for the exact ticks it needs them, and the next robot plans around that,
    so they never meet on a cell. Where it is too crowded for that, they push each other out of
    the way, most important robot first (PIBT).
  - **Plain A\***: each robot plans the shortest route as if it were alone. When two meet,
    right-of-way rules decide who steps aside. Just as good with room to spare, but crowded
    fleets can freeze ([GIFs of both](DEVLOG.md#4-planning-together-replaces-the-yield-rule)).
- **Maps** are text files (`#` wall, `S` shelf, `.` floor, `P` packing station,
  `C` charging station, `X` no access zone: machinery, stacked boxes, any place robots may never go).
  Shelves that robots can't reach get no orders, and robots never start in a part that is cut off
  from the work.
- **Auction-based task allocation:** every free robot bids its cost for an order (the real route
  length plus a penalty for robots in the way), and the lowest bid wins. Nearest-robot is the baseline.
- **Global auction:** the same bids, but for all waiting orders at once, matched for the lowest
  total cost with the Hungarian algorithm. Orders that have waited longer count for more, so
  far-away ones aren't left behind.
- **Batteries**, if you switch them on: robots drain as they drive, and go to a charging station
  before they run out. Hover over a robot to see its battery, or show
  every robot's battery bar with *Battery bars* in the View menu. Then planning well matters earlier: with 10 robots and 75 orders per minute
  in the big warehouse, the global auction still delivers 74 a minute, and the other two 60.
- **Random breakdowns**, if you switch them on: a robot can break down while driving. It blocks its
  cell, its order goes to another robot, and it is repaired after 30 seconds
  (the *Often* and *Repair time* sliders set how often and how long). A robot you break yourself is
  repaired after the same time.
- **Variable travel times**, if you switch them on: some steps take longer (10% of steps by
  default, the *Slow* slider), so a trip's time is no longer certain. In the big warehouse at 90
  orders a minute this takes the fleet from 89 to 82 deliveries a minute; cooperative A\* still
  waits less than plain A\* on every seed.
- **Forecasting**, if you switch it on: the fleet estimates each shelf's orders per minute with a
  small Kalman filter per shelf, and idle robots go and wait next to the busiest shelves instead of
  where they finished. In the big warehouse with 10 robots and 30 to 60 orders a minute, orders are
  delivered about 1.8 seconds sooner (around 30%) on every one of 20 seeds.
- **Stress test** (a button): adds two robots at a time and measures deliveries per minute until
  more robots stop helping, then goes back to the best count and shows it. It keeps enough orders
  waiting that it measures the fleet, not the order rate. The narrow aisle peaks at 16 robots.
- **Deterministic:** fixed time step and seeded random generators, so every run can be replayed exactly. Orders have a generator of their own, so on the same seed every strategy and pathfinding method gets exactly the same orders.
- **Engine separate from drawing:** the engine is a library with no graphics. It records an event
  log that stats and exports read. Scenarios (the world's rules) and strategies are plug-ins.

## Build and run

Needs CMake 3.24+ and a C++20 compiler. raylib and GoogleTest are downloaded on the first build.
On Linux, raylib needs `libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libgl1-mesa-dev`.

```
cmake -S . -B build
cmake --build build -j
./build/app                  # run from the project root
ctest --test-dir build       # tests
```

The app opens on a welcome screen where you choose a scenario: the warehouse (click it or press <kbd>Enter</kbd>),
and later drones. Nothing runs until you do. Clicking the FleetForge name at the top left brings you back there; the run waits
and goes on where it was. The **?** at the top right shows what the app is and all the keys. The browser
version is the same app, filling the page.

The top bar has pause, a Reset button, the speed (with a Max button), live counters, and a sun or moon button for the light or dark theme. The map is on the left with a
legend under it, and the settings are on cards on the right, in two columns, or three where the window is wide and low: **Fleet** (robots, strategy, pathfinding),
**Orders** (order rate, popular shelves with their skew, a rush hour of 100 orders), **Map and seed** (type a seed or pick a random one),
**Things that go wrong** (batteries, variable travel times, random breakdowns, how long a repair takes,
break a robot) and
**Experiments** (the stress test). Forecasting is on the Fleet card. Popular shelves are drawn darker.
At the top right of the map, **View** opens a menu with how the map looks: realistic or flat, day or night shift, 3D quality,
brightness and battery bars. It stays open until you press *Hide*. The buttons next to it switch between **2D and 3D**. In 3D there are three cameras: *Free* (drag to
turn, right-drag, <kbd>Shift</kbd>-drag or the arrow keys to move, wheel or pinch to zoom; click *Free* again to see the
whole map), *Follow* a robot, and *Robot eye*, from its front. 3D needs OpenGL 3.3, or WebGL 2 in the browser. The top left shows
the frames per second. *3D quality* in the View menu is *Auto* at first: as good as still runs smoothly. *Low*, *Mid* and *High* keep it fixed.
*Brightness* makes the 3D view darker or lighter. Day and night each keep their own, and both start at 25%.
Drag the line between the map and the cards to make either one bigger, and double-click it to go back.
Clicking a robot breaks it, and clicking it again fixes it before its repair time is over. Most settings have a key too: the **?** lists them.

The **Analytics** tab has charts of the run you are watching, and a page to compare saved runs. *Run* and
*Run 10 seeds* play 20 simulated minutes of the current settings in the background, and *Export CSV* does
30 seeds and saves them as the same CSV as batch mode (in `results/`, or as a download in the browser).

The **Map editor** tab lets you draw your own warehouse: paint walls, shelves, packing stations, chargers and no access zones with
a brush, lines, boxes or fill, with undo. It checks the map while you draw (can robots reach every shelf?), and
*Run this map* starts a run on it. Maps are plain text files: *Save* puts them in `maps/saved/`, or downloads them in the browser, and
*Open* also takes a map from anywhere on your computer.

Text is set in [JetBrains Mono](https://github.com/JetBrains/JetBrainsMono) (SIL Open Font License,
`assets/fonts/OFL.txt`).

Keys: <kbd>Space</kbd> pause, <kbd>R</kbd> reset (tick 0, default settings; saved runs and the seed you picked stay), <kbd>1</kbd> to <kbd>4</kbd> speed 1×/5×/20×/max, <kbd>S</kbd> switch strategy, <kbd>P</kbd> switch pathfinding, <kbd>B</kbd> batteries on or off, <kbd>K</kbd> random breakdowns on or off, <kbd>H</kbd> popular shelves on or off, <kbd>V</kbd> variable travel times on or off, <kbd>F</kbd> forecasting on or off, <kbd>T</kbd> light or dark theme, <kbd>L</kbd> realistic look on or off (on: the warehouse from above with boxes on its racks; off: plain squares), <kbd>N</kbd> day or night shift in the realistic look, <kbd>M</kbd> 2D or 3D map, <kbd>C</kbd> next camera in 3D, <kbd>Tab</kbd> follow the next robot in 3D, <kbd>F11</kbd> full screen (<kbd>Esc</kbd> to leave it; in the browser, use the button at the top right). <kbd>Esc</kbd> also closes the **?** card. On the welcome screen only the theme, look and full screen keys work. On the Map editor tab <kbd>1</kbd> to <kbd>6</kbd> pick what to paint, and <kbd>Ctrl</kbd>+<kbd>Z</kbd> and <kbd>Ctrl</kbd>+<kbd>Y</kbd> undo and redo. A bigger window gives the map and the charts more room, and with space to spare the text grows a little too. In the browser, zoom (<kbd>Ctrl</kbd> with <kbd>+</kbd>, <kbd>-</kbd> or the mouse wheel) makes everything bigger or smaller; cards that no longer fit can be scrolled.

Batch mode runs many simulations with no window and writes one CSV row per run (to `results/`):

```
./build/batch --strategies nearest,auction,global --pathfinding plain,cooperative \
              --robots 20 --rates 100 --seeds 1-20 --out results/demo.csv
./build/batch --help         # all options
```

Every combination of the lists runs on every seed. On the same seed every setup gets exactly the same
orders, so two setups can be compared run by run. Each row has deliveries per minute, mean and
longest order-to-delivery time, the oldest order still waiting, the longest time without a delivery,
whether the fleet froze, and computing time per tick.

The analysis is in Python (pandas, SciPy, matplotlib) and only reads the CSV files:

```
python3 -m venv .venv && .venv/bin/pip install -r analysis/requirements.txt
.venv/bin/python analysis/compare.py results/demo.csv --vary strategy --a global --b nearest
.venv/bin/python analysis/overview.py results/demo.csv --chart docs/results/deliveries.png
.venv/bin/python -m pytest analysis   # tests for the statistics
```

`compare.py` pairs the runs by seed and gives, for each group of other settings, how often A did
better, the mean difference and its 95% confidence interval; `--chart` saves a histogram of the
per-seed differences. `overview.py` gives the mean and spread of every strategy and pathfinding method.

Browser build, with the [Emscripten SDK](https://emscripten.org/docs/getting_started/downloads.html):

```
source ~/emsdk/emsdk_env.sh
emcmake cmake -S . -B build-web
cmake --build build-web -j
python3 -m http.server 8000 --directory build-web    # then open http://localhost:8000
```
