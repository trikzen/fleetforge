#include "editor/ui/pick_file.hpp"

#include "editor/core/file_picker.hpp"
#include "raylib.h"

#if defined(__EMSCRIPTEN__)
#include <emscripten/em_js.h>

#include <array>

// JavaScript inside C++, see apps/app/save_csv.cpp. A picked file is put in the page's own little
// file system, which exists only in memory, so the normal map loader can read it there.
// clang-format off
EM_JS_DEPS(pick_map, "$UTF8ToString,$stringToUTF8,$FS");
EM_JS(void, openFileWindow, (int maxBytes), {
    const input = document.createElement('input');
    input.type = 'file';
    input.accept = '.txt,text/plain';
    input.onchange = async () => {
        const file = input.files[0];
        if (!file) return;
        // Only the first part of a huge file: enough to see that it is too big.
        const bytes = new Uint8Array(await file.slice(0, maxBytes).arrayBuffer());
        const folder = '/picked';
        if (!FS.analyzePath(folder).exists) FS.mkdir(folder);
        const path = folder + '/' + file.name.replaceAll('/', '_').slice(-100);
        FS.writeFile(path, bytes);
        Module.pickedMap = path;
    };
    input.click();
});
EM_JS(int, takePickedPath, (char* path, int size), {
    if (!Module.pickedMap) return 0;
    stringToUTF8(Module.pickedMap, path, size);
    Module.pickedMap = null;
    return 1;
});
EM_JS(void, downloadTextFile, (const char* name, const char* text), {
    const url = URL.createObjectURL(new Blob([UTF8ToString(text)], {type: 'text/plain'}));
    const link = document.createElement('a');
    link.href = url;
    link.download = UTF8ToString(name);
    document.body.appendChild(link);
    link.click();
    link.remove();
    setTimeout(() => URL.revokeObjectURL(url), 10000);
});
// clang-format on
#endif

namespace ff::editor {

namespace {

// Made the first time it is needed. `static` in a function, as in C, but C++ also runs its
// destructor when the app closes: that stops a file window that is still open.
FilePicker& picker() {
    static FilePicker picker(pickerForThisComputer());
    return picker;
}

}  // namespace

void askForFile() {
#if defined(__EMSCRIPTEN__)
    openFileWindow(2 << 20);
#else
    picker().open();
#endif
}

bool canAskForFile() {
    const FilePicker::State state = picker().state();
    return kInBrowser || state == FilePicker::State::Ready || state == FilePicker::State::Failed;
}

std::string fileHint() {
    return kInBrowser ? importHint(FilePicker::State::Ready, true)
                      : importHint(picker().state(), !insideWindows());
}

std::optional<std::string> takeFile() {
#if defined(__EMSCRIPTEN__)
    std::array<char, 512> picked{};
    if (takePickedPath(picked.data(), static_cast<int>(picked.size())) != 0) {
        return picked.data();
    }
#else
    if (std::optional<std::string> picked = picker().poll()) {
        return picked;
    }
#endif
    if (!IsFileDropped()) {
        return std::nullopt;
    }
    const FilePathList dropped = LoadDroppedFiles();
    std::optional<std::string> path;
    if (dropped.count > 0) {
        path = dropped.paths[0];
    }
    UnloadDroppedFiles(dropped);
    return path;
}

void downloadText([[maybe_unused]] const std::string& fileName,
                  [[maybe_unused]] const std::string& text) {
#if defined(__EMSCRIPTEN__)
    downloadTextFile(fileName.c_str(), text.c_str());
#endif
}

}  // namespace ff::editor
