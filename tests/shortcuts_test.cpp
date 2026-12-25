#include "apps/app/shortcuts.hpp"

#include <gtest/gtest.h>

#include <set>
#include <string>

#include "engine/config.hpp"

namespace {

using ff::Action;
using ff::Place;
using ff::Shortcut;

TEST(Shortcuts, OnTheWelcomeScreenOnlyTheLookFullScreenAndEscapeWork) {
    for (const Shortcut& shortcut : ff::appShortcuts()) {
        const bool allowed = shortcut.action == Action::NextTheme ||
                             shortcut.action == Action::Realistic ||
                             shortcut.action == Action::NextShift ||
                             shortcut.action == Action::FullScreen ||
                             shortcut.action == Action::Escape;
        EXPECT_EQ(ff::works(shortcut, Place::Welcome, false), allowed) << shortcut.badge;
        EXPECT_EQ(ff::works(shortcut, Place::MapEditor, false), allowed) << shortcut.badge;
        EXPECT_TRUE(ff::works(shortcut, Place::Run, false)) << shortcut.badge;
    }
}

TEST(Shortcuts, WhileTypingOnlyEscapeWorks) {
    for (const Shortcut& shortcut : ff::appShortcuts()) {
        EXPECT_EQ(ff::works(shortcut, Place::Run, true), shortcut.action == Action::Escape)
            << shortcut.badge;
    }
}

TEST(Shortcuts, NoKeyDoesTwoThings) {
    std::set<int> keys;
    for (const Shortcut& shortcut : ff::appShortcuts()) {
        for (int i = 0; i < shortcut.count; ++i) {
            EXPECT_TRUE(keys.insert(shortcut.key + i).second) << shortcut.badge;
        }
    }
}

// The help card spells the speeds out, so it has to follow the config.
TEST(Shortcuts, TheSpeedsOnTheHelpCardAreTheRealOnes) {
    const ff::Config config;
    std::string text = "Speed ";
    for (std::size_t i = 0; i < config.speeds.size(); ++i) {
        text += i > 0 ? ", " : "";
        text += config.speeds[i] == ff::Config::kMaxSpeed ? "max"
                                                          : std::to_string(config.speeds[i]) + "x";
    }
    for (const Shortcut& shortcut : ff::appShortcuts()) {
        if (shortcut.action == Action::Speed) {
            EXPECT_EQ(shortcut.text, text);
            EXPECT_EQ(shortcut.count, static_cast<int>(config.speeds.size()));
        }
    }
}

}  // namespace
