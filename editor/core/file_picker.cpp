#include "editor/core/file_picker.hpp"

#include <cstdlib>
#include <filesystem>
#include <sstream>

#if defined(__linux__) && !defined(__EMSCRIPTEN__)
#define FLEETFORGE_CAN_START_PROGRAMS
#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

#include <array>
#include <cerrno>
#endif

namespace ff::editor {

#if defined(FLEETFORGE_CAN_START_PROGRAMS)

ChildProgram::~ChildProgram() {
    if (running()) {
        kill(process_, SIGKILL);
        waitpid(process_, nullptr, 0);
        close(pipe_);
    }
}

bool ChildProgram::start(const std::vector<std::string>& command) {
    int ends[2];  // what is written to ends[1] can be read from ends[0]
    if (running() || command.empty() || pipe2(ends, O_CLOEXEC) != 0) {
        return false;
    }
    std::vector<char*> arguments;
    for (const std::string& argument : command) {
        arguments.push_back(const_cast<char*>(argument.c_str()));  // C's way; nobody writes to it
    }
    arguments.push_back(nullptr);

    posix_spawn_file_actions_t files;
    posix_spawn_file_actions_init(&files);
    posix_spawn_file_actions_adddup2(&files, ends[1], STDOUT_FILENO);
    // Or it would take what you type in the terminal.
    posix_spawn_file_actions_addopen(&files, STDIN_FILENO, "/dev/null", O_RDONLY, 0);
    pid_t process = 0;
    const int error =
        posix_spawnp(&process, arguments[0], &files, nullptr, arguments.data(), environ);
    posix_spawn_file_actions_destroy(&files);
    close(ends[1]);  // only the program has it now, so reading ends when the program does
    if (error != 0) {
        close(ends[0]);
        return false;
    }
    fcntl(ends[0], F_SETFL, O_NONBLOCK);  // read() gives up instead of waiting
    process_ = process;
    pipe_ = ends[0];
    output_.clear();
    return true;
}

std::optional<ChildProgram::Result> ChildProgram::poll() {
    if (!running()) {
        return std::nullopt;
    }
    std::array<char, 1024> part{};
    ssize_t got = 0;
    while ((got = read(pipe_, part.data(), part.size())) > 0) {
        output_.append(part.data(), static_cast<std::size_t>(got));
    }
    if (got < 0 && (errno == EAGAIN || errno == EINTR)) {
        return std::nullopt;  // still going
    }
    int status = 0;
    if (waitpid(process_, &status, WNOHANG) == 0) {
        return std::nullopt;  // it has stopped writing, but is not quite gone
    }
    close(pipe_);
    process_ = 0;
    return Result{WIFEXITED(status) ? WEXITSTATUS(status) : -1, output_};
}

#else

ChildProgram::~ChildProgram() = default;
bool ChildProgram::start(const std::vector<std::string>&) { return false; }
std::optional<ChildProgram::Result> ChildProgram::poll() { return std::nullopt; }

#endif

namespace {

// Where a program is, looking in the folders of PATH as a terminal does. Empty if nowhere.
std::string findProgram(const std::string& name) {
    const char* path = std::getenv("PATH");
    std::istringstream folders(path != nullptr ? path : "");
    for (std::string folder; std::getline(folders, folder, ':');) {
        std::error_code ignored;
        const std::filesystem::path file = std::filesystem::path(folder) / name;
        if (std::filesystem::is_regular_file(file, ignored)) {
            return file.string();
        }
    }
    return "";
}

// Runs in Windows PowerShell. Nothing is ever filled in here, so it can't be made to do something
// else. The path goes out as UTF-8 bytes: PowerShell's normal output would turn letters that the
// terminal's old alphabet doesn't have into question marks.
constexpr const char* kWindowsFileWindow = R"(
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Windows.Forms
$onTop = New-Object System.Windows.Forms.Form -Property @{ TopMost = $true; ShowInTaskbar = $false }
$window = New-Object System.Windows.Forms.OpenFileDialog
$window.Title = 'Open a map'
$window.Filter = 'Maps (*.txt)|*.txt|All files|*.*'
try {  # Sharp on a scaled screen, and not hidden behind our own window. Not worth failing for.
    Add-Type -Namespace FleetForge -Name Native -MemberDefinition @'
[DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
[DllImport("user32.dll")] public static extern IntPtr GetWindow(IntPtr window, uint which);
[DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr window);
[DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr window, IntPtr after, int x, int y, int width, int height, uint flags);
'@
    [void][FleetForge.Native]::SetProcessDPIAware()
    # ShowDialog() only returns when the window is closed, so a timer lifts it once it is there.
    $timer = New-Object System.Windows.Forms.Timer -Property @{ Interval = 50 }
    $timer.Add_Tick({
        $shown = [FleetForge.Native]::GetWindow($onTop.Handle, 6)  # 6: the window that belongs to it
        if ($shown -ne [IntPtr]::Zero -and $shown -ne $onTop.Handle) {
            $timer.Stop()
            [void][FleetForge.Native]::SetWindowPos($shown, [IntPtr](-1), 0, 0, 0, 0, 3)  # topmost
            [void][FleetForge.Native]::SetForegroundWindow($shown)
        }
    })
    $timer.Start()
} catch {}
if ($window.ShowDialog($onTop) -eq 'OK') {
    $bytes = [Text.Encoding]::UTF8.GetBytes($window.FileName)
    $out = [Console]::OpenStandardOutput()
    $out.Write($bytes, 0, $bytes.Length)
    $out.Flush()
}
exit 0
)";

}  // namespace

bool insideWindows() { return std::getenv("WSL_DISTRO_NAME") != nullptr; }

PickerCommands pickerForThisComputer() {
    if (insideWindows()) {
        std::string powershell = findProgram("powershell.exe");
        if (powershell.empty()) {  // WSL can be set up to leave the Windows folders out of PATH
            powershell = "/mnt/c/Windows/System32/WindowsPowerShell/v1.0/powershell.exe";
        }
        std::error_code ignored;
        if (std::filesystem::exists(powershell, ignored)) {
            // wslpath: C:\maps\a.txt -> /mnt/c/maps/a.txt
            return {{powershell, "-NoProfile", "-STA", "-Command", kWindowsFileWindow},
                    {"wslpath", "-u"},
                    0};
        }
    }
    if (const std::string zenity = findProgram("zenity"); !zenity.empty()) {
        return {{zenity, "--file-selection", "--title=Open a map", "--file-filter=*.txt"}, {}, 1};
    }
    if (const std::string kdialog = findProgram("kdialog"); !kdialog.empty()) {
        return {{kdialog, "--title", "Open a map", "--getopenfilename", ".", "*.txt"}, {}, 1};
    }
    return {};
}

FilePicker::State FilePicker::state() const {
    if (program_.running()) {
        return State::Open;
    }
    if (commands_.ask.empty()) {
        return State::Missing;
    }
    return failed_ ? State::Failed : State::Ready;
}

void FilePicker::open() {
    if (program_.running() || commands_.ask.empty()) {
        return;
    }
    converting_ = false;
    failed_ = !program_.start(commands_.ask);
}

std::optional<std::string> FilePicker::poll() {
    std::optional<ChildProgram::Result> result = program_.poll();
    if (!result) {
        return std::nullopt;
    }
    std::string& path = result->output;
    if (!path.empty() && path.back() == '\n') {
        path.pop_back();  // only the one the program added
    }
    const bool cancelled = !converting_ && path.empty() &&
                           (result->exitCode == 0 || result->exitCode == commands_.cancelCode);
    if (cancelled) {
        return std::nullopt;
    }
    if (result->exitCode != 0 || path.empty()) {
        failed_ = true;
        return std::nullopt;
    }
    if (!converting_ && !commands_.convert.empty()) {
        std::vector<std::string> convert = commands_.convert;
        convert.push_back(path);
        converting_ = true;
        failed_ = !program_.start(convert);
        return std::nullopt;
    }
    return path;
}

std::string importHint(FilePicker::State state, bool canDrop) {
    switch (state) {
        case FilePicker::State::Ready:
            return canDrop ? "Drop a .txt map here, or click to browse"
                           : "Click to choose a .txt map";
        case FilePicker::State::Open:
            return "Choose a map in the file window";
        case FilePicker::State::Failed:
            return "That didn't work. Try again, or copy the map into maps/";
        case FilePicker::State::Missing:
            return canDrop ? "Drop a .txt map here"
                           : "Copy your .txt map into maps/, then press Open again";
    }
    return "";  // can't happen; keeps the compiler happy
}

}  // namespace ff::editor
