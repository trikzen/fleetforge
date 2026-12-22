// Batch mode: many seeded runs with no window, one CSV row per run. Run from the project root:
//
//   ./build/batch --strategies nearest,auction,global --pathfinding plain,cooperative
//                 --maps maps/small_shop.txt --robots 10 --rates 50,100 --seeds 1-100
//
// Every list option takes comma-separated values, and every combination is run on every seed.
// --help lists all options. Results go to results/ (git-ignored); Python reads them (v1.3 step 4).
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <mutex>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "engine/config.hpp"
#include "engine/run_stats.hpp"
#include "engine/simulation.hpp"
#include "engine/warehouse_scenario.hpp"
#include "loaders/text_map_loader.hpp"

namespace {

using namespace ff;

// One run to do: everything that can differ between rows of the CSV.
struct Setup {
    std::size_t mapIndex = 0;
    StrategyKind strategy = StrategyKind::NearestRobot;
    PathfindingKind pathfinding = PathfindingKind::Cooperative;
    bool battery = false;
    bool breakdowns = false;
    bool popular = false;
    double skew = 0;  // only used when popular is on
    bool travel = false;
    int slowPercent = 0;  // only used when travel is on
    bool forecast = false;
    int robots = 0;
    double ordersPerMinute = 0;
    std::uint32_t seed = 0;
};

struct Result {
    RunStats stats;
    double msPerTick = 0;
    std::string error;  // filled if the run threw, e.g. more robots than the map has room for
};

// What the command line asked for. The defaults come from Config, so they match the app.
struct Options {
    std::vector<std::string> maps;
    std::vector<StrategyKind> strategies{kAllStrategies.begin(), kAllStrategies.end()};
    std::vector<PathfindingKind> pathfinding{PathfindingKind::PlainAStar,
                                             PathfindingKind::Cooperative};
    std::vector<bool> battery{false};
    std::vector<bool> breakdowns{false};
    std::vector<bool> popular{false};
    std::vector<double> skews;
    std::vector<bool> travel{false};
    std::vector<int> slowPercents;
    std::vector<bool> forecast{false};
    std::vector<int> robots;
    std::vector<double> rates;
    std::uint32_t firstSeed = 1;
    std::uint32_t lastSeed = 10;
    double minutes = 0;
    int planAttempts = 0;
    unsigned threads = 1;
    std::string out;
};

const char* nameOf(StrategyKind kind) {
    switch (kind) {
        case StrategyKind::NearestRobot:  return "nearest";
        case StrategyKind::Auction:       return "auction";
        case StrategyKind::GlobalAuction: return "global";
    }
    return "?";
}

const char* nameOf(PathfindingKind kind) {
    return kind == PathfindingKind::PlainAStar ? "plain" : "cooperative";
}

// "a,b,c" → {"a", "b", "c"}
std::vector<std::string> splitList(const std::string& text) {
    std::vector<std::string> parts;
    std::stringstream stream(text);
    std::string part;
    while (std::getline(stream, part, ',')) {
        if (!part.empty()) {
            parts.push_back(part);
        }
    }
    return parts;
}

// Turns each piece of "a,b,c" into a value with `parse`, which throws on a bad one.
// A template: the compiler writes one version of this function for each T it is used with,
// like a macro in C, but type-checked.
template <typename T, typename Parse>
std::vector<T> parseList(const std::string& text, Parse parse) {
    std::vector<T> values;
    for (const std::string& part : splitList(text)) {
        values.push_back(parse(part));
    }
    if (values.empty()) {
        throw std::invalid_argument("empty list: '" + text + "'");
    }
    return values;
}

StrategyKind parseStrategy(const std::string& s) {
    for (const StrategyKind kind : kAllStrategies) {
        if (s == nameOf(kind)) {
            return kind;
        }
    }
    throw std::invalid_argument("unknown strategy '" + s + "' (nearest, auction, global)");
}

PathfindingKind parsePathfinding(const std::string& s) {
    if (s == "plain") return PathfindingKind::PlainAStar;
    if (s == "cooperative") return PathfindingKind::Cooperative;
    throw std::invalid_argument("unknown pathfinding '" + s + "' (plain, cooperative)");
}

bool parseOnOff(const std::string& s) {
    if (s == "on") return true;
    if (s == "off") return false;
    throw std::invalid_argument("expected on or off, got '" + s + "'");
}

void printHelp(const Config& config) {
    std::cout <<
        "Usage: batch [options]   (run from the project root)\n"
        "Lists are comma-separated; every combination runs on every seed.\n"
        "  --maps PATHS          map files            (default: " << config.maps[static_cast<std::size_t>(config.startMap)].path << ")\n"
        "  --strategies LIST     nearest,auction,global (default: all)\n"
        "  --pathfinding LIST    plain,cooperative    (default: both)\n"
        "  --robots LIST         robot counts         (default: " << config.robotCount << ")\n"
        "  --rates LIST          orders per minute    (default: " << config.ordersPerMinute << ")\n"
        "  --battery LIST        off,on               (default: off)\n"
        "  --breakdowns LIST     off,on               (default: off)\n"
        "  --popular LIST        off,on: popular shelves (default: off)\n"
        "  --skew LIST           how lopsided, with popular on (default: " << config.shelfSkew << ")\n"
        "  --travel LIST         off,on: variable travel times (default: off)\n"
        "  --slow LIST           % of steps that are slow, with travel on (default: " << config.slowStepPercent << ")\n"
        "  --forecast LIST       off,on: idle robots wait at busy shelves (default: off)\n"
        "  --seeds A-B           seed range           (default: 1-10)\n"
        "  --minutes N           simulated minutes per run (default: " << config.batchMinutes << ")\n"
        "  --plan-attempts N     cooperative A* orders to try; 0 = push only, fastest (default: " << config.planAttempts << ")\n"
        "  --threads N           runs at the same time (default: half the CPU cores)\n"
        "  --out FILE            CSV file (default: results/batch.csv)\n";
}

Options parseOptions(int argc, char** argv, const Config& config) {
    Options options;
    options.maps = {config.maps[static_cast<std::size_t>(config.startMap)].path};
    options.robots = {config.robotCount};
    options.rates = {config.ordersPerMinute};
    options.skews = {config.shelfSkew};
    options.slowPercents = {config.slowStepPercent};
    options.minutes = config.batchMinutes;
    options.planAttempts = config.planAttempts;
    options.threads = std::max(1u, std::thread::hardware_concurrency() / 2);
    options.out = "results/batch.csv";

    for (int i = 1; i < argc; ++i) {
        const std::string flag = argv[i];
        if (flag == "--help" || flag == "-h") {
            printHelp(config);
            std::exit(0);
        }
        if (i + 1 >= argc) {
            throw std::invalid_argument(flag + " needs a value");
        }
        const std::string value = argv[++i];
        if (flag == "--maps") {
            options.maps = splitList(value);
        } else if (flag == "--strategies") {
            options.strategies = parseList<StrategyKind>(value, parseStrategy);
        } else if (flag == "--pathfinding") {
            options.pathfinding = parseList<PathfindingKind>(value, parsePathfinding);
        } else if (flag == "--robots") {
            options.robots = parseList<int>(value, [](const std::string& s) { return std::stoi(s); });
        } else if (flag == "--rates") {
            options.rates = parseList<double>(value, [](const std::string& s) { return std::stod(s); });
        } else if (flag == "--battery") {
            options.battery = parseList<bool>(value, parseOnOff);
        } else if (flag == "--breakdowns") {
            options.breakdowns = parseList<bool>(value, parseOnOff);
        } else if (flag == "--popular") {
            options.popular = parseList<bool>(value, parseOnOff);
        } else if (flag == "--skew") {
            options.skews = parseList<double>(value, [](const std::string& s) { return std::stod(s); });
        } else if (flag == "--travel") {
            options.travel = parseList<bool>(value, parseOnOff);
        } else if (flag == "--slow") {
            options.slowPercents = parseList<int>(value, [](const std::string& s) { return std::stoi(s); });
        } else if (flag == "--forecast") {
            options.forecast = parseList<bool>(value, parseOnOff);
        } else if (flag == "--seeds") {
            const std::size_t dash = value.find('-');
            options.firstSeed = static_cast<std::uint32_t>(std::stoul(value.substr(0, dash)));
            options.lastSeed = dash == std::string::npos
                                   ? options.firstSeed
                                   : static_cast<std::uint32_t>(std::stoul(value.substr(dash + 1)));
            if (options.lastSeed < options.firstSeed) {
                throw std::invalid_argument("seeds: the second number must not be smaller");
            }
        } else if (flag == "--minutes") {
            options.minutes = std::stod(value);
        } else if (flag == "--plan-attempts") {
            options.planAttempts = std::stoi(value);
        } else if (flag == "--threads") {
            options.threads = static_cast<unsigned>(std::max(1, std::stoi(value)));
        } else if (flag == "--out") {
            options.out = value;
        } else {
            throw std::invalid_argument("unknown option " + flag + " (try --help)");
        }
    }
    return options;
}

// Every combination, seeds innermost, so the rows for one setup sit together in the CSV.
std::vector<Setup> allSetups(const Options& o) {
    // The switches that can be on or off, with the settings that only matter when on: popular
    // shelves off is one setup, on is one per skew.
    std::vector<std::pair<bool, double>> demand;
    for (const bool popular : o.popular) {
        if (!popular) {
            demand.push_back({false, 0});
        } else {
            for (const double skew : o.skews) {
                demand.push_back({true, skew});
            }
        }
    }
    std::vector<std::pair<bool, int>> travel;  // the same for variable travel times
    for (const bool on : o.travel) {
        if (!on) {
            travel.push_back({false, 0});
        } else {
            for (const int percent : o.slowPercents) {
                travel.push_back({true, percent});
            }
        }
    }
    std::vector<Setup> setups;
    for (std::size_t m = 0; m < o.maps.size(); ++m)
        for (const int robots : o.robots)
            for (const double rate : o.rates)
                for (const bool battery : o.battery)
                    for (const bool breakdowns : o.breakdowns)
                        for (const auto& [popular, skew] : demand)
                            for (const auto& [slow, percent] : travel)
                                for (const bool forecast : o.forecast)
                                    for (const PathfindingKind pathfinding : o.pathfinding)
                                        for (const StrategyKind strategy : o.strategies)
                                            for (std::uint32_t seed = o.firstSeed;; ++seed) {
                                                Setup s;
                                                s.mapIndex = m;
                                                s.strategy = strategy;
                                                s.pathfinding = pathfinding;
                                                s.battery = battery;
                                                s.breakdowns = breakdowns;
                                                s.popular = popular;
                                                s.skew = skew;
                                                s.travel = slow;
                                                s.slowPercent = percent;
                                                s.forecast = forecast;
                                                s.robots = robots;
                                                s.ordersPerMinute = rate;
                                                s.seed = seed;
                                                setups.push_back(s);
                                                if (seed == o.lastSeed) {
                                                    break;  // not `seed <= last`: 4294967295 + 1 is 0
                                                }
                                            }
    return setups;
}

Result runOne(const Setup& setup, const Map& map, Config config, std::uint64_t ticks) {
    config.seed = setup.seed;
    config.robotCount = setup.robots;
    config.ordersPerMinute = setup.ordersPerMinute;
    config.strategy = setup.strategy;
    config.pathfinding = setup.pathfinding;
    config.battery = setup.battery;
    config.breakdowns = setup.breakdowns;
    config.popularShelves = setup.popular;
    if (setup.popular) {
        config.shelfSkew = setup.skew;
    }
    config.variableTravel = setup.travel;
    if (setup.travel) {
        config.slowStepPercent = setup.slowPercent;
    }
    config.forecasting = setup.forecast;

    Result result;
    try {
        Simulation sim(map, std::make_unique<WarehouseScenario>(), config);
        const auto start = std::chrono::steady_clock::now();
        for (std::uint64_t t = 0; t < ticks; ++t) {
            sim.step();
        }
        const std::chrono::duration<double, std::milli> took =
            std::chrono::steady_clock::now() - start;
        result.msPerTick = ticks > 0 ? took.count() / static_cast<double>(ticks) : 0;
        result.stats = summarize(sim.log(), ticks, config.ticksPerSecond, config.frozenAfterSeconds);
    } catch (const std::exception& e) {
        result.error = e.what();
    }
    return result;
}

void writeCsv(std::ostream& out, const Options& o, const std::vector<Setup>& setups,
              const std::vector<Result>& results) {
    out << "map,strategy,pathfinding,battery,breakdowns,popular_shelves,shelf_skew,"
           "variable_travel,slow_step_percent,forecasting,robots,orders_per_minute,seed,minutes,"
           "plan_attempts,created,delivered,deliveries_per_minute,mean_wait_s,max_wait_s,"
           "oldest_open_s,longest_gap_s,frozen,ms_per_tick,error\n";
    out << std::fixed;
    for (std::size_t i = 0; i < setups.size(); ++i) {
        const Setup& s = setups[i];
        const Result& r = results[i];
        const std::string mapName = std::filesystem::path(o.maps[s.mapIndex]).stem().string();
        out << mapName << ',' << nameOf(s.strategy) << ',' << nameOf(s.pathfinding) << ','
            << (s.battery ? "on" : "off") << ',' << (s.breakdowns ? "on" : "off") << ','
            << (s.popular ? "on" : "off") << ',';
        if (s.popular) {  // empty when off: the skew doesn't apply then
            out << std::setprecision(2) << s.skew;
        }
        out << ',' << (s.travel ? "on" : "off") << ',';
        if (s.travel) {
            out << s.slowPercent;
        }
        out << ',' << (s.forecast ? "on" : "off") << ','
            << s.robots << ',' << std::setprecision(1) << s.ordersPerMinute << ',' << s.seed
            << ',' << o.minutes << ',' << o.planAttempts << ',' << r.stats.created << ','
            << r.stats.delivered << ',' << std::setprecision(3) << r.stats.deliveriesPerMinute
            << ',' << r.stats.meanWaitSeconds << ',' << r.stats.maxWaitSeconds << ','
            << r.stats.oldestOpenSeconds << ',' << r.stats.longestGapSeconds << ','
            << (r.stats.frozen ? 1 : 0) << ',' << std::setprecision(4) << r.msPerTick << ','
            << r.error << '\n';  // error messages from the engine contain no commas
    }
}

}  // namespace

