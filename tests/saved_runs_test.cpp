#include <gtest/gtest.h>

#include "apps/app/saved_runs.hpp"
#include "test_helpers.hpp"

namespace ff {
namespace {

RunSummary card(StrategyKind strategy, int robots = 10, std::uint32_t seed = 42) {
    RunSummary summary;
    summary.config = test::testConfig();
    summary.config.strategy = strategy;
    summary.config.robotCount = robots;
    summary.config.seed = seed;
    summary.config.startMap = 1;
    summary.minutes = 20;
    return summary;
}

std::vector<std::string> namesOf(const std::vector<const SavedRun*>& runs) {
    std::vector<std::string> names;
    for (const SavedRun* run : runs) {
        names.push_back(run->name);
    }
    return names;
}

TEST(SavedRuns, NamesSayWhatIsDifferent) {
    SavedRuns saved(8);
    saved.add(card(StrategyKind::GlobalAuction));
    saved.add(card(StrategyKind::Auction));
    saved.add(card(StrategyKind::GlobalAuction, 20));
    saved.add(card(StrategyKind::GlobalAuction, 20));
    saved.add(card(StrategyKind::GlobalAuction, 20));
    RunSummary off = card(StrategyKind::NearestRobot);
    off.config.battery = true;
    saved.add(off);
    EXPECT_EQ(saved.runs()[0].name, "Global");
    EXPECT_EQ(saved.runs()[1].name, "Auction");
    EXPECT_EQ(saved.runs()[2].name, "Global, 20 robots");
    EXPECT_EQ(saved.runs()[3].name, "#2 Global, 20 robots");
    EXPECT_EQ(saved.runs()[4].name, "#3 Global, 20 robots");
    EXPECT_EQ(saved.runs()[5].name, "Nearest, battery");
}

TEST(SavedRuns, ShowsThreeAtMostAndTheFirstTickedIsTheBaseline) {
    SavedRuns saved(8);
    saved.add(card(StrategyKind::NearestRobot));
    saved.add(card(StrategyKind::Auction));
    saved.add(card(StrategyKind::GlobalAuction));
    saved.add(card(StrategyKind::GlobalAuction, 20));  // no room: not ticked
    EXPECT_EQ(namesOf(saved.shown()), (std::vector<std::string>{"Nearest", "Auction", "Global"}));

    saved.toggle(saved.runs()[3].id);  // a fourth does nothing
    EXPECT_EQ(saved.shown().size(), 3u);
    saved.toggle(saved.runs()[0].id);  // untick the baseline: the next one takes over
    saved.toggle(saved.runs()[0].id);
    EXPECT_EQ(namesOf(saved.shown()), (std::vector<std::string>{"Auction", "Global", "Nearest"}));
}

TEST(SavedRuns, ARunKeepsItsColour) {
    SavedRuns saved(8);
    for (const int robots : {1, 2, 3, 4}) {
        saved.add(card(StrategyKind::Auction, robots));
    }
    const auto colour = [&](std::size_t i) { return saved.runs()[i].colour; };
    EXPECT_EQ(colour(0), 0);
    EXPECT_EQ(colour(1), 1);
    EXPECT_EQ(colour(2), 2);
    saved.toggle(saved.runs()[1].id);
    saved.toggle(saved.runs()[3].id);  // gets the free one
    EXPECT_EQ(colour(0), 0);
    EXPECT_EQ(colour(2), 2);
    EXPECT_EQ(colour(3), 1);
    saved.toggle(saved.runs()[2].id);
    saved.toggle(saved.runs()[2].id);  // back again, in the colour it had
    EXPECT_EQ(colour(2), 2);
}

TEST(SavedRuns, AFullListTakesNoMoreUntilOneIsRemoved) {
    SavedRuns saved(2);
    saved.add(card(StrategyKind::Auction));
    EXPECT_FALSE(saved.full());
    EXPECT_TRUE(saved.full(1));  // the last place is promised to a run that is still going
    saved.add(card(StrategyKind::NearestRobot));
    EXPECT_TRUE(saved.full());
    saved.add(card(StrategyKind::GlobalAuction));
    EXPECT_EQ(saved.runs().size(), 2u);
    saved.remove(saved.runs()[0].id);
    EXPECT_FALSE(saved.full());
    EXPECT_EQ(namesOf(saved.shown()), std::vector<std::string>{"Nearest"});
}

TEST(SavedRuns, ComparesTheSettings) {
    SavedRuns saved(8);
    saved.add(card(StrategyKind::GlobalAuction));
    saved.add(card(StrategyKind::Auction));
    Comparison c = compareRuns(saved.shown());
    EXPECT_EQ(c.different, "Strategy");
    EXPECT_EQ(c.same, "Big warehouse, 10 robots, Cooperative A*, 20 orders per min, seed 42, 20 min");
    EXPECT_TRUE(c.notes.empty());

    RunSummary other = card(StrategyKind::Auction, 10, 7);
    other.minutes = 5;
    other.changedDuringRun = true;
    saved.add(other);
    c = compareRuns(saved.shown());
    EXPECT_EQ(c.different, "Strategy, Seed, Length");
    EXPECT_EQ(c.notes.size(), 3u);
    EXPECT_TRUE(compareRuns({}).different.empty());
}

RunSummary seedsCard(StrategyKind strategy) {
    RunSummary summary = card(strategy);
    for (std::uint32_t i = 0; i < 10; ++i) {
        SeedResult seed;
        seed.seed = 42 + i;
        seed.busyShare = i < 5 ? 0.4 : 0.6;
        summary.seeds.push_back(seed);
    }
    return summary;
}

TEST(SavedRuns, SeveralSeedsInNamesAndNotes) {
    SavedRuns saved(8);
    RunSummary single = card(StrategyKind::GlobalAuction);
    single.seeds.resize(1);
    saved.add(single);
    saved.add(seedsCard(StrategyKind::GlobalAuction));
    saved.add(seedsCard(StrategyKind::Auction));
    EXPECT_EQ(saved.runs()[1].name, "Global, 10 seeds");
    EXPECT_EQ(compareRuns(saved.shown()).notes.size(), 1u);  // one run against averages
    saved.toggle(saved.runs()[0].id);
    const Comparison c = compareRuns(saved.shown());  // the same 10 seeds: fair
    EXPECT_TRUE(c.notes.empty());
    EXPECT_EQ(c.different, "Strategy");
    EXPECT_NE(c.same.find("seeds 42 to 51"), std::string::npos);
}

TEST(SavedRuns, SpreadIsTheStandardDeviation) {
    const auto busy = [](const SeedResult& seed) { return seed.busyShare; };
    // Every seed is 0.1 from the average: sqrt(10 * 0.01 / 9).
    EXPECT_NEAR(spreadOf(seedsCard(StrategyKind::Auction), busy), 0.105409, 1e-6);
    EXPECT_EQ(spreadOf(card(StrategyKind::Auction), busy), 0);
}

}  // namespace
}  // namespace ff
