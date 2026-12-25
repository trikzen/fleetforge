#include "apps/app/shortcuts.hpp"

namespace ff {

namespace {

// raylib's KEY_ESCAPE and KEY_F11, as numbers: this file is tested without raylib. main.cpp checks
// that they are right.
constexpr int kEscape = 256;
constexpr int kF11 = 300;

constexpr Shortcut kShortcuts[] = {
    {' ', 1, "Space", "Pause or play", Action::Pause, true},
    {'R', 1, "R", "Reset the run and its settings", Action::Reset, true},
    {'1', 4, "1 to 4", "Speed 1x, 5x, 20x, max", Action::Speed, true},
    {'S', 1, "S", "Next strategy", Action::NextStrategy, true},
    {'P', 1, "P", "Switch pathfinding", Action::SwitchPathfinding, true},
    {'B', 1, "B", "Batteries", Action::Battery, true},
    {'K', 1, "K", "Random breakdowns", Action::Breakdowns, true},
    {'H', 1, "H", "Popular shelves", Action::PopularShelves, true},  // "hot"; P and S were taken
    {'V', 1, "V", "Variable travel times", Action::VariableTravel, true},
    {'F', 1, "F", "Forecasting", Action::Forecasting, true},
    {'T', 1, "T", "Light or dark theme", Action::NextTheme, false},
    {'L', 1, "L", "Realistic look", Action::Realistic, false},  // R was taken
    {'N', 1, "N", "Day or night shift", Action::NextShift, false},
    {kF11, 1, "F11", "Full screen", Action::FullScreen, false},
    {kEscape, 1, "Esc", "Close this card, leave full screen", Action::Escape, false},
};

constexpr KeyHelp kEditorKeys[] = {
    {"1 to 6", "Pick what to paint"},
    {"Ctrl+Z", "Undo"},
    {"Ctrl+Y", "Redo"},
};

}  // namespace

std::span<const Shortcut> appShortcuts() { return kShortcuts; }

std::span<const KeyHelp> editorKeys() { return kEditorKeys; }

bool works(const Shortcut& shortcut, Place place, bool typing) {
    if (typing) {
        return shortcut.action == Action::Escape;
    }
    return !shortcut.onlyInRun || place == Place::Run;
}

}  // namespace ff
