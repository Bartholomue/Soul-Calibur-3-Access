#include "disc.h"

#include <algorithm>
#include <iterator>
#include <regex>

namespace boot
{
    namespace
    {
        struct Disc
        {
            const char *serial, *program; // the SHA-1 of its program: RELEASES in the recomp's sc3_build.py
        };
        // To support another one, add it here (and its addresses to the DLL: guest::usaDisc()).
        constexpr Disc kSupported[] = {
            {"SLUS-21216", "9bbb67a70137052931bc245855eedeee6bbe5b49"}, // USA
        };
    }

    bool supportedDisc(const std::string &what)
    {
        if (what.find("fan mod") != std::string::npos) // the Arcade Edition has the USA disc's serial
            return false;
        std::smatch m;
        if (!std::regex_search(what, m, std::regex("[A-Z]{4}-[0-9]{5}")))
            return true;
        return std::any_of(std::begin(kSupported), std::end(kSupported), [&](const Disc &d) { return m[0] == d.serial; });
    }

    bool supportedGame(const std::string &json)
    {
        std::smatch m;
        if (!std::regex_search(json, m, std::regex(R"re("elf_sha1"\s*:\s*"([0-9a-f]{40})")re")))
            return true;
        return std::any_of(std::begin(kSupported), std::end(kSupported), [&](const Disc &d) { return m[1] == d.program; });
    }
}
