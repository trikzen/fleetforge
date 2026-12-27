#pragma once

#include <optional>
#include <string>
#include <utility>
#include <vector>

// The system's own "choose a file" window, for the desktop. There is no window code here: another
// program shows the file window, and tells us the answer in the text it prints.
namespace ff::editor {

// Another program that runs next to ours. Its output is collected without ever waiting for it, so
// the app goes on drawing. Only works on Linux; anywhere else it never starts.
class ChildProgram {
public:
    ChildProgram() = default;
    ~ChildProgram();  // stops the program if it is still running
    ChildProgram(const ChildProgram&) = delete;
    ChildProgram& operator=(const ChildProgram&) = delete;

    // The program and its arguments. They are handed over as they are, with no shell in between, so
    // a file name with spaces, quotes or a $ is only ever a file name.
    bool start(const std::vector<std::string>& command);
    bool running() const { return process_ > 0; }

    struct Result {
        int exitCode = -1;  // 0 is good; -1 if it was stopped
        std::string output;
    };
    // Call it every frame: gives the result once, when the program has ended.
    std::optional<Result> poll();

private:
    int process_ = 0;  // 0: none
    [[maybe_unused]] int pipe_ = -1;  // not used where no program can be started
    std::string output_;
};

// How to ask for a file on this computer.
struct PickerCommands {
    std::vector<std::string> ask;  // prints the path that was chosen; empty: there is no way to ask
    // Turns that path into one we can open, with the path as last argument. Empty: it is one already.
    std::vector<std::string> convert;
    int cancelCode = 0;  // the exit code after Cancel; 0: it just prints nothing
};

// Linux inside Windows (WSL): the window is shown by Windows, which doesn't let files be dropped
// on it.
bool insideWindows();
PickerCommands pickerForThisComputer();

class FilePicker {
public:
    explicit FilePicker(PickerCommands commands) : commands_(std::move(commands)) {}

    enum class State { Ready, Open, Failed, Missing };  // Failed: it didn't work, but may next time
    State state() const;

    void open();  // does nothing if it is open already
    // Call it every frame: gives the path once, when one was chosen.
    std::optional<std::string> poll();

private:
    PickerCommands commands_;
    ChildProgram program_;
    bool converting_ = false;
    bool failed_ = false;
};

// What the Open screen says about files from elsewhere. Only offers what works here.
std::string importHint(FilePicker::State state, bool canDrop);

}  // namespace ff::editor
