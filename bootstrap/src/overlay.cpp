#include "overlay.h"
#include "win.h"

#include <sstream>
#include <utility>

#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace boot::overlay
{
    namespace
    {
        // Every line we added ends with this; a declaration had an empty line after it.
        const std::string kMark = "// Soulcalibur III Access";
        const char *kFiles[] = {"bozo/port/sc3_access_tap.cpp", "bozo/port/sc3_access_abi.h", "bozo/port/sc3_access_options.h",
                                "BozoEngine/runtime/app/sc3_access_window.h", "BozoEngine/runtime/app/sc3_access_rows.h"};
        // 0.8.3 took a flag of 0.8.2's out of these places, and in the recomp's 0.6.0 and later it is theirs: put back. (0.7.0
        // has none of them without it.)
        const std::string kNav = ", ImGuiButtonFlags_EnableNav)";
        const std::pair<std::string, std::string> kNavPlaces[] = {
            {"ImGui::InvisibleButton(id, size);", "ImGui::InvisibleButton(id, size" + kNav + ";"},
            {"ImGui::InvisibleButton(\"##choice\", ImVec2(max.x - min.x, max.y - min.y))",
             "ImGui::InvisibleButton(\"##choice\", ImVec2(max.x - min.x, max.y - min.y)" + kNav},
            {"ImGui::InvisibleButton(id, ImVec2(arrow, height))", "ImGui::InvisibleButton(id, ImVec2(arrow, height)" + kNav},
            {"ImGui::InvisibleButton(text, box);", "ImGui::InvisibleButton(text, box" + kNav + ";"},
            {"ImGui::InvisibleButton(\"##device\", ImVec2(max.x - min.x, max.y - min.y))",
             "ImGui::InvisibleButton(\"##device\", ImVec2(max.x - min.x, max.y - min.y)" + kNav}};

        bool endsWith(const std::string &s, const std::string &end)
        {
            return s.size() >= end.size() && s.compare(s.size() - end.size(), end.size(), end) == 0;
        }

        // The text without our lines; each line keeps its own ending.
        std::string without(const std::string &text)
        {
            std::string out;
            bool declaration = false;
            for (size_t at = 0; at < text.size();)
            {
                const size_t end = text.find('\n', at), next = end == std::string::npos ? text.size() : end + 1;
                const std::string whole = text.substr(at, next - at);
                at = next;
                const std::string line = whole.substr(0, whole.find_last_not_of("\r\n") + 1);
                const bool ours = endsWith(line, kMark);
                if (!ours && !(declaration && line.empty()))
                    out += whole;
                declaration = ours && line.compare(0, 10, "namespace ") == 0;
            }
            return out;
        }

        void restoreNav(std::string &text)
        {
            for (const auto &[bare, whole] : kNavPlaces)
                for (size_t at = text.find(bare); at != std::string::npos; at = text.find(bare, at + whole.size()))
                    text.replace(at, bare.size(), whole);
        }

        bool rewrite(const std::string &path, const std::string &was, const std::string &now, bool &changed, std::string &error)
        {
            if (was == now)
                return true;
            if (!writeFile(path, now))
            {
                error = "could not write " + path;
                return false;
            }
            changed = true;
            return true;
        }
    }

    bool remove(const std::string &source, bool &changed, std::string &error)
    {
        changed = false;
        for (const char *name : kPatched)
        {
            const std::string path = join(source, name), was = readFile(path);
            std::string now = without(was);
            restoreNav(now);
            if (!rewrite(path, was, now, changed, error))
                return false;
        }
        const std::string listing = join(source, "release_files.txt"), was = readFile(listing);
        std::string now;
        std::istringstream lines(was);
        for (std::string line; std::getline(lines, line);)
        {
            const std::string name = line.substr(0, line.find_last_not_of('\r') + 1);
            bool ours = false;
            for (const char *file : kFiles)
                ours = ours || name == file;
            if (!ours)
                now += line + "\n";
        }
        if (!rewrite(listing, was, now, changed, error))
            return false;
        for (const char *file : kFiles)
        {
            const std::string path = join(source, file);
            if (!isFile(path))
                continue;
            if (!DeleteFileW(wide(path).c_str()))
            {
                error = "could not delete " + path;
                return false;
            }
            changed = true;
        }
        return true;
    }
}
