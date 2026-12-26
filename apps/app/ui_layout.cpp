#include "apps/app/ui_layout.hpp"

#include <algorithm>

namespace ff {

namespace {

constexpr float kComfortWidth = 1360;  // everything in the top bar fits, with all counters
// Cards that need more height than this don't make the text any smaller: then the panel scrolls.
constexpr float kMostHeight = 900;
// With the browser zoomed in, still at least this much fits: the panel, a small map next to it, and
// a top bar with fewer counters.
constexpr float kSmallestWidth = 1000;
constexpr float kSmallestHeight = 420;
constexpr float kSmallestMap = 400;  // wide, next to a panel that was dragged bigger
constexpr float kMapLoss = 0.8f;    // three columns may cost this share of the map, if two don't fit
constexpr float kAdvantage = 0.02f;  // for the number of columns there is now

// The side of the biggest square next to the panel. Maps are about as wide as they are high.
// `advantage` counts as a bit more or less width.
float mapSide(float width, float height, const UiNeeds& needs, const PanelSize& panel,
              float advantage = 1) {
    return std::min((width - panel.width) * advantage, height - needs.topBar - needs.underMap);
}

bool fits(float height, const UiNeeds& needs, const PanelSize& panel) {
    return needs.topBar + panel.height <= height + 1;  // 1: sizes are rounded to whole pixels
}

}  // namespace

float scaleToFit(float scale, const WindowSize& window, float width, float height) {
    return std::min({scale, window.width / width, window.height / height});
}

PanelLimits panelLimits(float windowWidth, float oneColumn, float usual) {
    const float forMap = std::min(kSmallestMap, windowWidth - usual);
    return {std::min(oneColumn, usual), windowWidth - forMap};
}

float limitPanel(float wanted, const PanelLimits& limits) {
    return std::clamp(wanted, limits.smallest, std::max(limits.smallest, limits.biggest));
}

int columnsThatFit(float panelWidth, float oneColumn, float perColumn) {
    // A bit extra, because widths are not exact: 620.0001 is 620.
    return std::clamp(1 + static_cast<int>((panelWidth - oneColumn + 0.5f) / perColumn), 1, 3);
}

UiLayout chooseLayout(const WindowSize& window, const UiNeeds& needs, int columnsNow) {
    const auto biggest = [&](const PanelSize& panel) {
        return std::min(window.width / kComfortWidth,
                        window.height / std::min(kMostHeight, needs.topBar + panel.height));
    };
    // Three columns must also leave a map as wide as it is high:
    //   width / scale - panel = height / scale - bar - legend, solved for the scale.
    float biggestThree = biggest(needs.three);
    const float extra = needs.three.width - needs.topBar - needs.underMap;
    if (extra > 0) {
        biggestThree = std::min(biggestThree, (window.width - window.height) / extra);
    }
    const float usual = window.usualPixelRatio;
    const float wanted = std::max(usual, std::min(kRoomyScale, kRoomyScale * usual));
    const float zoom = window.pixelRatio / usual;
    UiLayout layout;
    layout.scale = scaleToFit(std::min(std::max(biggest(needs.two), biggestThree), wanted) * zoom,
                              window, kSmallestWidth, kSmallestHeight);

    const float width = window.width / layout.scale;
    const float height = window.height / layout.scale;
    const float advantage = columnsNow == 3 ? 1 + kAdvantage : 1 - kAdvantage;
    const float mapWithTwo = mapSide(width, height, needs, needs.two);
    const float mapWithThree = mapSide(width, height, needs, needs.three, advantage);
    const bool three = fits(height, needs, needs.two)
                           ? fits(height, needs, needs.three) && mapWithThree >= mapWithTwo
                           : mapWithThree >= kMapLoss * mapWithTwo;
    layout.columns = three ? 3 : 2;
    return layout;
}

}  // namespace ff
