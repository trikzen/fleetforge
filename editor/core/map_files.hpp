#pragma once

#include <string>
#include <vector>

#include "engine/map.hpp"

namespace ff::editor {

// The map in the text format that loadTextMap() reads, one line per row.
std::string mapToText(const Map& map);

constexpr int kMaxNameLength = 20;
// Letters, digits, spaces, - and _. No commas or dots, because the name also ends up in the CSV.
bool isNameCharacter(char c);

// "My warehouse" <-> "my_warehouse.txt". Only small letters, digits, - and _ go in a file name.
std::string fileNameFor(const std::string& mapName);
std::string mapNameFor(const std::string& path);

// A map file that was read, or the reason it couldn't be.
struct OpenedMap {
    std::string name;
    Map map{1, 1};
    std::string error;  // empty if it worked; otherwise says what is wrong, with row and column
    bool ok() const { return error.empty(); }
};

// Never throws: a bad file, or a map the editor has no room for, gives an error text.
OpenedMap openMap(const std::string& path);

// The .txt files in a folder, in alphabetical order. Empty if there is no such folder.
std::vector<std::string> mapFilesIn(const std::string& folder);

// Writes the map, and makes the folder if needed. Returns what went wrong, or an empty string.
// The old file is only replaced once the new one is completely written.
std::string saveMap(const std::string& path, const Map& map);

}  // namespace ff::editor
