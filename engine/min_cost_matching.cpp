#include "engine/min_cost_matching.hpp"

#include <cstddef>
#include <limits>

namespace ff {

namespace {

constexpr std::size_t kNone = 0;  // rows and columns count from 1 below, so 0 is free

// Needs at least as many columns as rows. Adds the rows one at a time. A new row may take a
// column that is already used, if the row that had it can move to another column cheaply
// enough. So the matching is the cheapest possible after every row, not only at the end.
//
// The prices are what makes it fast: each row and column gets a price, so that
// cost - rowPrice - columnPrice is never negative, and is exactly 0 for the pairs made. The
// cheapest way to fit a new row in is then a shortest path over those leftover costs.
std::vector<int> matchEveryRow(const std::vector<std::vector<double>>& costs) {
    const std::size_t rows = costs.size();
    const std::size_t columns = costs[0].size();
    std::vector<double> rowPrice(rows + 1, 0);
    std::vector<double> columnPrice(columns + 1, 0);
    std::vector<std::size_t> rowOf(columns + 1, kNone);  // which row has this column

    for (std::size_t newRow = 1; newRow <= rows; ++newRow) {
        constexpr double kInfinity = std::numeric_limits<double>::infinity();
        std::vector<double> distance(columns + 1, kInfinity);
        std::vector<std::size_t> cameFrom(columns + 1, 0);
        std::vector<bool> done(columns + 1, false);
        rowOf[0] = newRow;  // the new row starts at a made-up column 0

        // Dijkstra over the columns, until it reaches one that nobody has.
        std::size_t column = 0;
        while (rowOf[column] != kNone) {
            done[column] = true;
            const std::size_t row = rowOf[column];
            std::size_t closest = 0;
            double step = kInfinity;
            for (std::size_t c = 1; c <= columns; ++c) {
                if (done[c]) {
                    continue;
                }
                const double leftover = costs[row - 1][c - 1] - rowPrice[row] - columnPrice[c];
                if (leftover < distance[c]) {
                    distance[c] = leftover;
                    cameFrom[c] = column;
                }
                if (distance[c] < step) {  // strictly less: on a tie the first column wins
                    step = distance[c];
                    closest = c;
                }
            }
            for (std::size_t c = 0; c <= columns; ++c) {
                if (done[c]) {
                    rowPrice[rowOf[c]] += step;
                    columnPrice[c] -= step;
                } else {
                    distance[c] -= step;
                }
            }
            column = closest;
        }
        // Walk back: every row on the way moves over one column, and the new row fits in.
        while (column != 0) {
            rowOf[column] = rowOf[cameFrom[column]];
            column = cameFrom[column];
        }
    }

    std::vector<int> columnOf(rows, -1);
    for (std::size_t c = 1; c <= columns; ++c) {
        if (rowOf[c] != kNone) {
            columnOf[rowOf[c] - 1] = static_cast<int>(c) - 1;
        }
    }
    return columnOf;
}

}  // namespace

std::vector<int> minCostMatching(const std::vector<std::vector<double>>& costs) {
    if (costs.empty() || costs[0].empty()) {
        return std::vector<int>(costs.size(), -1);
    }
    const std::size_t rows = costs.size();
    const std::size_t columns = costs[0].size();
    if (rows <= columns) {
        return matchEveryRow(costs);
    }

    // More rows than columns: swap the two, match, and swap the answer back.
    std::vector<std::vector<double>> flipped(columns, std::vector<double>(rows));
    for (std::size_t r = 0; r < rows; ++r) {
        for (std::size_t c = 0; c < columns; ++c) {
            flipped[c][r] = costs[r][c];
        }
    }
    const std::vector<int> rowOf = matchEveryRow(flipped);
    std::vector<int> columnOf(rows, -1);
    for (std::size_t c = 0; c < columns; ++c) {
        columnOf[static_cast<std::size_t>(rowOf[c])] = static_cast<int>(c);
    }
    return columnOf;
}

}  // namespace ff
