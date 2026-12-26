#include "render/charger_facing.hpp"

namespace ff {

namespace {

// Outside the map counts as wall.
Cell cellAt(const Map& map, int x, int y) {
    return map.contains(x, y) ? map.at(x, y) : Cell::Wall;
}

bool isCharger(const Map& map, GridPos cell) {
    return cellAt(map, cell.x, cell.y) == Cell::Charger;
}

bool wallBehind(const Map& map, GridPos cell, GridPos ahead) {
    return cellAt(map, cell.x - ahead.x, cell.y - ahead.y) == Cell::Wall;
}

bool onEdge(const Map& map, GridPos cell) {
    return cell.x == 0 || cell.y == 0 || cell.x == map.width() - 1 || cell.y == map.height() - 1;
}

// How many chargers next to each other, this one too, have a wall behind them on the same side.
int lengthOfRow(const Map& map, GridPos charger, GridPos ahead) {
    int length = 1;
    for (const int way : {-1, 1}) {
        const GridPos step{ahead.y * way, ahead.x * way};
        GridPos next{charger.x + step.x, charger.y + step.y};
        while (isCharger(map, next) && wallBehind(map, next, ahead)) {
            ++length;
            next = {next.x + step.x, next.y + step.y};
        }
    }
    return length;
}

}  // namespace

std::optional<GridPos> chargerFacing(const Map& map, GridPos charger) {
    constexpr GridPos kDirections[4] = {{0, 1}, {0, -1}, {1, 0}, {-1, 0}};
    std::optional<GridPos> best;
    int bestScore = 0;
    for (const GridPos& ahead : kDirections) {
        if (!wallBehind(map, charger, ahead)) {
            continue;
        }
        // In an outer wall it always stands with its back to the outside.
        if (onEdge(map, charger) && map.contains(charger.x - ahead.x, charger.y - ahead.y)) {
            continue;
        }
        const Cell front = cellAt(map, charger.x + ahead.x, charger.y + ahead.y);
        if (front == Cell::Wall && !onEdge(map, charger)) {
            continue;
        }
        // The end of a row can touch two walls. Then the longest row decides, and after that
        // whether a robot can drive in from the front.
        const bool open = front != Cell::Wall && front != Cell::Shelf && front != Cell::Charger;
        const int score = 2 * lengthOfRow(map, charger, ahead) + (open ? 1 : 0);
        if (score > bestScore) {
            best = ahead;
            bestScore = score;
        }
    }
    return best;
}

}  // namespace ff
