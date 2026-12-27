#include "apps/app/welcome.hpp"

#include <algorithm>
#include <cmath>
#include <string>

#include "apps/app/scenario_pictures.hpp"
#include "apps/app/widgets.hpp"
#include "render/logo.hpp"
#include "render/text.hpp"

namespace ff {

namespace {

constexpr float kCardWidth = 600;
constexpr float kCardHeight = 436;
constexpr float kCardGap = 32;
constexpr float kPictureHeight = 312;
constexpr float kRadius = 8;
constexpr float kBorder = 2;

const std::string kWelcomeTo = "Welcome to ";
const std::string kSubtitle = "Watch a fleet of robots bid for jobs and plan their own routes.";
const std::string kChoose = "Choose your scenario";

void drawCentredAt(const std::string& text, float middle, float y, TextStyle style, Color colour) {
    drawText(text, {middle - measureText(text, style).x / 2, y}, style, colour);
}

// The pictures have square corners. This paints over what sticks out of a card's round top ones.
void roundTopCorners(Rectangle box, Color behind) {
    const float outside = kRadius * 1.45f;  // past the corner itself, which is sqrt(2) away
    DrawRing({box.x + kRadius, box.y + kRadius}, kRadius, outside, 180, 270, 12, behind);
    DrawRing({box.x + box.width - kRadius, box.y + kRadius}, kRadius, outside, 270, 360, 12, behind);
}

// `picture` is a function that draws into the box it gets.
template <typename Picture>
void drawScenarioCard(Rectangle box, const Theme& t, const Picture& picture,
                      const std::string& name, const std::string& line, Color nameColour,
                      Color border) {
    const float roundness = 2 * kRadius / std::min(box.width, box.height);
    DrawRectangleRounded(box, roundness, 8, t.card);
    picture({box.x, box.y, box.width, kPictureHeight});
    roundTopCorners(box, t.background);
    DrawRectangleRoundedLinesEx(box, roundness, 8, kBorder, border);
    drawText(name, {box.x + 24, box.y + kPictureHeight + 28}, TextStyle::CardName, nameColour);
    drawText(line, {box.x + 24, box.y + kPictureHeight + 70}, TextStyle::CardLine, t.textMuted);
}

}  // namespace

WelcomeClicks drawWelcome(Vector2 size, const Theme& theme, const Renderer& renderer) {
    Widgets widgets;  // only for hovered() and clicked(): nothing to remember between frames
    widgets.begin(theme, false);
    DrawRectangleRec({0, 0, size.x, size.y}, theme.background);

    const float middle = size.x / 2;
    const Vector2 title = measureText(kWelcomeTo, TextStyle::BigTitle);
    const float subtitle = measureText(kSubtitle, TextStyle::Lead).y;
    const float choose = measureText(kChoose, TextStyle::Heading).y;
    // Everything under each other, and the whole of it in the middle of the window.
    const float height = title.y + 8 + subtitle + 64 + choose + 26 + kCardHeight;
    float y = std::round((size.y - height) / 2);

    const float left = middle - (title.x + measureLogo(TextStyle::BigTitle).x) / 2;
    drawText(kWelcomeTo, {left, y}, TextStyle::BigTitle, theme.logoText);
    drawLogo({left + title.x, y}, TextStyle::BigTitle, theme);
    y += title.y + 8;
    drawCentredAt(kSubtitle, middle, y, TextStyle::Lead, theme.textMuted);
    y += subtitle + 64;
    drawCentredAt(kChoose, middle, y, TextStyle::Heading, theme.text);
    y += choose + 26;

    const Rectangle warehouse{std::round(middle - kCardGap / 2 - kCardWidth), y, kCardWidth,
                              kCardHeight};
    const Rectangle drones{warehouse.x + kCardWidth + kCardGap, y, kCardWidth, kCardHeight};
    WelcomeClicks clicks;
    clicks.overButton = widgets.hovered(warehouse);
    clicks.warehouse = widgets.clicked(warehouse);
    drawScenarioCard(warehouse, theme,
                     [&](Rectangle area) { drawWarehousePicture(area, renderer); }, "Warehouse",
                     "Robots pick up orders and bring them to packing", theme.text,
                     clicks.overButton ? theme.accent : theme.line);
    drawScenarioCard(drones, theme, [&](Rectangle area) { drawDronesPicture(area, theme); },
                     "Drones", "Coming soon", theme.textMuted, theme.line);
    return clicks;
}

}  // namespace ff
