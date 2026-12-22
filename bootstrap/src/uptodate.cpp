#include "uptodate.h"
#include "overlay.h"
#include "win.h"

#include <algorithm>
#include <filesystem>
#include <regex>

#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace boot
{
    bool sameRelease(const std::string &source, const std::string &game)
    {
        // sc3_build.py writes built_from.ini after each build that succeeded.
        const std::string release = readIni(join(source, "release.ini"))["commit"];
        return !release.empty() && readIni(join(game, "built_from.ini"))["commit"] == release;
    }

    bool gameUpToDate(const std::string &source, const std::string &game, const std::string &build)
    {
        if (!sameRelease(source, game))
            return false;
        // The files overlay::remove() may have written, none of them later than sc3.exe: else a build was stopped since.
        std::error_code error;
        const auto exe = std::filesystem::last_write_time(wide(join(game, "sc3.exe")), error);
        if (error)
            return false;
        for (const char *name : overlay::kPatched)
        {
            const auto written = std::filesystem::last_write_time(wide(join(source, name)), error);
            if (!error && written > exe)
                return false;
        }
        return whole(build);
    }

    bool whole(const std::string &build)
    {
        // Its last step, "stage", is the only one that writes into the game's folder: begun and not ended?
        const std::string state = readFile(join(build, "sc3_build_state.json"));
        return !std::regex_search(state, std::regex(R"re("stage"\s*:\s*\{\s*"done"\s*:\s*false)re"));
    }

    bool moved(const std::string &build)
    {
        // The packs' step depends on this file, a line that ends with the full path of the disc's files, "D:/.../build/disc".
        std::string line = readFile(join(join(build, "build"), "sc3_disc.txt")), now = join(build, "disc");
        const size_t at = line.find(":/");
        if (at == std::string::npos || at == 0)
            return false; // none, or in another form
        line = line.substr(at - 1, line.find_last_not_of(" \r\n") - at + 2);
        std::replace(now.begin(), now.end(), '\\', '/');
        return CompareStringOrdinal(wide(line).c_str(), -1, wide(now).c_str(), -1, TRUE) != CSTR_EQUAL;
    }
}
