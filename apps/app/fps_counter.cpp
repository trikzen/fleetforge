#include "apps/app/fps_counter.hpp"

#include <cmath>
#include <string>

#include "render/text.hpp"

namespace ff {

namespace {

constexpr double kCountFor = 0.5;  // seconds; shorter, and the number is too restless to read
constexpr double kPause = 1;       // longer without a frame: you were in 2D, or the page was hidden
constexpr float kMargin = 14;      // as the buttons at the top right of the map
constexpr float kHeight = 36;

}  // namespace

void FpsCounter::draw(Rectangle area, const Theme& theme) {
    const double now = GetTime();
    if (lastFrame_ < 0 || now - lastFrame_ > kPause) {
        started_ = now;
        frames_ = 0;
        shown_ = 0;
    } else {
        ++frames_;
    }
    lastFrame_ = now;
    if (now - started_ >= kCountFor) {
        shown_ = static_cast<int>(std::lround(frames_ / (now - started_)));
        started_ = now;
        frames_ = 0;
    }

    const std::string number = shown_ > 0 ? std::to_string(shown_) : "--";
    const Vector2 numberSize = measureText(number, TextStyle::Strong);
    const Vector2 unitSize = measureText("FPS", TextStyle::Body);
    // As wide as three digits need, so the box doesn't jump.
    const float digits = measureText("000", TextStyle::Strong).x;
    const Rectangle box{area.x + kMargin, area.y + kMargin, 12 + digits + 8 + unitSize.x + 12,
                        kHeight};
    DrawRectangleRounded(box, 0.2f, 6, theme.card);
    DrawRectangleRoundedLinesEx(box, 0.2f, 6, 1, theme.line);
    const float middle = box.y + kHeight / 2;
    drawText(number, {box.x + 12 + digits - numberSize.x, middle - numberSize.y / 2},
             TextStyle::Strong, theme.text);
    drawText("FPS", {box.x + 12 + digits + 8, middle - unitSize.y / 2}, TextStyle::Body,
             theme.textMuted);
}

}  // namespace ff
