#include "editor/core/file_picker.hpp"

#include <gtest/gtest.h>

#include <chrono>
#include <thread>

#if defined(__linux__)  // the only system where the picker starts other programs

namespace ff::editor {
namespace {

using State = FilePicker::State;

// Small programs that every Linux has stand in for the file window.
std::vector<std::string> shell(const std::string& script) { return {"sh", "-c", script}; }

// What the app does, one poll per frame, until the picker is done.
std::optional<std::string> waitFor(FilePicker& picker) {
    for (int i = 0; i < 1000 && picker.state() == State::Open; ++i) {
        if (auto path = picker.poll()) {
            return path;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    return std::nullopt;
}

TEST(FilePicker, GivesTheChosenPathOnce) {
    FilePicker picker({shell("echo '/tmp/my maps/größe 日本.txt'"), {}, 1});
    EXPECT_EQ(picker.state(), State::Ready);
    picker.open();
    EXPECT_EQ(picker.state(), State::Open);
    EXPECT_EQ(waitFor(picker), "/tmp/my maps/größe 日本.txt");
    EXPECT_EQ(picker.state(), State::Ready);
    EXPECT_EQ(picker.poll(), std::nullopt);
}

// A file name is text, never a command: it reaches the second program exactly as it was.
TEST(FilePicker, AFileNameIsNeverRun) {
    const std::string name = R"(C:\a b\$(touch oops) `x` "y"; & 'z'.txt)";
    FilePicker picker({{"printf", "%s", name}, {"printf", "/mnt/%s"}, 0});
    picker.open();
    EXPECT_EQ(waitFor(picker), "/mnt/" + name);
}

TEST(FilePicker, CancelIsNotAnError) {
    for (const int code : {0, 1}) {  // Windows prints nothing; zenity and kdialog also give a 1
        FilePicker picker({shell("exit " + std::to_string(code)), {"false"}, code});
        picker.open();
        EXPECT_EQ(waitFor(picker), std::nullopt);
        EXPECT_EQ(picker.state(), State::Ready);
    }
}

TEST(FilePicker, SaysWhenItDidNotWorkAndCanBeTriedAgain) {
    const std::vector<PickerCommands> broken = {
        {{"/no/such/program"}, {}, 1},
        {shell("exit 3"), {}, 1},
        {shell("echo a.txt"), {"false"}, 1},             // the path can't be converted
        {shell("echo a.txt"), {"/no/such/program"}, 1},
    };
    for (const PickerCommands& commands : broken) {
        FilePicker picker(commands);
        picker.open();
        EXPECT_EQ(waitFor(picker), std::nullopt);
        EXPECT_EQ(picker.state(), State::Failed);
    }
}

TEST(FilePicker, NeverWaitsForTheFileWindow) {
    const auto start = std::chrono::steady_clock::now();
    {
        FilePicker picker({{"sleep", "30"}, {}, 1});
        picker.open();
        picker.open();  // a second click changes nothing
        EXPECT_EQ(picker.poll(), std::nullopt);
        EXPECT_EQ(picker.state(), State::Open);
    }  // closing the app now stops the program
    EXPECT_LT(std::chrono::steady_clock::now() - start, std::chrono::seconds(5));
}

TEST(FilePicker, OnlyOffersWhatWorks) {
    FilePicker none({});
    none.open();
    EXPECT_EQ(none.state(), State::Missing);

    EXPECT_EQ(importHint(State::Ready, true), "Drop a .txt map here, or click to browse");
    for (const State state : {State::Ready, State::Open, State::Failed, State::Missing}) {
        EXPECT_EQ(importHint(state, false).find("Drop"), std::string::npos);
    }
    EXPECT_NE(importHint(State::Missing, false).find("maps/"), std::string::npos);
}

}  // namespace
}  // namespace ff::editor

#endif
