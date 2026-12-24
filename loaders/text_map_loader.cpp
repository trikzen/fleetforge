#include "loaders/text_map_loader.hpp"

#include <fstream>
#include <optional>
#include <stdexcept>
#include <vector>

namespace ff {

namespace {  // private to this file, like `static` functions in C

std::optional<Cell> cellFromChar(char c) {
    switch (c) {
        case '#': return Cell::Wall;
        case 'S': return Cell::Shelf;
        case '.': return Cell::Floor;
        case 'P': return Cell::DropOff;
        case 'C': return Cell::Charger;
        case 'X': return Cell::NoAccess;
        default:  return std::nullopt;
    }
}

std::vector<std::string> readLines(const std::string& path) {
    std::ifstream file(path);
    if (!file) {
        throw std::runtime_error("cannot open map file '" + path + "'");
    }

    std::vector<std::string> lines;
    std::string line;
    while (std::getline(file, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();  // files saved on Windows end lines with \r\n
        }
        lines.push_back(line);
    }
    if (file.bad() || !file.eof()) {
        throw std::runtime_error("cannot read map file '" + path + "'");
    }

    while (!lines.empty() && lines.back().empty()) {
        lines.pop_back();  // ignore blank lines at the end
    }
    return lines;
}

}  // namespace

Map loadTextMap(const std::string& path) {
    const std::vector<std::string> lines = readLines(path);
    if (lines.empty() || lines[0].empty()) {
        throw std::runtime_error(path + ": the map is empty or starts with a blank line");
    }

    const std::size_t width = lines[0].size();
    Map map(static_cast<int>(width), static_cast<int>(lines.size()));

    for (std::size_t row = 0; row < lines.size(); ++row) {
        const std::string where = path + ": row " + std::to_string(row + 1);

        if (lines[row].size() != width) {
            throw std::runtime_error(where + " has " + std::to_string(lines[row].size()) +
                                     " cells, but row 1 has " + std::to_string(width));
        }
        for (std::size_t col = 0; col < width; ++col) {
            const std::optional<Cell> cell = cellFromChar(lines[row][col]);
            if (!cell) {
                throw std::runtime_error(where + ", column " + std::to_string(col + 1) +
                                         ": unknown character '" + lines[row][col] + "'");
            }
            map.set(static_cast<int>(col), static_cast<int>(row), *cell);
        }
    }
    return map;
}

}  // namespace ff
