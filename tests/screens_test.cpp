#include "apps/app/screens.hpp"

#include <gtest/gtest.h>

namespace {

using ff::Screens;

TEST(Screens, StartsOnTheWelcomeScreenWithTheRunStandingStill) {
    const Screens screens;
    EXPECT_TRUE(screens.onWelcome());
    EXPECT_FALSE(screens.runGoesOn());
    EXPECT_FALSE(screens.helpOpen());
}

TEST(Screens, TheRunGoesOnInTheWarehouseAndStopsOnTheWayBack) {
    Screens screens;
    screens.openWarehouse();
    EXPECT_FALSE(screens.onWelcome());
    EXPECT_TRUE(screens.runGoesOn());
    screens.goToWelcome();
    EXPECT_FALSE(screens.runGoesOn());
    screens.openWarehouse();
    EXPECT_TRUE(screens.runGoesOn());
}

TEST(Screens, TheHelpCardTakesTheMouseFromThePageButTheRunGoesOn) {
    Screens screens;
    screens.openWarehouse();
    EXPECT_TRUE(screens.pageHasMouse());
    screens.openHelp();
    EXPECT_TRUE(screens.helpOpen());
    EXPECT_FALSE(screens.pageHasMouse());
    EXPECT_TRUE(screens.runGoesOn());
}

TEST(Screens, OnlyTheFirstEscapeIsForTheCard) {
    Screens screens;
    screens.openWarehouse();
    screens.openHelp();
    EXPECT_TRUE(screens.closeHelp());   // used up by the card
    EXPECT_TRUE(screens.pageHasMouse());
    EXPECT_FALSE(screens.closeHelp());  // so this one may leave full screen
}

TEST(Screens, TheWelcomeScreenHasNoHelpCard) {
    Screens screens;
    screens.openHelp();
    EXPECT_FALSE(screens.helpOpen());
    screens.openWarehouse();
    screens.openHelp();
    screens.goToWelcome();
    screens.openWarehouse();
    EXPECT_FALSE(screens.helpOpen());
}

}  // namespace
