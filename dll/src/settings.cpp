#include "settings.h"
#include "log.h"
#include "utf.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <iterator>
#include <sstream>

#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace sc3a::settings
{
    namespace
    {
        struct Entry
        {
            const char *section, *name;
            const char *off, *on; // a switch's words in the file; null for a number
            int low, high, normal; // a number's range and default; a switch's default is normal
            // As the file had them before: its names, the newest first, and a switch's words. The value is carried over.
            const char *was = nullptr, *before = nullptr, *offWas = nullptr, *onWas = nullptr;
        };
        constexpr Entry kEntries[Options] = {
            {"descriptions", "characters", "manual", "automatic", 0, 1, 0},
            {"descriptions", "costumes", "manual", "automatic", 0, 1, 0},
            {"descriptions", "created_characters", "manual", "automatic", 0, 1, 0},
            {"descriptions", "stages", "manual", "automatic", 0, 1, 0},
            {"descriptions", "weapons", "manual", "automatic", 0, 1, 0},
            {"descriptions", "weapon_effects", "manual", "automatic", 0, 1, 0},
            {"descriptions", "character_creation_items", "manual", "automatic", 0, 1, 0},
            {"descriptions", "alignment_and_temperament", "manual", "automatic", 0, 1, 0},
            {"descriptions", "map_surroundings", "manual", "automatic", 0, 1, 0},
            {"descriptions", "museum_pictures", "manual", "automatic", 0, 1, 0},
            {"verbosity", "buttons_interrupt_speech", "off", "on", 0, 1, 0},
            {"verbosity", "button_help", "off", "on", 0, 1, 1},
            {"verbosity", "health_report", "brief", "verbose", 0, 1, 1},
            {"verbosity", "quick_time_handicap", nullptr, nullptr, 0, kQuickTimeMost, kQuickTimeDefault, "quick_time_buffer"},
            {"verbosity", "unit_speech_delay", nullptr, nullptr, 0, kSpeechDelayMost, 0},
            {"sound_effects", "ui_sounds", "off", "on", 0, 1, 1},
            {"sound_effects", "ambience", nullptr, nullptr, 0, kVolumeMost, kVolumeDefault},
            {"sound_effects", "my_side", "player_1", "player_2", 0, 1, 0},
            {"sound_effects", "my_action_cues", nullptr, nullptr, 0, kVolumeMost, 0, "player_1_action_cues", "player_1_attack_vector"},
            {"sound_effects", "opponent_action_cues", nullptr, nullptr, 0, kVolumeMost, kVolumeDefault, "player_2_action_cues", "player_2_attack_vector"},
            {"sound_effects", "action_cue_timing", "startup", "active", 0, 1, 0, "attack_vector_timing"},
            {"sound_effects", "my_posture_cues", nullptr, nullptr, 0, kVolumeMost, 0, "my_stance_cues", "player_1_stance_cues"},
            {"sound_effects", "opponent_posture_cues", nullptr, nullptr, 0, kVolumeMost, kVolumeDefault, "opponent_stance_cues", "player_2_stance_cues"},
            {"sound_effects", "my_health_monitor", nullptr, nullptr, 0, kVolumeMost, kVolumeDefault, "player_1_health_monitor"},
            {"sound_effects", "opponent_health_monitor", nullptr, nullptr, 0, kVolumeMost, kVolumeDefault, "player_2_health_monitor"},
            {"sound_effects", "player_pings", nullptr, nullptr, 0, kVolumeMost, kVolumeDefault},
            {"sound_effects", "ring_edge_cues", nullptr, nullptr, 0, kVolumeMost, kVolumeDefault},
            {"sound_effects", "wall_cues", nullptr, nullptr, 0, kVolumeMost, kVolumeDefault},
            {"sound_effects", "edge_tracking", "me", "opponent", 0, 1, 0, nullptr, nullptr, "player_1", "player_2"},
            {"sound_effects", "grab_indicator", nullptr, nullptr, 0, kVolumeMost, kVolumeDefault},
            {"sound_effects", "grab_view", "me", "opponent", 0, 1, 0, nullptr, nullptr, "player", "opponent"},
            {"sound_effects", "bomb_cues", nullptr, nullptr, 0, kVolumeMost, kVolumeDefault},
            {"sound_effects", "contact_alert", nullptr, nullptr, 0, kVolumeMost, kVolumeDefault},
            {"advanced", "automatically_update_game_engine", "off", "on", 0, 1, 1},
            {"advanced", "automatically_update_access", "off", "on", 0, 1, 1},
            {"advanced", "region_warning", "off", "on", 0, 1, 1, nullptr, nullptr, "false", "true"},
        };

        std::wstring g_path;
        int g_value[Options] = {};

        std::string tidy(const std::string &text) // trimmed, lower case
        {
            const size_t a = text.find_first_not_of(" \t\r"), b = text.find_last_not_of(" \t\r");
            std::string out = a == std::string::npos ? std::string() : text.substr(a, b - a + 1);
            for (char &c : out)
                c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            return out;
        }

        // The value as the file has it.
        std::string written(int option)
        {
            const Entry &e = kEntries[option];
            if (e.on == nullptr)
                return std::to_string(g_value[option]);
            return g_value[option] != 0 ? e.on : e.off;
        }

        // A number the file holds, within the range, brought down to a step: false when it isn't one.
        bool number(const std::string &text, const Entry &e, int &out)
        {
            if (text.empty() || text.size() > 5 || text.find_first_not_of("0123456789") != std::string::npos)
                return false;
            const int n = std::stoi(text);
            if (n < e.low || n > e.high)
                return false;
            out = n - n % step(static_cast<Option>(&e - kEntries));
            return true;
        }

        void save()
        {
            if (g_path.empty())
                return;
            std::ostringstream out;
            out << "# Soulcalibur III Access: what its settings menu saves. A missing or unknown value is the default.\n";
            const char *section = "";
            for (int i = 0; i < Options; ++i)
            {
                const Entry &e = kEntries[i];
                if (std::string(section) != e.section)
                    out << "\n[" << (section = e.section) << "]\n";
                out << e.name << " = " << written(i) << "\n";
            }
            const std::string text = out.str();
            // Written beside it first: a save cut short leaves the old file whole.
            const std::wstring part = g_path + L".new";
            bool ok = false;
            if (FILE *f = _wfopen(part.c_str(), L"wb"))
            {
                ok = std::fwrite(text.data(), 1, text.size(), f) == text.size();
                ok = std::fclose(f) == 0 && ok;
            }
            if (!ok || !MoveFileExW(part.c_str(), g_path.c_str(), MOVEFILE_REPLACE_EXISTING))
                log::line("settings: not saved (error %lu)", GetLastError());
        }
    }

    void load(const std::string &folder)
    {
        g_path = wide(folder + "settings.ini");
        for (int i = 0; i < Options; ++i)
            g_value[i] = kEntries[i].normal;
        FILE *f = _wfopen(g_path.c_str(), L"rb");
        if (f == nullptr)
        {
            log::line("settings: no settings.ini, the defaults");
            return;
        }
        std::string text;
        char part[4096];
        for (size_t n; text.size() < 65536 && (n = std::fread(part, 1, sizeof part, f)) > 0;)
            text.append(part, n);
        std::fclose(f);
        if (text.compare(0, 3, "\xEF\xBB\xBF") == 0) // Notepad's mark
            text.erase(0, 3);
        std::istringstream lines(text);
        std::string line, section;
        bool named[Options] = {}; // read under its name of now: its old name counts no more
        bool scrub = false;       // something in it is no setting of ours, or has no value that can be
        while (std::getline(lines, line))
        {
            line = tidy(line.substr(0, line.find('#')));
            if (line.empty())
                continue;
            if (line[0] == '[')
            {
                section = line.substr(1, line.find(']') - 1);
                if (std::none_of(std::begin(kEntries), std::end(kEntries), [&](const Entry &e) { return section == e.section; }))
                {
                    log::line("settings: no such section: %s", section.c_str());
                    scrub = true;
                }
                continue;
            }
            const size_t equal = line.find('=');
            if (equal == std::string::npos)
            {
                log::line("settings: not understood: %s", line.c_str());
                scrub = true;
                continue;
            }
            const std::string option = tidy(line.substr(0, equal)), value = tidy(line.substr(equal + 1));
            bool known = false;
            for (int i = 0; i < Options && !known; ++i)
            {
                const Entry &e = kEntries[i];
                const bool old = (e.was != nullptr && option == e.was) || (e.before != nullptr && option == e.before);
                if (section != e.section || (option != e.name && !old))
                    continue;
                scrub = scrub || old;
                if (old && named[i])
                    known = true;
                else if (isVolume(static_cast<Option>(i)) && (value == "on" || value == "off")) // Ambience until 0.9.8
                    g_value[i] = value == "on" ? e.normal : 0, known = scrub = true;
                else if (e.on == nullptr)
                    known = number(value, e, g_value[i]);
                else if ((known = value == e.on || value == e.off))
                    g_value[i] = value == e.on ? 1 : 0;
                else if (e.onWas != nullptr && (value == e.onWas || value == e.offWas))
                    g_value[i] = value == e.onWas ? 1 : 0, known = scrub = true;
                named[i] = named[i] || (known && !old);
            }
            // (An old file's [access_keys] lands here: the keys can no longer be chosen.)
            if (!known)
            {
                log::line("settings: not understood: %s = %s", option.c_str(), value.c_str());
                scrub = true;
            }
        }
        if (scrub) // (the user, 2026-12-20: what isn't a setting any more doesn't stay in the file)
        {
            log::line("settings: the file is written anew, without what isn't a setting");
            save();
        }
        std::string now;
        for (int i = 0; i < Options; ++i)
            now += std::string(i == 0 ? "" : ", ") + kEntries[i].name + " " + written(i);
        log::line("settings: %s", now.c_str());
    }

    int value(Option option)
    {
        if (option < 0 || option >= Options)
            return 0;
        return g_value[option];
    }

    bool on(Option option) { return value(option) != 0; }

    bool isVolume(Option option) { return isNumber(option) && kEntries[option].high == kVolumeMost; }
    int step(Option option) { return option == UnitSpeechDelay ? kSpeechDelayStep : 1; }
    bool isNumber(Option option) { return option >= 0 && option < Options && kEntries[option].on == nullptr; }

    void set(Option option, int value)
    {
        if (option < 0 || option >= Options)
            return;
        const Entry &e = kEntries[option];
        value = std::clamp(value, e.low, e.high);
        g_value[option] = value - value % step(option);
        log::line("settings: %s = %s", e.name, written(option).c_str());
        save();
    }
}
