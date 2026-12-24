#include "changes.h"
#include "win.h"

#include <sstream>
#include <vector>

namespace boot
{
    namespace
    {
        struct Section
        {
            std::string version;
            std::vector<std::string> brief, all; // the entries under "In short", and under every heading
        };

        std::string plain(std::string s) // without Markdown's signs
        {
            for (const char *sign : {"**", "`"})
                for (size_t at; (at = s.find(sign)) != std::string::npos;)
                    s.erase(at, std::string(sign).size());
            return s;
        }
    }

    std::string changesBetween(const std::string &changelog, const std::string &have, const std::string &latest)
    {
        std::vector<Section> sections;
        bool wanted = false, brief = false, entry = false;
        std::istringstream in(changelog);
        std::string line;
        while (std::getline(in, line))
        {
            const size_t from = line.find_first_not_of(" \t\r");
            line = from == std::string::npos ? std::string() : line.substr(from, line.find_last_not_of(" \t\r") - from + 1);
            if (line.compare(0, 3, "## ") == 0)
            {
                // "## [0.9.15] - 2026-12-23"; "[Unreleased]" is no version
                const size_t open = line.find('['), close = line.find(']');
                const std::string version = open < close && close != std::string::npos ? line.substr(open + 1, close - open - 1) : std::string();
                wanted = !version.empty() && version.find_first_not_of("0123456789.") == std::string::npos &&
                         compareVersions(version, have) > 0 && compareVersions(version, latest) <= 0;
                brief = entry = false;
                if (wanted)
                    sections.push_back({version, {}, {}});
            }
            else if (!wanted)
                continue;
            else if (line.compare(0, 4, "### ") == 0)
                brief = line == "### In short", entry = false;
            else if (line.compare(0, 2, "- ") == 0)
            {
                (brief ? sections.back().brief : sections.back().all).push_back(line.substr(2));
                entry = true;
            }
            else if (line.empty())
                entry = false;
            else if (entry) // an entry goes on in the next line
                (brief ? sections.back().brief : sections.back().all).back() += " " + line;
        }
        std::string out;
        for (const Section &s : sections)
        {
            if (sections.size() > 1)
                out += (out.empty() ? "" : "\n") + ("Version " + s.version + ":\n");
            for (const std::string &e : s.brief.empty() ? s.all : s.brief)
                out += plain(e) + "\n";
        }
        if (!out.empty())
            out.pop_back();
        return out;
    }
}
