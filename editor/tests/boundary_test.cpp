#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <string>

namespace {

namespace fs = std::filesystem;

bool includes(const fs::path& file, const std::string& start) {
    std::ifstream in(file);
    for (std::string line; std::getline(in, line);) {
        if (line.rfind("#include \"" + start, 0) == 0) {  // the line starts with it
            return true;
        }
    }
    return false;
}

// The editor can be changed, or taken out, without touching the rest: only the app's main.cpp
// knows it. This reads the source files, because the compiler has nothing against a wrong include.
TEST(EditorBoundary, OnlyMainKnowsTheEditor) {
    const fs::path root = FLEETFORGE_SOURCE_DIR;
    int checked = 0;
    for (const char* folder : {"apps", "engine", "estimation", "loaders", "render", "tests"}) {
        for (const auto& entry : fs::recursive_directory_iterator(root / folder)) {
            const std::string type = entry.path().extension().string();
            if ((type != ".cpp" && type != ".hpp") || entry.path() == root / "apps/app/main.cpp") {
                continue;
            }
            EXPECT_FALSE(includes(entry.path(), "editor/")) << entry.path();
            ++checked;
        }
    }
    EXPECT_GT(checked, 50);  // it did find the files
    EXPECT_TRUE(includes(root / "apps/app/main.cpp", "editor/ui/map_editor.hpp"));
}

// And the editor doesn't reach into the running simulation's pages: from the app it only uses the
// shared buttons and cards.
TEST(EditorBoundary, TheEditorOnlyUsesSharedPartsOfTheApp) {
    const fs::path root = FLEETFORGE_SOURCE_DIR;
    for (const auto& entry : fs::recursive_directory_iterator(root / "editor")) {
        for (const char* page : {"apps/app/analytics_tab", "apps/app/control_panel",
                                 "apps/app/map_list", "apps/app/saved_runs", "apps/app/compare"}) {
            EXPECT_FALSE(entry.is_regular_file() && includes(entry.path(), page))
                << entry.path() << " includes " << page;
        }
    }
}

}  // namespace
