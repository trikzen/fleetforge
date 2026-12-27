#pragma once

namespace ff {

// How big everything is drawn, and whether the cards next to the map stand in two or three columns.
// Only numbers in and numbers out, so it can be tested without a window.

// The panel with the cards, in layout pixels.
struct PanelSize {
    float width = 0;
    float height = 0;  // of the tallest column, with the empty space round it
};

struct WindowSize {
    float width = 0;  // in the screen's real pixels
    float height = 0;
    // Real pixels per normal pixel. The system's own scaling (1.25 at 125% in Windows), and in the
    // browser its zoom on top of that.
    float pixelRatio = 1;
    float usualPixelRatio = 1;  // the same without the zoom since the page was opened
};

struct UiNeeds {
    float topBar = 0;    // height
    float underMap = 0;  // room for the legend
    PanelSize two;       // the panel with its cards in two columns
    PanelSize three;     // and in three
};

struct UiLayout {
    float scale = 1;  // real pixels per layout pixel
    int columns = 2;
};

// The scale is, in this order:
//  - What the screen asks for (pixelRatio), or up to kRoomyScale where there is space for it.
//  - Less if the cards or the top bar would not fit. A map that gets smaller because of the third
//    column doesn't fit either.
//  - Times the browser's zoom. That may make the panel taller than the window; then it scrolls.
// Three columns when the map stays as big as with two, or when two are too tall for the window and
// the map loses little. `columnsNow` gets a small advantage, so the cards don't jump back and forth
// while you drag the window's edge.
UiLayout chooseLayout(const WindowSize& window, const UiNeeds& needs, int columnsNow);

// The same scale, or a smaller one if a page that needs this many layout pixels would not fit.
float scaleToFit(float scale, const WindowSize& window, float width, float height);

// How wide the panel may become when you drag its edge, in layout pixels.
struct PanelLimits {
    float smallest = 0;
    float biggest = 0;
};
// oneColumn: the panel with one column of cards, so every card stays usable. The map keeps a part of
// the window too, but never more than it has when the app chooses, with the panel `usual` wide.
PanelLimits panelLimits(float windowWidth, float oneColumn, float usual);
float limitPanel(float wanted, const PanelLimits& limits);

// How many columns of cards, 1 to 3, fit in a panel this wide. Each more adds `perColumn`.
int columnsThatFit(float panelWidth, float oneColumn, float perColumn);

constexpr float kRoomyScale = 1.2f;

}  // namespace ff
