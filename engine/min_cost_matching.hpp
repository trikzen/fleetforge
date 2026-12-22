#pragma once

#include <vector>

namespace ff {

// Pairs up rows and columns (robots and orders) so that the total cost of all pairs is as low
// as possible. costs[row][column]; every row must be equally long. Each row and each column is
// used at most once, and as many pairs are made as fit: the smaller of the two counts.
// Returns, for each row, its column, or -1 if there were too few columns.
//
// This is the Hungarian algorithm. Trying every combination would take n! steps (10 robots and
// 10 orders: 3.6 million); this takes about n x n x m.
std::vector<int> minCostMatching(const std::vector<std::vector<double>>& costs);

}  // namespace ff
