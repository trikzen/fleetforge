#include "apps/app/view_switch.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "apps/app/setting_rows.hpp"
#include "render/text.hpp"

namespace ff {

namespace {

// map_buttons does without raylib, so it has its own rectangle.
Box boxOf(Rectangle area) { return {area.x, area.y, area.width, area.height}; }
Rectangle areaOf(const Box& box) { return {box.x, box.y, box.width, box.height}; }

void drawBox(Rectangle box, const Theme& theme) {
    constexpr float kRadius = 3.6f;
    const float roundness = 2 * kRadius / std::min(box.width, box.height);  // raylib wants a share
    DrawRectangleRounded(box, roundness, 6, theme.card);
    DrawRectangleRoundedLinesEx(box, roundness, 6, 1, theme.line);
}

// The part of a group that its buttons fill.
Rectangle insideOf(Rectangle group) {
    return {group.x + kGroupPad, group.y + kGroupPad, group.width - 2 * kGroupPad,
            group.height - 2 * kGroupPad};
}

constexpr int kBrightnessSlider = 0;  // its id: this menu has its own Widgets, so any number will do

// What is in the menu. A new way of looking at the map is one more line here.
void menuRows(Card& c, Settings& settings) {
    settings.realistic = c.toggle("Realistic", settings.realistic);
    settings.shift = static_cast<Shift>(c.subChoice(
        "Shift", {"Day", "Night"}, static_cast<int>(settings.shift), settings.realistic));
    settings.quality = static_cast<view3d::QualityChoice>(
        c.inlineChoice("3D quality", {"Auto", "Low", "Mid", "High"},
                       static_cast<int>(settings.quality), settings.in3D()));
    int& brightness = settings.brightness.of(settings.shift);
    brightness = static_cast<int>(
        std::lround(c.inlineSlider("Brightness", std::to_string(brightness) + "%", kBrightnessSlider,
                                   brightness, 0, 100, settings.in3D())));
    settings.batteryBars = static_cast<BatteryBars>(c.inlineChoice(
        "Battery bars", {"Off", "Low", "All"}, static_cast<int>(settings.batteryBars)));
}

float menuHeight(float width) {
    Widgets widgets;  // measuring draws nothing and changes nothing
    Settings settings;
    Card measure(widgets, {0, 0, width, 0}, true);
    menuRows(measure, settings);
    return measure.height(0);
}

}  // namespace

bool ViewSwitch::draw(Rectangle mapArea, const Theme& theme, Settings& settings, bool blocked) {
    widgets_.begin(theme, blocked);
    const auto group = [&](Rectangle box, const std::vector<std::string>& names, int current) {
        drawBox(box, theme);
        return widgets_.choice(insideOf(box), names, current);
    };

    const Box map = boxOf(mapArea);
    const MapButtons buttons = placeMapButtons(map);
    const bool in3D = settings.in3D();
    const bool open = menuOpen_;  // a click on the button counts from the next frame
    drawMenuButton(areaOf(buttons.menuButton));
    const bool wants3D = group(areaOf(buttons.view), {"2D", "3D"}, in3D ? 1 : 0) == 1;
    if (wants3D != in3D) {
        settings.show3D(wants3D);
    }

    bool wholeMap = false;
    if (in3D) {
        const Rectangle cameras = areaOf(buttons.cameras);
        const int now = static_cast<int>(settings.camera);
        const bool narrow = cameras.width < kCamerasWidth;
        const int chosen = group(cameras, {"Free", "Follow", narrow ? "Eye" : "Robot eye"}, now);
        settings.camera = static_cast<view3d::CameraMode>(chosen);
        const Rectangle freeButton{cameras.x, cameras.y, cameras.width / 3, cameras.height};
        wholeMap = now == 0 && widgets_.clicked(freeButton);
    }

    float bottom = buttonsBottom(buttons, in3D);
    if (open) {
        const Rectangle menu = areaOf(placeMenu(map, in3D, menuHeight(menuWidth(map))));
        drawMenu(menu, settings);
        bottom = menu.y + menu.height;
    }
    if (failed_ && !in3D) {
        drawFailed(mapArea, bottom + kMapGap);
    }
    return wholeMap;
}

void ViewSwitch::drawMenuButton(Rectangle box) {
    const Theme& t = widgets_.theme();
    drawBox(box, t);
    const Rectangle button = insideOf(box);
    // "View" and "Hide" are as long, and the two spaces are room for the triangle.
    const std::string text = menuOpen_ ? "Hide  " : "View  ";
    const bool pressed = widgets_.button(button, text, menuOpen_);
    const float x = button.x + (button.width + measureText(text, TextStyle::Body).x) / 2 - 6;
    const float y = button.y + button.height / 2;
    if (menuOpen_) {
        DrawTriangle({x - 5, y + 3}, {x + 5, y + 3}, {x, y - 3}, t.accentText);
    } else {
        DrawTriangle({x - 5, y - 3}, {x, y + 3}, {x + 5, y - 3}, t.text);
    }
    if (pressed) {
        menuOpen_ = !menuOpen_;
    }
}

void ViewSwitch::drawMenu(Rectangle box, Settings& settings) {
    const Theme& t = widgets_.theme();
    drawBox(box, t);
    const float up = scroll_.begin(box, menuHeight(box.width));
    Card card(widgets_, {box.x, box.y - up, box.width, box.height}, false);
    menuRows(card, settings);
    scroll_.end(t);
}

void ViewSwitch::drawFailed(Rectangle mapArea, float top) const {
    const Theme& t = widgets_.theme();
    const std::string text = "3D couldn't start on this computer";
    const Vector2 size = measureText(text, TextStyle::Small);
    const Rectangle box{mapArea.x + mapArea.width - kMapMargin - size.x - 16, top, size.x + 16,
                        size.y + 12};
    DrawRectangleRounded(box, 0.2f, 6, t.card);
    drawText(text, {box.x + 8, box.y + 6}, TextStyle::Small, t.text);
}

bool ViewSwitch::covers(Vector2 point, Rectangle mapArea, const Settings& settings) const {
    const Box map = boxOf(mapArea);
    return overMapButtons(map, settings.in3D(), menuOpen_, menuHeight(menuWidth(map)), point.x,
                          point.y);
}

}  // namespace ff