int main(int argc, char** argv) {
    const Config config;
    try {
        const Options options = parseOptions(argc, argv, config);

        std::vector<Map> maps;
        for (const std::string& path : options.maps) {
            maps.push_back(loadTextMap(path));
        }
        const std::vector<Setup> setups = allSetups(options);
        const auto ticks = static_cast<std::uint64_t>(options.minutes * 60 * config.ticksPerSecond);
        Config base = config;
        base.planAttempts = options.planAttempts;

        std::cerr << setups.size() << " runs of " << options.minutes << " simulated minutes, on "
                  << options.threads << " threads\n";

        // Each thread takes the next run number until none are left. Every run is independent
        // and writes only its own slot in `results`, so they don't need a lock; only the
        // progress line does. A run's numbers don't depend on which thread did it, so the CSV
        // is the same however many threads there are (except ms_per_tick, which is timing).
        std::vector<Result> results(setups.size());
        std::atomic<std::size_t> next{0};  // atomic: two threads can't take the same number
        std::atomic<std::size_t> done{0};
        std::mutex printing;
        {
            // jthread (C++20) joins by itself when it goes out of scope, so leaving this block
            // waits for every thread. With plain std::thread, forgetting join() ends the program.
            std::vector<std::jthread> workers;
            for (unsigned t = 0; t < options.threads; ++t) {
                workers.emplace_back([&] {
                    for (std::size_t i = next++; i < setups.size(); i = next++) {
                        results[i] = runOne(setups[i], maps[setups[i].mapIndex], base, ticks);
                        const std::size_t finished = ++done;
                        if (finished % 50 == 0 || finished == setups.size()) {
                            const std::lock_guard lock(printing);  // unlocks at the closing brace
                            std::cerr << "\r" << finished << " / " << setups.size() << std::flush;
                        }
                    }
                });
            }
        }
        std::cerr << '\n';

        const std::filesystem::path outPath(options.out);
        if (outPath.has_parent_path()) {
            std::filesystem::create_directories(outPath.parent_path());
        }
        std::ofstream file(outPath);
        if (!file) {
            throw std::runtime_error("can't write " + options.out);
        }
        writeCsv(file, options, setups, results);

        const auto failed = std::count_if(results.begin(), results.end(),
                                          [](const Result& r) { return !r.error.empty(); });
        std::cerr << "Wrote " << options.out;
        if (failed > 0) {
            std::cerr << " (" << failed << " runs failed, see the error column)";
        }
        std::cerr << '\n';
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "batch: " << e.what() << '\n';
        return 1;
    }
}
