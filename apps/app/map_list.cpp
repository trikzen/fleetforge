#include "apps/app/map_list.hpp"

#include <algorithm>
#include <charconv>

namespace ff {

namespace {

// Which version of `name` this entry is: 1 for the name itself, 2 for "name 2", 0 for another map.
int versionOf(const std::string& entry, const std::string& name) {
    if (entry == name) {
        return 1;
    }
    if (entry.size() <= name.size() + 1 || entry.compare(0, name.size() + 1, name + " ") != 0) {
        return 0;
    }
    // from_chars: text to number without exceptions, and it says where the number ended.
    int version = 0;
    const char* const end = entry.data() + entry.size();
    const auto [stop, error] = std::from_chars(entry.data() + name.size() + 1, end, version);
    return error == std::errc() && stop == end && version > 1 ? version : 0;
}

}  // namespace

int addMap(Config& config, std::vector<Map>& maps, const std::string& name, const Map& map) {
    int newest = 0;
    for (std::size_t i = 0; i < maps.size(); ++i) {
        const int version = versionOf(config.maps[i].name, name);
        if (version > 0 && maps[i] == map) {
            return static_cast<int>(i);
        }
        newest = std::max(newest, version);
    }
    const std::string shown = newest == 0 ? name : name + " " + std::to_string(newest + 1);

    const auto first = Config{}.maps.size();  // how many came with the app
    if (maps.size() >= first + static_cast<std::size_t>(std::max(1, config.maxAddedMaps))) {
        const auto oldest = static_cast<std::ptrdiff_t>(first);
        maps.erase(maps.begin() + oldest);
        config.maps.erase(config.maps.begin() + oldest);
    }
    maps.push_back(map);
    // No file to load it from: this only names it in the CSV.
    config.maps.push_back({shown, shown});
    return static_cast<int>(maps.size()) - 1;
}

}  // namespace ff
