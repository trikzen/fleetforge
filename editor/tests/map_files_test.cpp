#include "editor/core/map_files.hpp"

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>

#include "editor/core/map_document.hpp"
#include "loaders/text_map_loader.hpp"
#include "tests/test_helpers.hpp"

namespace ff::editor {
namespace {

// A folder of its own for each test, removed afterwards. ctest runs tests side by side.
class MapFiles : public ::testing::Test {
protected:
    void SetUp() override {
        folder_ = ::testing::TempDir() + "fleetforge-" +
                  ::testing::UnitTest::GetInstance()->current_test_info()->name();
        std::filesystem::remove_all(folder_);
        std::filesystem::create_directories(folder_);
    }
    void TearDown() override { std::filesystem::remove_all(folder_); }

    std::string write(const std::string& name, const std::string& text) const {
        std::ofstream(folder_ + "/" + name) << text;
        return folder_ + "/" + name;
    }
    std::string folder_;
};

TEST_F(MapFiles, SavingAndLoadingGivesTheSameMap) {
    Map map = blankMap(9, 7);
    map.set(2, 2, Cell::Shelf);
    map.set(3, 5, Cell::DropOff);
    map.set(0, 3, Cell::Charger);
    map.set(5, 4, Cell::NoAccess);
    const std::string path = folder_ + "/new/folder/my_map.txt";
    EXPECT_EQ(saveMap(path, map), "");
    EXPECT_EQ(loadTextMap(path), map);
    const OpenedMap opened = openMap(path);
    EXPECT_TRUE(opened.ok()) << opened.error;
    EXPECT_EQ(opened.map, map);
    EXPECT_EQ(opened.name, "My map");

    map.set(2, 2, Cell::Floor);
    EXPECT_EQ(saveMap(path, map), "");  // over the old one
    EXPECT_EQ(loadTextMap(path), map);
    EXPECT_EQ(mapFilesIn(folder_ + "/new/folder"), std::vector<std::string>{path});
}

TEST_F(MapFiles, SavingWhereItCannotSaysSo) {
    const std::string file = write("file.txt", "x");
    EXPECT_NE(saveMap(file + "/map.txt", blankMap(6, 6)), "");
}

TEST_F(MapFiles, BadFilesGiveAMessageWithRowAndColumn) {
    const auto errorOf = [&](const std::string& text) { return openMap(write("m.txt", text)).error; };
    EXPECT_EQ(errorOf("######\n#..Q.#\n"), "Row 2, column 4: unknown character 'Q'");
    EXPECT_EQ(errorOf("######\n#...#\n"), "Row 2 has 5 cells, but row 1 has 6");
    EXPECT_NE(errorOf(""), "");
    EXPECT_NE(errorOf("\n\n"), "");
    EXPECT_NE(errorOf(std::string("\x89PNG\0\1\2", 7)), "");
    EXPECT_NE(errorOf(std::string(2 << 20, '#')), "");
    EXPECT_EQ(errorOf("####\n#..#\n####\n"),
              "The map is 4 x 3. The editor takes 6 x 6 to 60 x 40");
    EXPECT_NE(openMap(folder_ + "/nothing.txt").error, "");
    EXPECT_NE(openMap(folder_).error, "");
    EXPECT_TRUE(mapFilesIn(folder_ + "/nothing").empty());
}

TEST(MapNames, BecomeFileNamesAndBack) {
    EXPECT_EQ(fileNameFor("My warehouse"), "my_warehouse.txt");
    EXPECT_EQ(fileNameFor("  Dock  B-2 "), "dock_b-2.txt");
    EXPECT_EQ(fileNameFor("../../etc/x"), "etc_x.txt");  // never leaves the folder
    EXPECT_EQ(fileNameFor(""), "map.txt");
    EXPECT_EQ(mapNameFor("maps/saved/my_warehouse.txt"), "My warehouse");
    EXPECT_EQ(mapNameFor("a,b.c.txt"), "A b c");
    EXPECT_EQ(mapNameFor("___.txt"), "Map");
    EXPECT_EQ(mapNameFor(std::string(50, 'a') + ".txt").size(), std::size_t{kMaxNameLength});
}

}  // namespace
}  // namespace ff::editor
