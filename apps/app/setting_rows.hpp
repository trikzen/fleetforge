#pragma once

#include <string>
#include <vector>

#include "apps/app/widgets.hpp"
#include "raylib.h"
#include "render/text.hpp"

namespace ff {

constexpr float kButtonHeight = 34;
constexpr float kLabelGap = 8;  // between a label and its control

// Draws text with its middle at `middle`, starting at x.
void drawMiddle(const std::string& text, float x, float middle, TextStyle style, Color colour);

// The inside of one card with settings, from top to bottom: the cards of the control panel, and the
// View menu on the map. Each row reserves its height and draws itself.
//
// A card's background has to be drawn before what is in it, but its height is only known after.
// So every card is laid out twice: first `measuring`, where rows only add up their heights and
// change nothing, then for real on top of the background. See ControlPanel::draw().
class Card {
public:
    Card(Widgets& widgets, Rectangle area, bool measuring);

    float height(float top) const;

    void title(const std::string& text);
    // A label with its value on the right, and a slider under it.
    double slider(const std::string& label, const std::string& value, int id, double current,
                  double min, double max);
    // A label, and a row of choices under it.
    int choice(const std::string& label, const std::vector<std::string>& names, int current);
    // A label, and an on/off switch on the right. With `info`, an "i" after the label shows that
    // text while the mouse is on it.
    bool toggle(const std::string& label, bool on, const std::string& info = "");
    // A setting that belongs to the switch above it: indented, with a line on its left, and
    // dimmed while that switch is off (it can still be changed then). A long label goes over the
    // slider instead of in front of it.
    double subSlider(const std::string& label, const std::string& value, int id, double current,
                     double min, double max, bool parentOn);
    // The same with a few choices instead of a slider.
    int subChoice(const std::string& label, const std::vector<std::string>& names, int current,
                  bool parentOn);
    // A label and a few short choices on one line, which takes less height than choice().
    // Dimmed while it has no effect. In a very narrow card the choices go under the label.
    int inlineChoice(const std::string& label, const std::vector<std::string>& names, int current,
                     bool enabled = true);
    // The same with a slider, and its value on the right.
    double inlineSlider(const std::string& label, const std::string& value, int id, double current,
                        double min, double max, bool enabled = true);
    // A full-width button, with a small drawing before its text if `icon` is given.
    bool button(const std::string& text, void (*icon)(Vector2 at, Color colour) = nullptr);
    // Small text about the row above it, on as many lines as it needs.
    void hint(const std::string& text);
    // A full-width box for a control drawn elsewhere (the map picker).
    Rectangle reserve(float height);

private:
    int choiceRow(const std::string& label, const std::vector<std::string>& names, int current,
                  float indent, bool enabled);
    void labelRow(const std::string& label, const std::string& value = "");

    Widgets& w_;
    float x_;
    float y_;
    float width_;
    bool measuring_;
};

}  // namespace ff
