#include "editor/core/map_files.hpp"

#include <algorithm>
#include <cctype>
#include <exception>
#include <filesystem>
#include <fstream>

#include "editor/core/map_document.hpp"
#include "loaders/text_map_loader.hpp"

namespace ff::editor {

namespace {

namespace fs = std::filesystem;

constexpr std::uintmax_t kMaxFileBytes = 1 << 20;  // far more than any map: not a map

// The other direction of cellFromChar() in the text loader. A test saves every kind of cell and
// loads it again, so the two can't drift apart.
char charFor(Cell cell) {
    switch (cell) {
        case Cell::Wall:    return '#';
        case Cell::Shelf:   return 'S';
        case Cell::Floor:   return '.';
        case Cell::DropOff: return 'P';
        case Cell::Charger: return 'C';
        case Cell::NoAccess: return 'X';
    }
    return '.';  // can't happen; keeps the compiler happy
}

}  // namespace

bool isNameCharacter(char c) {
    // unsigned char: isalnum is undefined for negative values, and plain char can be negative.
    const auto u = static_cast<unsigned char>(c);
    return u < 128 && (std::isalnum(u) || c == ' ' || c == '-' || c == '_');
}

std::string mapToText(const Map& map) {
    std::string text;
    for (int y = 0; y < map.height(); ++y) {
        for (int x = 0; x < map.width(); ++x) {
            text += charFor(map.at(x, y));
        }
        text += '\n';
    }
    return text;
}

std::string fileNameFor(const std::string& mapName) {
    std::string file;
    for (const char c : mapName) {
        if (isNameCharacter(c) && c != ' ' && c != '_') {
            file += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        } else if (!file.empty() && file.back() != '_') {
            file += '_';
        }
    }
    while (!file.empty() && file.back() == '_') {
        file.pop_back();
    }
    return (file.empty() ? "map" : file) + ".txt";
}

std::string mapNameFor(const std::string& path) {
    std::string name = fs::path(path).stem().string();
    std::replace_if(
        name.begin(), name.end(), [](char c) { return c == '_' || !isNameCharacter(c); }, ' ');
    name = name.substr(0, kMaxNameLength);
    if (name.find_first_not_of(' ') == std::string::npos) {
        name = "Map";  // nothing left of it
    } else {
        name[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(name[0])));
    }
    return name;
}

OpenedMap openMap(const std::string& path) {
    OpenedMap opened;
    opened.name = mapNameFor(path);
    try {
        if (fs::file_size(path) > kMaxFileBytes) {
            opened.error = "This file is too big to be a map";
            return opened;
        }
        Map map = loadTextMap(path);
        if (map.width() < kMinMapSize || map.height() < kMinMapSize ||
            map.width() > kMaxMapWidth || map.height() > kMaxMapHeight) {
            opened.error = "The map is " + std::to_string(map.width()) + " x " +
                           std::to_string(map.height()) + ". The editor takes " +
                           std::to_string(kMinMapSize) + " x " + std::to_string(kMinMapSize) +
                           " to " + std::to_string(kMaxMapWidth) + " x " +
                           std::to_string(kMaxMapHeight);
            return opened;
        }
        opened.map = std::move(map);
    } catch (const std::exception& error) {
        // The loader starts its messages with the path. You just picked the file, so leave it out.
        std::string text = error.what();
        const std::string prefix = path + ": ";
        if (text.rfind(prefix, 0) == 0) {  // starts with it
            text.erase(0, prefix.size());
        }
        if (!text.empty()) {
            text[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(text[0])));
        }
        opened.error = text;
    }
    return opened;
}

std::vector<std::string> mapFilesIn(const std::string& folder) {
    std::vector<std::string> files;
    std::error_code error;  // with one of these, <filesystem> reports errors instead of throwing
    for (fs::directory_iterator it(folder, error), end; !error && it != end; it.increment(error)) {
        std::error_code ignored;
        if (it->is_regular_file(ignored) && it->path().extension() == ".txt") {
            files.push_back(it->path().generic_string());
        }
    }
    std::sort(files.begin(), files.end());
    return files;
}

std::string saveMap(const std::string& path, const Map& map) {
    std::error_code error;
    fs::create_directories(fs::path(path).parent_path(), error);
    const std::string unfinished = path + ".new";
    std::ofstream file(unfinished);
    file << mapToText(map);
    file.close();  // so that a full disk shows up here
    if (file) {
        fs::rename(unfinished, path, error);
        if (!error) {
            return "";
        }
    }
    fs::remove(unfinished, error);
    return "Can't write " + path;
}

}  // namespace ff::editor
