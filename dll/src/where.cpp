#include "where.h"
#include "guest.h"

#include <algorithm>
#include <atomic>
#include <cstdio>

#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace sc3a::where
{
    namespace
    {
        std::atomic<uint32_t> g_frame{0}, g_scene{~0u}, g_phase{0};
        std::atomic<bool> g_paused{false};

        const char *sceneName(uint32_t scene)
        {
            switch (scene)
            {
            case 6: return "title screen";
            case 7: return "menus";
            case guest::kFightScene: return "fight"; // the Museum's viewer too
            case 11: return "character, weapon or stage select";
            case 12: return "opening";
            case 16: return "GAME OVER";
            case 17: return "saving";
            case 22: return "World Competition";
            case 35: return "memory card check";
            case 37: return "Shop";
            case 39: return "Character Creation";
            case 40: return "Standard Character Color Edit";
            case 41: return "Chronicles' menu";
            case 43: return "Chronicles' first story";
            case 44: return "Chronicles";
            case 46: return "credits";
            case 47: return "Mission Select";
            case 48: return "Glossary";
            case 49: return "Produced by NAMCO";
            default: return nullptr;
            }
        }

        std::string phaseName(uint32_t phase)
        {
            switch (phase)
            {
            case 0: return "not set up";
            case 1: return "round announced";
            case 2: return "round on";
            case 3: return "round over";
            case 4: return "replay";
            case 5: return "who won";
            case 6:
            case 7: return "introductions";
            case 8: return "CONTINUE?";
            case 0xA: return "next round set up";
            case 0x16:
            case 0x19: return "story scene";
            case 0x17: return "ending";
            case 0x18: return "story pages";
            case 0x1B: return "Tutorial's menus";
            case 0x20: return "at its end";
            default: return "phase " + std::to_string(phase);
            }
        }

        // The value of "name = value" in a small text file.
        std::string value(const std::string &text, const std::string &name)
        {
            for (size_t at = 0; at < text.size();)
            {
                const size_t end = std::min(text.find('\n', at), text.size());
                std::string line = text.substr(at, end - at);
                at = end + 1;
                if (!line.empty() && line.back() == '\r')
                    line.pop_back();
                if (line.compare(0, name.size() + 3, name + " = ") == 0)
                    return line.substr(name.size() + 3);
            }
            return {};
        }
    }

    void frame(uint32_t frame, uint32_t scene)
    {
        g_frame = frame, g_scene = scene;
        const uint32_t at = scene == guest::kFightScene ? guest::g_host.addr_fight_phase : 0;
        g_phase = at != 0 ? guest::u32(at) : ~0u;
        g_paused = at != 0 && guest::u32(at + guest::kPause) != 0;
    }

    std::string scene(uint32_t scene)
    {
        if (scene == ~0u)
            return "none";
        const char *name = sceneName(scene);
        return std::to_string(scene) + (name != nullptr ? std::string(" ") + name : std::string());
    }

    std::string now()
    {
        std::string out = "frame " + std::to_string(g_frame) + ", scene " + scene(g_scene);
        if (g_phase != ~0u && g_scene == guest::kFightScene)
            out += ", " + phaseName(g_phase) + (g_paused ? ", paused" : "");
        return out;
    }

    uint32_t frameNumber() { return g_frame; }

    std::string recompVersion(const std::string &game)
    {
        std::wstring path(32768, L'\0');
        path.resize(GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size())));
        std::string text;
        if (FILE *f = _wfopen((path.substr(0, path.find_last_of(L"\\/") + 1) + L"built_from.ini").c_str(), L"rb"))
        {
            char part[4096];
            text.assign(part, std::fread(part, 1, sizeof part, f));
            std::fclose(f);
        }
        const std::string engine = value(text, "engine_version");
        return game + (engine.empty() ? "" : ", engine " + engine);
    }
}
