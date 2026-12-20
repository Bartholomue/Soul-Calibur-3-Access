#include "uptodate.h"
#include "overlay.h"
#include "win.h"

#include <filesystem>
#include <regex>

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
        // Its last step, "stage", is the only one that writes into the game's folder: begun and not ended?
        const std::string state = readFile(join(build, "sc3_build_state.json"));
        return !std::regex_search(state, std::regex(R"re("stage"\s*:\s*\{\s*"done"\s*:\s*false)re"));
    }
}
