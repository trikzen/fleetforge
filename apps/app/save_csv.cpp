#include "apps/app/save_csv.hpp"

#include <ctime>
#include <filesystem>
#include <fstream>
#include <sstream>

#include "engine/run_csv.hpp"

#if defined(__EMSCRIPTEN__)
#include <emscripten/em_js.h>

// JavaScript inside C++: em_js makes a function of it that C++ can call. The browser has no folder
// to write to, so this offers the text as a file and clicks the link for you.
// clang-format off
EM_JS_DEPS(download_csv, "$UTF8ToString");
EM_JS(void, downloadCsv, (const char* name, const char* text), {
    const url = URL.createObjectURL(new Blob([UTF8ToString(text)], {type: 'text/csv'}));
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

namespace ff {

namespace {

// "app-20261223-181500.csv": the time, so an export never replaces an older one.
std::string fileName() {
    const std::time_t now = std::time(nullptr);
    char text[40];
    std::strftime(text, sizeof text, "app-%Y%m%d-%H%M%S.csv", std::localtime(&now));
    return text;
}

}  // namespace

std::string saveCsv(const RunSummary& run) {
    const std::string name = fileName();
#if defined(__EMSCRIPTEN__)
    std::ostringstream text;
    writeCsv(text, run);
    downloadCsv(name.c_str(), text.str().c_str());
    return "downloaded " + name;
#else
    // The same folder as batch mode's default. The error_code version doesn't throw; if the folder
    // can't be made, opening the file fails too.
    std::error_code ignored;
    std::filesystem::create_directories("results", ignored);
    const std::string path = "results/" + name;
    std::ofstream file(path);
    writeCsv(file, run);
    file.close();  // so that a full disk shows up here
    return file ? "saved " + path : "can't write " + path;
#endif
}

}  // namespace ff
