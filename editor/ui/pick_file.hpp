#pragma once

#include <optional>
#include <string>

// Map files between the app and the computer it runs on. A browser page can't look in your
// folders: it can only ask you to pick a file, and offer one as a download. On the desktop the
// file window is another program, see editor/core/file_picker.hpp.
namespace ff::editor {

#if defined(__EMSCRIPTEN__)
constexpr bool kInBrowser = true;
#else
constexpr bool kInBrowser = false;
#endif

// Opens the file window of the browser or the computer. Call it right after a click, or the browser
// refuses. The answer comes later, from takeFile().
void askForFile();
bool canAskForFile();     // false while it is open, or if there is no such window here
std::string fileHint();  // what to say about it: only offers what works here

// The path of a file that was picked, or dropped on the window, since the last call.
std::optional<std::string> takeFile();

// Offers a text file as a download. Does nothing on the desktop.
void downloadText(const std::string& fileName, const std::string& text);

}  // namespace ff::editor
