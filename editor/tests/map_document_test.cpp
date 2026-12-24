#include "editor/core/map_document.hpp"

#include <gtest/gtest.h>

#include "tests/test_helpers.hpp"

namespace ff::editor {
namespace {

using test::makeMap;

MapDocument room() { return {"Room", blankMap(8, 6)}; }

TEST(MapDocument, BrushPaintsEveryCellTheMouseSkipped) {
    MapDocument doc = room();
    doc.beginStroke(Tool::Brush, Cell::Shelf, {1, 1});
    doc.dragTo({4, 1});  // jumps three cells
    doc.dragTo({4, 3});
    doc.endStroke();
    EXPECT_EQ(doc.map(), makeMap({"########", "#SSSS..#", "#...S..#", "#...S..#", "#......#",
                                  "########"}));
}

TEST(MapDocument, LineAndBoxFollowTheMouseInsteadOfLeavingATrail) {
    MapDocument doc = room();
    doc.beginStroke(Tool::Line, Cell::Wall, {1, 1});
    doc.dragTo({1, 4});
    doc.dragTo({4, 4});
    doc.endStroke();
    EXPECT_EQ(doc.map(), makeMap({"########", "##.....#", "#.#....#", "#..#...#", "#...#..#",
                                  "########"}));
    doc.undo();
    doc.beginStroke(Tool::Box, Cell::DropOff, {5, 4});
    doc.dragTo({1, 1});
    doc.dragTo({4, 3});  // backwards from where it started
    doc.endStroke();
    EXPECT_EQ(doc.map(), makeMap({"########", "#......#", "#......#", "#...PP.#", "#...PP.#",
                                  "########"}));
}

TEST(MapDocument, FillStopsAtOtherCellsAndDoesNotLeakThroughCorners) {
    const Map map = makeMap({"######", "#..#.#", "#.#..#", "##...#", "#....#", "######"});
    MapDocument doc("Room", map);
    doc.beginStroke(Tool::Fill, Cell::Shelf, {1, 1});
    doc.dragTo({4, 4});  // dragging a fill does nothing more
    doc.endStroke();
    EXPECT_EQ(doc.map(), makeMap({"######", "#SS#.#", "#S#..#", "##...#", "#....#", "######"}));
}

TEST(MapDocument, DraggingPastTheEdgeStaysOnTheMap) {
    MapDocument doc = room();
    doc.beginStroke(Tool::Box, Cell::Shelf, {6, 4});
    doc.dragTo({500, -20});
    doc.endStroke();
    EXPECT_EQ(doc.map().at(7, 0), Cell::Shelf);
    EXPECT_EQ(doc.map().at(5, 0), Cell::Wall);
}

TEST(MapDocument, AWholeStrokeIsOneStepToUndo) {
    MapDocument doc = room();
    const Map empty = doc.map();
    EXPECT_FALSE(doc.canUndo());
    doc.beginStroke(Tool::Brush, Cell::Shelf, {1, 1});
    doc.dragTo({3, 1});
    doc.dragTo({3, 3});
    doc.undo();  // not halfway a stroke
    doc.endStroke();
    const Map painted = doc.map();
    EXPECT_FALSE(painted == empty);

    doc.undo();
    EXPECT_EQ(doc.map(), empty);
    EXPECT_FALSE(doc.canUndo());
    doc.redo();
    EXPECT_EQ(doc.map(), painted);

    doc.undo();
    doc.beginStroke(Tool::Brush, Cell::Wall, {2, 2});  // another way: nothing left to redo
    doc.endStroke();
    EXPECT_FALSE(doc.canRedo());
}

TEST(MapDocument, AStrokeThatChangesNothingIsNotAStep) {
    MapDocument doc = room();
    doc.beginStroke(Tool::Brush, Cell::Floor, {2, 2});
    doc.endStroke();
    EXPECT_FALSE(doc.canUndo());
}

TEST(MapDocument, UndoHasALimit) {
    MapDocument doc = room();
    for (std::size_t i = 0; i < kUndoSteps + 10; ++i) {
        doc.beginStroke(Tool::Brush, i % 2 == 0 ? Cell::Shelf : Cell::Floor, {2, 2});
        doc.endStroke();
    }
    std::size_t steps = 0;
    for (; doc.canUndo(); ++steps) {
        doc.undo();
    }
    EXPECT_EQ(steps, kUndoSteps);
}

TEST(MapDocument, ResizingMovesTheOuterWallAndKeepsWhatIsInIt) {
    MapDocument doc("Room", makeMap({"######", "#S...#", "#....C", "#....#", "#PP..#", "######"}));
    const Map before = doc.map();
    doc.resize(8, 7);
    EXPECT_EQ(doc.map(), makeMap({"########", "#S.....#", "#......C", "#......#", "#PP....#",
                                  "#......#", "########"}));
    doc.resize(6, 6);  // and back, because only new floor is cut off again
    EXPECT_EQ(doc.map(), before);
    doc.undo();
    doc.undo();
    EXPECT_EQ(doc.map(), before);
}

// The page calls resize() in every frame, also halfway a stroke.
TEST(MapDocument, ResizingToTheSameSizeLeavesAStrokeAlone) {
    MapDocument doc = room();
    doc.beginStroke(Tool::Brush, Cell::Shelf, {1, 1});
    doc.resize(8, 6);
    EXPECT_TRUE(doc.stroking());
    doc.dragTo({3, 1});
    EXPECT_EQ(doc.map().at(3, 1), Cell::Shelf);
}

TEST(MapDocument, SizeHasLimits) {
    MapDocument doc = room();
    doc.resize(1, 1000);
    EXPECT_EQ(doc.map().width(), kMinMapSize);
    EXPECT_EQ(doc.map().height(), kMaxMapHeight);
    doc.undo();
    doc.redo();
    doc.resize(0, kMaxMapHeight + 1);  // already at both limits: not a step
    doc.undo();
    EXPECT_EQ(doc.map(), blankMap(8, 6));
}

TEST(MapDocument, OpeningAnotherMapCanBeUndoneWithItsName) {
    MapDocument doc = room();
    doc.replace("Shop", test::smallShop());
    EXPECT_EQ(doc.name(), "Shop");
    doc.undo();
    EXPECT_EQ(doc.name(), "Room");
    EXPECT_EQ(doc.map(), blankMap(8, 6));
    doc.redo();
    EXPECT_EQ(doc.name(), "Shop");
}

TEST(MapDocument, UndoingAStrokeKeepsANewName) {
    MapDocument doc = room();
    doc.beginStroke(Tool::Brush, Cell::Shelf, {2, 2});
    doc.endStroke();
    doc.rename("Dock");
    doc.undo();
    EXPECT_EQ(doc.name(), "Dock");
}

}  // namespace
}  // namespace ff::editor
