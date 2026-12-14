#pragma once

#include <filesystem>
#include <string>

namespace Paths {

// Finds the folder that holds "levels/". It looks next to the executable,
// then one and two folders up (useful for build/ folders), then the current
// working directory. Returns an empty path and fills 'error' if none matches.
std::filesystem::path findGameDirectory(const char* argv0, std::string& error);

}  // namespace Paths
