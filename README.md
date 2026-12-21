# FleetForge

A multi-agent task allocation engine in C++20. Ten warehouse robots win orders in an auction,
plan their routes with A*, and get out of each other's way. How orders are handed out and how
routes are planned can both be switched while it runs, to see what difference it makes. It is
drawn with raylib and also compiled to WebAssembly to run in the browser.

FleetForge grew out of an earlier project of mine, **PathForge**, a 2D robot path-planning
simulation in Python. PathForge was the first version of the idea: one robot finding its way
on a grid. FleetForge takes it further, to a whole fleet sharing a warehouse, rewritten in C++
with an engine built to compare strategies.

![Ten robots picking and delivering orders in the big warehouse](docs/demo.gif)

**Live demo:** coming soon on GitHub Pages.

## The first result

The point of the project: try several strategies for handing out orders, and show with numbers
which one wins and why.

When the small shop gets far more orders than the fleet can handle, the **auction gets 7% more
orders through** than giving each order to the nearest robot (600 orders/min, 10 robots,
10 seeds, 60 simulated minutes: 453 vs 424 delivered per minute).

It is not a free win. Below capacity, both strategies deliver everything, and on the big
warehouse the auction gains nothing at any load. **How robots share the floor matters much
more.** With 30 robots in the small shop, switching from plain A\* with right-of-way rules to
cooperative A\* takes it from 61 to 150 deliveries per minute, which is every order that came in
(10 seeds, 60 simulated minutes). An early version even showed a 39% win for the auction, but most of that came from
nearest-robot getting stuck in traffic jams.
[DEVLOG.md](DEVLOG.md) has the measurements and the reasons.

## How it works

- **Two ways to plan routes**, switchable during a run:
  - **Cooperative A\*** (the default): the whole fleet plans together, 16 ticks ahead. Each robot
    reserves its cells for the exact ticks it needs them, and the next robot plans around that,
    so they never meet on a cell. Where it is too crowded for that, they push each other out of
    the way, most important robot first (PIBT).
  - **Plain A\***: each robot plans the shortest route as if it were alone. When two meet,
    right-of-way rules decide who steps aside. Just as good with room to spare, but crowded
    fleets can freeze ([GIFs of both](DEVLOG.md#4-planning-together-replaces-the-yield-rule)).
- **Maps** are text files (`#` wall, `S` shelf, `.` floor, `P` packing station).
- **Auction-based task allocation:** every free robot bids its cost for an order (the real route
  length plus a penalty for robots in the way), and the lowest bid wins. Nearest-robot is the baseline.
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

The panel on the right sets the speed, number of robots, order rate, strategy, pathfinding, map
and theme (light or dark). It can also dump 100 orders at once or break a robot. Clicking a robot breaks
it too, and clicking it again fixes it.

Keys: <kbd>Space</kbd> pause, <kbd>1</kbd> to <kbd>4</kbd> speed 1×/5×/20×/max, <kbd>S</kbd> switch strategy, <kbd>P</kbd> switch pathfinding, <kbd>T</kbd> switch theme.

Browser build, with the [Emscripten SDK](https://emscripten.org/docs/getting_started/downloads.html):

```
source ~/emsdk/emsdk_env.sh
emcmake cmake -S . -B build-web
cmake --build build-web -j
python3 -m http.server 8000 --directory build-web    # then open http://localhost:8000
```
