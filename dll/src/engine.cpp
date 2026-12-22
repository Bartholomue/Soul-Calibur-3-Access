#include "engine.h"
#include "bindings.h"

#include "host.h"

#include <cstring>
#include <regex>

namespace sc3a::engine
{
    namespace
    {
        bool starts(const std::string &text, const char *with) { return text.rfind(with, 0) == 0; }

        // A line the engine shows over the game. Without its file names and folders, which are long and have the player's name.
        std::string notice(const std::string &text)
        {
            if (starts(text, "Paused"))
                return "Paused. Pause resumes, F10 is the next frame.";
            if (starts(text, "Resumed"))
                return "Resumed";
            if (starts(text, "Screenshot"))
                return "Screenshot saved";
            if (starts(text, "Capture burst on"))
                return "Taking ten pictures a second, until F9";
            if (starts(text, "Capture burst off"))
                return "No longer taking pictures";
            if (starts(text, "Loading"))
                return "Loading";
            // A save state, named by its file: "saved C:\\Users\\...\\states\\slot3.state (frame 5120, 34 MB)".
            static const std::regex file(R"re([A-Za-z]:[^:*?"<>|]*slot(\d+)\.state)re");
            std::smatch m;
            if (!std::regex_search(text, m, file))
            {
                // "Slot 3: empty", or with another file: "Video settings saved to C:\\Users\\...\\video.ini".
                static const std::regex folders(R"re([A-Za-z]:[\\/](?:[^\\/:*?"<>|]+[\\/])*)re");
                return std::regex_replace(text, folders, "");
            }
            const std::string slot = "slot " + m[1].str();
            if (starts(text, "saved "))
                return "Saved in " + slot;
            if (starts(text, "loaded "))
                return "Loaded " + slot;
            if (starts(text, "save to "))
                return "Saving in " + slot + " as soon as the game allows it";
            if (starts(text, "save state: cannot open ")) // F7: the game goes on
                return "Nothing is saved in " + slot;
            return m.prefix().str() + slot + m.suffix().str();
        }

        // The settings window: what was last said of it (focus()), forgotten as it opens or closes. Only the window's thread
        // comes here.
        struct Said
        {
            Focus at;
            bool fresh = true; // nothing said since it opened: the first control follows the words that it opened
        } g_said;

        void add(std::string &to, const std::string &words)
        {
            if (words.empty())
                return;
            if (!to.empty())
                to += std::string(std::strchr(".?!:", to.back()) != nullptr ? " " : ". ");
            to += words;
        }

        // The Frame rate's "Game's (108)" counts by itself: the same words with other digits are no news.
        bool counts(const std::string &a, const std::string &b)
        {
            return starts(a, "Game's (") && starts(b, "Game's (");
        }

        // The Cheats' rows of check boxes are all "1P" and "2P", and the recomp doesn't tell the row's own name: known by its explanation
        // (sc3_cheats_tab.cpp). "" for any other.
        std::string row(const Focus &f)
        {
            constexpr struct { const char *explained, *name; } kRows[] = {
                {"The bar filled again after each hit", "Infinite health"},
                {"The bar held at 1 of 240", "One-hit KO"},
                {"That side cannot lose a round", "Send back"},
            };
            if (f.section == "Cheats" && (f.label == "1P" || f.label == "2P"))
                for (const auto &r : kRows)
                    if (starts(f.description, r.explained))
                        return r.name;
            return {};
        }

        // The control's value with the part of it that has the focus: "60", "30, not selected", "1920 x 1080, next".
        std::string state(const Focus &f)
        {
            if (f.part == "choice")
                return f.value.empty() ? "not selected" : f.value + ", not selected";
            if (f.part == "radio")
                return "not selected";
            if (f.part == "selected")
                return f.value.empty() ? "selected" : f.value;
            if (f.part == "previous" || f.part == "next")
                return f.value.empty() ? f.part : f.value + ", " + f.part;
            if (f.part == "key" && f.value == "+") // Controls: as its tooltip has it
                return "Add a binding";
            return f.value;
        }
    }

    std::string focus(const Focus &f, bool &interrupt)
    {
        const Focus was = g_said.at;
        interrupt = !g_said.fresh;
        if (f.label.empty() && f.value.empty())
            return {};
        std::string out;
        // (The Cheats' rows of check boxes have the same labels: only the description differs.)
        const bool same = f.label == was.label && f.section == was.section && f.heading == was.heading &&
                          f.description == was.description && !g_said.fresh;
        if (same)
        {
            const bool arrow = f.part == "previous" || f.part == "next";
            if (counts(f.value, was.value) && (f.part == was.part || f.part == "selected"))
                out = {};
            else if (arrow && f.value == was.value)
                out = f.part;
            else if (arrow && f.part == was.part) // stepped
                out = f.value;
            else
                out = state(f);
        }
        else
        {
            // (The quit question's buttons have no section, as the list of sections: told apart by their names.)
            if (f.label == "Keep playing" && was.label != "Quit")
                out = "Quit the game? Progress since the last save is lost.";
            if (f.section != was.section && !(was.part == "section" && was.label == f.section)) // (the list has just said it)
                add(out, f.section);
            if (f.heading != was.heading || f.section != was.section)
                add(out, f.heading);
            const std::string now = state(f), named = row(f), label = named.empty() ? f.label : named + ", " + f.label;
            add(out, now.empty() ? label : label.empty() ? now : label + (label.find(':') == std::string::npos ? ": " : ", ") + now);
            if (f.description != was.description || f.label != was.label)
                add(out, f.description);
        }
        g_said = {f, false};
        return out;
    }

    uint32_t event(const char *kind, const char *text, uint32_t &value)
    {
        const std::string k = kind == nullptr ? "" : kind, t = text == nullptr ? "" : text;
        value = 0;
        if (k == "notice")
            return SC3A_WIN_NOTICE;
        if (k == "settings")
            return value = t == "open" ? 1u : 0u, SC3A_WIN_SETTINGS;
        if (k == "overlay")
            return value = t == "on" ? 1u : 0u, SC3A_WIN_FRAME_RATE;
        if (k == "window")
            return value = t == "borderless" ? 2u : t == "fullscreen" ? 1u : 0u, SC3A_WIN_MODE;
        if (k == "speed") // "normal", "300%", "unlimited"
            return value = t == "normal" ? 100u : 0u, SC3A_WIN_SPEED;
        if (k == "capture" && t == "started")
            return SC3A_WIN_CAPTURE;
        if (k == "frame-advance")
            return SC3A_WIN_NEXT_FRAME;
        return 0; // "pause", "burst" and "screenshot" are said by their notices
    }

    std::string words(uint32_t what, uint32_t value, const std::string &text)
    {
        switch (what)
        {
        case SC3A_WIN_NOTICE: return notice(text);
        case SC3A_WIN_SETTINGS:
        {
            g_said = Said{};
            if (value == 0)
                return "Engine settings closed";
            const std::string also = bindings::words(bindings::kSettingsWindow);
            return "Engine settings. L1, R1: section. Right: enter. Left: back. F2" + (also.empty() ? std::string() : " or " + also) + ": close.";
        }
        case SC3A_WIN_FRAME_RATE: return value == 0 ? "Frame rate display off" : "Frame rate display on";
        case SC3A_WIN_MODE: return value == 0 ? "Window" : value == 1 ? "Full screen" : "Full screen, borderless";
        case SC3A_WIN_SPEED: return value == 100 ? "" : "Fast forward"; // (held: letting go needs no words)
        case SC3A_WIN_CAPTURE: return "Picture captured";
        case SC3A_WIN_NEXT_FRAME: return "Next frame";
        default: return {};
        }
    }
}
