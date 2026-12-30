#include "apps/app/saved_runs.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <utility>

namespace ff {

namespace {

std::string shortNumber(double value) {
    char text[32];
    std::snprintf(text, sizeof text, "%.4g", value);  // no zeros at the end: 50, 0.8
    return text;
}

// "a, b, c"
void append(std::string& list, const std::string& item) {
    list += (list.empty() ? "" : ", ") + item;
}

}  // namespace

std::vector<SettingText> settingsOf(const RunSummary& run) {
    const Config& c = run.config;
    const std::string robots = std::to_string(c.robotCount) + (c.robotCount == 1 ? " robot" : " robots");
    const std::string rate = shortNumber(c.ordersPerMinute);
    const std::string path = kPathfindingNames[static_cast<std::size_t>(c.pathfinding)];
    const std::string map = c.maps[static_cast<std::size_t>(c.startMap)].name;
    const bool several = run.seeds.size() > 1;
    const std::string seed =
        several ? "seeds " + std::to_string(run.seeds.front().seed) + " to " +
                      std::to_string(run.seeds.back().seed)
                : "seed " + std::to_string(c.seed);
    const std::string seedInName = several ? std::to_string(run.seeds.size()) + " seeds" : seed;
    const std::string length = shortNumber(std::round(run.minutes * 10) / 10) + " min";
    const std::string perHour =
        std::to_string(std::lround(3600 * c.ticksPerSecond / c.stepsBetweenBreakdowns)) + "/h";
    const std::string repair = std::to_string(std::lround(c.repairTicks / c.ticksPerSecond)) + " s";
    const std::string skew = shortNumber(c.shelfSkew);
    const std::string slow = std::to_string(c.slowStepPercent) + "%";
    const std::string rushes = std::to_string(run.rushHours.size());

    // A switch and the sliders under it are one setting: with it off, the sliders do nothing.
    const auto toggle = [](const std::string& what, bool on, const std::string& details,
                           const std::string& name) {
        return on ? SettingText{what, details, name, true}
                  : SettingText{what, "no " + name, "no " + name, false};
    };
    return {
        {"Map", map, map, true},
        {"Robots", robots, robots, true},
        {"Strategy", kStrategyNames[static_cast<std::size_t>(c.strategy)], "", true},
        {"Pathfinding", path, path, true},
        {"Order rate", rate + " orders per min", rate + "/min", true},
        toggle("Battery", c.battery, "battery", "battery"),
        toggle("Breakdowns", c.breakdowns, "breakdowns " + perHour + " (repair " + repair + ")",
               "breakdowns"),
        toggle("Popular shelves", c.popularShelves, "popular shelves (skew " + skew + ")",
               "popular shelves"),
        toggle("Travel times", c.variableTravel, "slow steps " + slow, "slow steps"),
        toggle("Forecasting", c.forecasting, "forecasting", "forecasting"),
        toggle("Batch orders", c.batching,
               "batching (max " + std::to_string(c.ordersPerTrip) + " per trip)", "batching"),
        toggle("Rush hours", !run.rushHours.empty(), rushes + "x rush hour", "rush hour"),
        {"Seed", seed, seedInName, true},
        {"Length", length, "", true},
    };
}

SeedResult totalsOf(const RunSummary& run) {
    SeedResult totals;
    totals.seed = run.config.seed;
    totals.stats = run.stats;
    totals.busyShare = run.busyShare;
    totals.jamsPerMinute = run.minutes > 0 ? run.jams / run.minutes : 0;
    return totals;
}

double spreadOf(const RunSummary& run, double (*number)(const SeedResult& seed)) {
    const double count = static_cast<double>(run.seeds.size());
    if (count < 2) {
        return 0;
    }
    double sum = 0;
    for (const SeedResult& seed : run.seeds) {
        sum += number(seed);
    }
    double squares = 0;
    for (const SeedResult& seed : run.seeds) {
        squares += (number(seed) - sum / count) * (number(seed) - sum / count);
    }
    return std::sqrt(squares / (count - 1));
}

Comparison compareRuns(const std::vector<const SavedRun*>& runs) {
    Comparison result;
    if (runs.empty()) {
        return result;
    }
    std::vector<std::vector<SettingText>> settings;
    for (const SavedRun* run : runs) {
        settings.push_back(settingsOf(run->summary));
    }
    // Which settings decide what orders come in, so whether the runs had the same work to do.
    bool sameSeed = true;
    bool sameMap = true;
    bool sameLength = true;
    const bool sameCount = std::all_of(runs.begin(), runs.end(), [&](const SavedRun* run) {
        return run->summary.seeds.size() == runs.front()->summary.seeds.size();
    });
    for (std::size_t i = 0; i < settings[0].size(); ++i) {
        const SettingText& first = settings[0][i];
        const bool same = std::all_of(settings.begin(), settings.end(), [&](const auto& run) {
            return run[i].value == first.value;
        });
        if (!same) {
            append(result.different, first.what);
            sameSeed = sameSeed && first.what != "Seed";
            sameMap = sameMap && first.what != "Map";
            sameLength = sameLength && first.what != "Length";
        } else if (first.worthSaying) {
            append(result.same, first.value);
        }
    }
    if (!sameMap) {
        result.notes.push_back("Different maps: the numbers can't be compared one to one.");
    } else if (!sameCount) {
        result.notes.push_back("An average of several seeds next to a single run: that one may be lucky.");
    } else if (!sameSeed) {
        result.notes.push_back("Different seeds: the orders differ too, so part of this is luck.");
    }
    if (!sameLength) {
        result.notes.push_back("The runs aren't equally long.");
    }
    // The list marks which one; names can be too long to repeat here.
    if (std::any_of(runs.begin(), runs.end(),
                    [](const SavedRun* run) { return run->summary.changedDuringRun; })) {
        result.notes.push_back("Settings were changed during a run.");
    }
    return result;
}

SavedRun* SavedRuns::find(int id) {
    const auto it =
        std::find_if(runs_.begin(), runs_.end(), [id](const SavedRun& run) { return run.id == id; });
    return it == runs_.end() ? nullptr : &*it;
}

// The strategy, and what else is different from the oldest run in the list: "Global, 20 robots".
std::string SavedRuns::nameFor(const RunSummary& summary) const {
    std::string name = kStrategyNames[static_cast<std::size_t>(summary.config.strategy)];
    if (!runs_.empty()) {
        const std::vector<SettingText> mine = settingsOf(summary);
        const std::vector<SettingText> oldest = settingsOf(runs_.front().summary);
        for (std::size_t i = 0; i < mine.size(); ++i) {
            if (mine[i].value != oldest[i].value && !mine[i].inName.empty()) {
                append(name, mine[i].inName);
            }
        }
    }
    const auto taken = [this](const std::string& wanted) {
        return std::any_of(runs_.begin(), runs_.end(),
                           [&](const SavedRun& run) { return run.name == wanted; });
    };
    if (!taken(name)) {
        return name;
    }
    // The number goes in front, where it isn't lost when a long name is cut off.
    int number = 2;
    while (taken("#" + std::to_string(number) + " " + name)) {
        ++number;
    }
    return "#" + std::to_string(number) + " " + name;
}

void SavedRuns::add(RunSummary summary) {
    if (full()) {
        return;
    }
    SavedRun run;
    run.id = nextId_++;
    run.name = nameFor(summary);
    run.summary = std::move(summary);
    runs_.push_back(std::move(run));
    toggle(runs_.back().id);
}

void SavedRuns::remove(int id) {
    std::erase(shownIds_, id);
    std::erase_if(runs_, [id](const SavedRun& run) { return run.id == id; });
}

void SavedRuns::toggle(int id) {
    SavedRun* run = find(id);
    if (run == nullptr) {
        return;
    }
    if (isShown(id)) {
        std::erase(shownIds_, id);
        return;
    }
    if (static_cast<int>(shownIds_.size()) >= kMaxShown) {
        return;
    }
    // Its old colour if that is free, or else the first free one. The others keep theirs.
    std::array<bool, kMaxShown> used{};
    for (const SavedRun* other : shown()) {
        used[static_cast<std::size_t>(other->colour)] = true;
    }
    if (used[static_cast<std::size_t>(run->colour)]) {
        run->colour = static_cast<int>(std::find(used.begin(), used.end(), false) - used.begin());
    }
    shownIds_.push_back(id);
}

bool SavedRuns::isShown(int id) const {
    return std::find(shownIds_.begin(), shownIds_.end(), id) != shownIds_.end();
}

std::vector<const SavedRun*> SavedRuns::shown() const {
    std::vector<const SavedRun*> result;
    for (const int id : shownIds_) {
        for (const SavedRun& run : runs_) {
            if (run.id == id) {
                result.push_back(&run);
            }
        }
    }
    return result;
}

}  // namespace ff
