# FleetForge

A multi-agent task allocation engine in C++20. Ten warehouse robots plan their routes with A*,
win orders in an auction, and get out of each other's way. It is drawn with raylib and also
compiled to WebAssembly to run in the browser.

FleetForge grew out of an earlier project of mine, [**PathForge**](https://github.com/trikzen/pathforge), a 2D robot path-planning
simulation in Python. PathForge was the first version of the idea: one robot finding its way
on a grid. FleetForge takes it further, to a whole fleet sharing a warehouse, rewritten in C++
with an engine built to compare strategies.

![Ten robots picking and delivering orders in the big warehouse](docs/demo.gif)

**Live demo:** coming soon on GitHub Pages.

## The first result

The point of the project: try several strategies for handing out orders, and show with numbers
which one wins and why.

When the small shop gets more orders than the fleet can handle, the **auction gets 12% more
orders through** than giving each order to the nearest robot (300 orders/min, 10 seeds,
60 simulated minutes: 17,793 vs 15,831 delivered).

It is not a free win. Below capacity, both strategies deliver everything, and on the big
warehouse the auction gains nothing at any load. And traffic rules mattered more than either:
an early version showed a 39% win, but most of it came from nearest-robot getting stuck in
traffic jams. Fixing the jams gave nearest-robot 39% more deliveries by itself.
[DEVLOG.md](DEVLOG.md) has the measurements and the reasons.

## How it works

- **A\* pathfinding** on a grid map loaded from a text file (`#` wall, `S` shelf, `.` floor, `P` packing station).
- **Auction-based task allocation:** every free robot bids its cost for an order (the real route
  length plus a penalty for robots in the way), and the lowest bid wins. Nearest-robot is the baseline.
- **Collision handling:** a robot waits if its next cell is taken. With a yield rule, idle robots
  step aside and only one robot of a head-on pair gives way. Without it, the fleet froze
  ([before and after GIFs](DEVLOG.md#1-robots-freeze-head-on-fixed-in-v04-by-the-yield-rule)).
- **Deterministic:** fixed time step and one seeded random generator, so every run can be replayed exactly.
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

The panel on the right sets the speed, number of robots, order rate, strategy, map and theme
(light or dark). It can also dump 100 orders at once or break a robot. Clicking a robot breaks
it too, and clicking it again fixes it.

Keys: <kbd>Space</kbd> pause, <kbd>1</kbd> to <kbd>4</kbd> speed 1×/5×/20×/max, <kbd>S</kbd> switch strategy, <kbd>T</kbd> switch theme.

Browser build, with the [Emscripten SDK](https://emscripten.org/docs/getting_started/downloads.html):

```
source ~/emsdk/emsdk_env.sh
emcmake cmake -S . -B build-web
cmake --build build-web -j
python3 -m http.server 8000 --directory build-web    # then open http://localhost:8000
```
