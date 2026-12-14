#include "Paths.h"

#include <system_error>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#elif defined(__APPLE__)
#include <climits>
#include <cstdint>
#include <mach-o/dyld.h>
#else
#include <climits>
#include <unistd.h>
#endif

namespace fs = std::filesystem;

namespace {

// Full path of the running executable, using the OS API when possible.
fs::path executablePath(const char* argv0) {
#ifdef _WIN32
    wchar_t buffer[MAX_PATH];
    const DWORD length = GetModuleFileNameW(nullptr, buffer, MAX_PATH);
    if (length > 0 && length < MAX_PATH) return fs::path(buffer);
#elif defined(__APPLE__)
    char buffer[PATH_MAX];
    std::uint32_t size = sizeof(buffer);
    if (_NSGetExecutablePath(buffer, &size) == 0) return fs::path(buffer);
#else
    char buffer[PATH_MAX];
    const ssize_t length = readlink("/proc/self/exe", buffer, sizeof(buffer) - 1);
    if (length > 0) {
        buffer[length] = '\0';
        return fs::path(buffer);
    }
#endif
    std::error_code ec;
    if (argv0 != nullptr && *argv0 != '\0') return fs::absolute(argv0, ec);
    return {};
}

bool hasLevels(const fs::path& dir) {
    std::error_code ec;
    return !dir.empty() && fs::exists(dir / "levels" / "level1.txt", ec);
}

}  // namespace

namespace Paths {

fs::path findGameDirectory(const char* argv0, std::string& error) {
    std::vector<fs::path> candidates;

    const fs::path exe = executablePath(argv0);
    if (!exe.empty()) {
        const fs::path exeDir = exe.parent_path();
        candidates.push_back(exeDir);
        candidates.push_back(exeDir.parent_path());
        candidates.push_back(exeDir.parent_path().parent_path());
    }
    std::error_code ec;
    const fs::path cwd = fs::current_path(ec);
    if (!ec) candidates.push_back(cwd);

    for (const fs::path& dir : candidates) {
        if (hasLevels(dir)) return dir;
    }

    error = "Could not find the 'levels' folder.\n"
            "Keep the 'levels' folder next to the game executable,\n"
            "or run the game from the project folder.\n";
    return {};
}

}  // namespace Paths
