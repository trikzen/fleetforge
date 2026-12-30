#pragma once

#include <string>
#include <vector>

#include "raylib.h"
#include "render/theme.hpp"

namespace ff {

// The buttons, switches and sliders of the control panel, drawn by hand in the theme's colours.
//
// "Immediate mode", like raygui before it: there are no button objects. Each frame the panel
// calls button(), which draws the button and returns true if it was clicked this frame. The only
// thing remembered between frames is which slider is being dragged.
class Widgets {
public:
    // Call at the start of every frame. While `blocked` (an open list lies over the controls),
    // nothing reacts to the mouse.
    void begin(const Theme& theme, bool blocked);

    bool button(Rectangle box, const std::string& text, bool chosen = false);
    // A tab in the top bar: plain text, with an accent line under the open one.
    bool tab(Rectangle box, const std::string& text, bool open);
    // A tick box in the colour given. Only draws: the whole row around it can be clicked.
    void tickBox(Rectangle box, bool on, Color colour) const;
    // A row of buttons of which one is chosen. Returns the index of the chosen one.
    int choice(Rectangle box, const std::vector<std::string>& names, int current);
    // An on/off switch. Returns the new state.
    bool toggle(Rectangle box, bool on);
    // A slider; `id` tells sliders apart while one is being dragged. Returns the new value.
    double slider(int id, Rectangle box, double value, double min, double max);
    // A box to type a whole number in; `id` tells boxes apart. Click it to start typing: the first
    // digit replaces what is there, Backspace removes one. Enter, or a click anywhere else, ends
    // it, and then it returns true. Only digits, at most maxDigits of them.
    bool numberBox(int id, Rectangle box, const std::string& label, std::string& text,
                   int maxDigits);
    // The same for a line of text: the characters for which `allowed` says yes, at most maxLength.
    bool textBox(int id, Rectangle box, const std::string& label, std::string& text,
                 int maxLength, bool (*allowed)(char c));
    bool typing() const { return typing_ != -1; }
    // The key that does the same thing, in a small box, like [S].
    void keyBadge(Vector2 topRight, const std::string& key);

    // A small "i" in a circle. With the mouse on it, `text` appears in a box next to it: only once
    // drawTip() is called, at the end of the frame, so that it lies over everything else.
    void info(Vector2 middle, const std::string& text);
    void drawTip(Rectangle inside);  // the box stays within `inside`

    bool hovered(Rectangle box) const;
    bool clicked(Rectangle box) const;
    const Theme& theme() const { return *theme_; }

private:
    std::string tip_;       // the text of the "i" the mouse is on, or empty
    Vector2 tipAt_{};       // and the middle of that "i"
    const Theme* theme_ = nullptr;  // a pointer, not a reference, so begin() can change it
    bool blocked_ = false;
    int dragging_ = -1;  // id of the slider held down, or -1
    int typing_ = -1;    // id of the number or text box being typed in, or -1
    bool replaceText_ = false;  // nothing typed yet since the click: the next key replaces it all
};

}  // namespace ff
