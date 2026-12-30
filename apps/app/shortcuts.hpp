#pragma once

#include <span>

namespace ff {

// What a key does. The app's main.cpp carries these out; a switch there that forgets one gives a
// compiler warning.
enum class Action {
    Pause,
    Reset,
    Speed,
    NextStrategy,
    SwitchPathfinding,
    Battery,
    Breakdowns,
    PopularShelves,
    VariableTravel,
    Forecasting,
    Batching,
    NextTheme,
    Realistic,
    NextShift,
    View3D,
    NextCamera,
    NextRobot,
    FullScreen,
    Escape,
};

// Where you are, because not every key works everywhere.
enum class Place {
    Welcome,
    Run,        // the Simulation and Analytics tabs
    MapEditor,  // 1 to 6 pick a paint there, and nobody sees what the others do to the run
};

struct Shortcut {
    int key;            // raylib's number for it: for letters, digits and space the ASCII code
    int count;          // how many keys in a row do this: 4 for "1 to 4"
    const char* badge;  // as the help card shows it
    const char* text;
    Action action;
    bool onlyInRun;     // works in Place::Run only, not everywhere
};

// All the app's shortcuts. The keyboard and the help card both go by this list, so the card can't
// say something else than what the keys do. std::span: a pointer and a length in one.
std::span<const Shortcut> appShortcuts();

// The Map editor has its own keys (editor/ui/map_editor.cpp). These are only for the help card.
struct KeyHelp {
    const char* badge;
    const char* text;
};
std::span<const KeyHelp> editorKeys();
// And what the mouse and the arrow keys do in the 3D view (render/3d/view3d.cpp).
std::span<const KeyHelp> viewKeys();

// While a seed or a name is typed, 1 to 4 are digits and R is just a letter; only Escape still works.
bool works(const Shortcut& shortcut, Place place, bool typing);

}  // namespace ff
