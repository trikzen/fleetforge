#pragma once

#include <array>
#include <string>
#include <vector>

#include "engine/run_summary.hpp"

// The list of run cards and what can be said about them in words. No raylib here, so it can be
// tested.
namespace ff {

// Names of the settings' choices, in the order of their enums.
inline const std::vector<std::string> kStrategyNames = {"Nearest", "Auction", "Global"};
inline const std::vector<std::string> kPathfindingNames = {"Plain A*", "Cooperative A*"};

// One setting of a run, in words.
struct SettingText {
    std::string what;       // "Robots"
    std::string value;      // "20 robots"
    std::string inName;     // the same, short, for a run's name; empty = can't be in a name
    bool worthSaying;       // false for a switch that is off, which would only make lists longer
};
std::vector<SettingText> settingsOf(const RunSummary& run);

struct SavedRun {
    int id = 0;
    std::string name;       // "Global, 20 robots"
    RunSummary summary;
    int colour = 0;         // which of the chart colours it has, or had last
};

// The totals of a run as one SeedResult: the averages, if it is about several seeds. So the same
// function can pick a number from the average and from each seed.
SeedResult totalsOf(const RunSummary& run);

// How far the seeds of a run are apart: the standard deviation of one of their numbers. 0 for a
// single seed.
double spreadOf(const RunSummary& run, double (*number)(const SeedResult& seed));

// What the runs that are being compared have in common.
struct Comparison {
    std::string different;  // "Strategy, Robots"
    std::string same;       // "Big warehouse, 50 orders per min, seed 42"
    std::vector<std::string> notes;  // what to be careful with, e.g. different seeds
};
Comparison compareRuns(const std::vector<const SavedRun*>& runs);

// The saved runs, and which of them are ticked. They are kept in memory only.
class SavedRuns {
public:
    static constexpr int kMaxShown = 3;  // one for every chart colour

    explicit SavedRuns(int maxRuns) : maxRuns_(maxRuns) {}

    // `coming`: runs that aren't in the list yet, but will need a place.
    bool full(int coming = 0) const {
        return static_cast<int>(runs_.size()) + coming >= maxRuns_;
    }
    // Names it, and ticks it if there is room for another line on the charts. Does nothing if
    // the list is full.
    void add(RunSummary summary);
    void remove(int id);
    // Ticks or unticks. A fourth tick does nothing.
    void toggle(int id);

    const std::vector<SavedRun>& runs() const { return runs_; }  // oldest first
    bool isShown(int id) const;
    // The ticked runs in the order they were ticked: the first is the baseline. The pointers are
    // good until a run is added or removed.
    std::vector<const SavedRun*> shown() const;
    const std::vector<int>& shownIds() const { return shownIds_; }  // the same, as ids

private:
    SavedRun* find(int id);
    std::string nameFor(const RunSummary& summary) const;

    int maxRuns_;
    int nextId_ = 1;
    std::vector<SavedRun> runs_;
    std::vector<int> shownIds_;
};

}  // namespace ff
