#include "bindings.h"
#include "log.h"

#include "host.h"

#include <array>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <mutex>
#include <sstream>
#include <vector>

namespace sc3a::bindings
{
    namespace
    {
        struct Action
        {
            uint32_t button;
            const char *name;     // in input.ini
            const char *defaults; // player 1's, as the engine has them without the file
        };
        constexpr Action kActions[] = {
            {SC3A_PAD_CROSS, "cross", "key:X, key:SPACE, pad:RIGHT_FACE_DOWN"},
            {SC3A_PAD_CIRCLE, "circle", "key:C, key:ESCAPE, pad:RIGHT_FACE_RIGHT"},
            {SC3A_PAD_SQUARE, "square", "key:Z, key:KP_0, pad:RIGHT_FACE_LEFT"},
            {SC3A_PAD_TRIANGLE, "triangle", "key:V, key:KP_1, pad:RIGHT_FACE_UP"},
            {SC3A_PAD_L2, "l2", "key:LEFT_SHIFT, pad:LEFT_TRIGGER_2"},
            {SC3A_PAD_R2, "r2", "key:RIGHT_SHIFT, pad:RIGHT_TRIGGER_2"},
            {SC3A_PAD_L3, "l3", "key:F, pad:LEFT_THUMB"},
            {SC3A_PAD_R3, "r3", "key:G, pad:RIGHT_THUMB"},
            {SC3A_PAD_SELECT, "select", "key:TAB, pad:MIDDLE_LEFT"},
            {kSettingsWindow, "settings_window", "pad:MIDDLE"},
        };
        std::recursive_mutex g_mutex; // (words() calls refresh(), which calls words())
        std::string g_bound[std::size(kActions)];
        bool g_read = false, g_there = false, g_hold = true;
        std::filesystem::file_time_type g_time;

        struct Name
        {
            const char *written; // in input.ini: a name, or raylib's number where the engine has none
            const char *said;
        };
        constexpr Name kKeys[] = {
            {"SPACE", "Space"}, {"ESCAPE", "Escape"}, {"ENTER", "Enter"}, {"TAB", "Tab"}, {"BACKSPACE", "Backspace"},
            {"INSERT", "Insert"}, {"DELETE", "Delete"}, {"RIGHT", "Right Arrow"}, {"LEFT", "Left Arrow"},
            {"DOWN", "Down Arrow"}, {"UP", "Up Arrow"}, {"PAGE_UP", "Page Up"}, {"PAGE_DOWN", "Page Down"},
            {"HOME", "Home"}, {"END", "End"}, {"CAPS_LOCK", "Caps Lock"}, {"LEFT_SHIFT", "Left Shift"},
            {"LEFT_CONTROL", "Left Control"}, {"LEFT_ALT", "Left Alt"}, {"RIGHT_SHIFT", "Right Shift"},
            {"RIGHT_CONTROL", "Right Control"}, {"RIGHT_ALT", "Right Alt"}, {"KP_DECIMAL", "Numpad Period"},
            {"KP_DIVIDE", "Numpad Slash"}, {"KP_MULTIPLY", "Numpad Star"}, {"KP_SUBTRACT", "Numpad Minus"},
            {"KP_ADD", "Numpad Plus"}, {"KP_ENTER", "Numpad Enter"}, {"APOSTROPHE", "Apostrophe"}, {"COMMA", "Comma"},
            {"MINUS", "Minus"}, {"PERIOD", "Period"}, {"SLASH", "Slash"}, {"SEMICOLON", "Semicolon"}, {"EQUAL", "Equals"},
            {"LEFT_BRACKET", "Left Bracket"}, {"BACKSLASH", "Backslash"}, {"RIGHT_BRACKET", "Right Bracket"},
            {"GRAVE", "Grave"}, {"281", "Scroll Lock"}, {"282", "Num Lock"}, {"283", "Print Screen"}, {"284", "Pause"},
            {"336", "Numpad Equals"}, {"343", "Left Windows"}, {"347", "Right Windows"}, {"348", "Menu"}};
        constexpr Name kPad[] = {
            {"LEFT_FACE_UP", "D-pad Up"}, {"LEFT_FACE_RIGHT", "D-pad Right"}, {"LEFT_FACE_DOWN", "D-pad Down"},
            {"LEFT_FACE_LEFT", "D-pad Left"}, {"RIGHT_FACE_UP", "Triangle"}, {"RIGHT_FACE_RIGHT", "Circle"},
            {"RIGHT_FACE_DOWN", "Cross"}, {"RIGHT_FACE_LEFT", "Square"}, {"LEFT_TRIGGER_1", "L1"}, {"LEFT_TRIGGER_2", "L2"},
            {"RIGHT_TRIGGER_1", "R1"}, {"RIGHT_TRIGGER_2", "R2"}, {"MIDDLE_LEFT", "SELECT"}, {"MIDDLE", "PS"},
            {"MIDDLE_RIGHT", "START"}, {"LEFT_THUMB", "L3"}, {"RIGHT_THUMB", "R3"}, {"MISC1", "Extra Button"},
            {"TOUCHPAD", "Touchpad"}, {"RIGHT_PADDLE1", "Right Paddle 1"}, {"LEFT_PADDLE1", "Left Paddle 1"},
            {"RIGHT_PADDLE2", "Right Paddle 2"}, {"LEFT_PADDLE2", "Left Paddle 2"}};
        constexpr Name kAxes[] = {
            {"LEFT_X+", "Left Stick Right"}, {"LEFT_X-", "Left Stick Left"}, {"LEFT_Y+", "Left Stick Down"},
            {"LEFT_Y-", "Left Stick Up"}, {"RIGHT_X+", "Right Stick Right"}, {"RIGHT_X-", "Right Stick Left"},
            {"RIGHT_Y+", "Right Stick Down"}, {"RIGHT_Y-", "Right Stick Up"}, {"LEFT_TRIGGER+", "L2"},
            {"RIGHT_TRIGGER+", "R2"}};
        constexpr Name kMouse[] = {
            {"mouse:LEFT", "Left Mouse Button"}, {"mouse:RIGHT", "Right Mouse Button"}, {"mouse:MIDDLE", "Middle Mouse Button"},
            {"mouse:SIDE", "Side Mouse Button"}, {"mouse:EXTRA", "Extra Mouse Button"}, {"wheel:UP", "Mouse Wheel Up"},
            {"mouse:FORWARD", "Extra Mouse Button"}, {"mouse:BACK", "Side Mouse Button"},
            {"wheel:DOWN", "Mouse Wheel Down"}, {"mousemove:X+", "Mouse Right"}, {"mousemove:X-", "Mouse Left"},
            {"mousemove:Y+", "Mouse Down"}, {"mousemove:Y-", "Mouse Up"}};

        template <size_t N>
        std::string lookup(const Name (&table)[N], const std::string &written)
        {
            for (const Name &n : table)
                if (written == n.written)
                    return n.said;
            return {};
        }

        std::string trim(const std::string &s)
        {
            const size_t a = s.find_first_not_of(" \t\r"), b = s.find_last_not_of(" \t\r");
            return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
        }

        // Where the engine keeps it. The wide environment: a folder may have any letters.
        std::filesystem::path file()
        {
            if (const wchar_t *p = _wgetenv(L"PS2X_INPUT_CONFIG"); p != nullptr && *p != 0)
                return p;
            if (const wchar_t *p = _wgetenv(L"PS2X_USER_DIR"); p != nullptr && *p != 0)
                return std::filesystem::path(p) / L"input.ini";
            if (const wchar_t *p = _wgetenv(L"APPDATA"); p != nullptr && *p != 0)
                return std::filesystem::path(p) / L"SoulCaliburIII_Recomp" / L"input.ini";
            return L"input.ini";
        }

        bool keyboard(const std::string &binding) { return binding.compare(0, 4, "pad:") != 0 && binding.compare(0, 5, "axis:") != 0; }
    }

    std::string spoken(const std::string &binding)
    {
        const size_t colon = binding.find(':');
        if (colon == std::string::npos)
            return {};
        const std::string kind = binding.substr(0, colon), name = binding.substr(colon + 1);
        if (kind == "pad")
            return lookup(kPad, name);
        if (kind == "axis")
            return lookup(kAxes, name);
        if (kind != "key")
            return lookup(kMouse, binding);
        const bool digits = !name.empty() && name.find_first_not_of("0123456789") == std::string::npos;
        if (name.size() == 1 || (name[0] == 'F' && name.size() <= 3 && std::isdigit(static_cast<unsigned char>(name[1]))))
            return name; // a letter, a digit, F1 to F12
        if (name.compare(0, 3, "KP_") == 0 && name.size() == 4)
            return "Numpad " + name.substr(3);
        if (const std::string said = lookup(kKeys, name); !said.empty())
            return said;
        // A key without a name, which the engine wrote as a number: it works, so it has to be called something.
        return digits || name.compare(0, 2, "SC") == 0 ? "Key " + name : std::string();
    }

    void refresh()
    {
        std::lock_guard<std::recursive_mutex> lock(g_mutex);
        std::error_code ec;
        const std::filesystem::path path = file();
        const auto time = std::filesystem::last_write_time(path, ec);
        const bool there = !ec;
        if (g_read && there == g_there && (!there || time == g_time))
            return;
        g_read = true, g_there = there, g_time = time;
        for (size_t i = 0; i < std::size(kActions); ++i)
            g_bound[i] = kActions[i].defaults;
        g_hold = true;
        std::ifstream in(path);
        std::string line;
        bool mine = false, window = false; // in [player1], in [window]
        bool replaced[std::size(kActions)] = {};
        while (there && std::getline(in, line))
        {
            line = trim(line.substr(0, line.find('#')));
            if (line.empty())
                continue;
            if (line[0] == '[')
            {
                mine = line.compare(0, 9, "[player1]") == 0;
                window = line.compare(0, 8, "[window]") == 0;
                continue;
            }
            const size_t equal = line.find('=');
            if ((!mine && !window) || equal == std::string::npos)
                continue;
            const std::string name = trim(line.substr(0, equal)), value = trim(line.substr(equal + 1));
            if (window && name == "hold_settings")
                g_hold = value == "true" || value == "1";
            if (!mine)
                continue;
            for (size_t i = 0; i < std::size(kActions); ++i)
                if (name == kActions[i].name)
                {
                    g_bound[i] = replaced[i] ? g_bound[i] + ", " + value : value; // a line replaces the defaults
                    replaced[i] = true;
                }
        }
        std::string all;
        for (const Action &a : kActions)
            all += std::string(all.empty() ? "" : "; ") + a.name + " = " + words(a.button);
        log::line("bindings (%s): %s", there ? "input.ini" : "the engine's defaults", all.c_str());
    }

    // What is assigned to a button: the keyboard's and mouse's, the controller's.
    static std::array<std::string, 2> bothSides(uint32_t button)
    {
        std::lock_guard<std::recursive_mutex> lock(g_mutex);
        if (!g_read)
            refresh();
        std::array<std::string, 2> sides;
        for (size_t i = 0; i < std::size(kActions); ++i)
        {
            if (kActions[i].button != button)
                continue;
            std::istringstream list(g_bound[i]);
            std::string one;
            while (std::getline(list, one, ','))
            {
                one = trim(one);
                const std::string said = spoken(one);
                std::string &side = sides[keyboard(one) ? 0 : 1];
                if (!said.empty())
                    side += (side.empty() ? "" : " or ") + said;
            }
        }
        return sides;
    }

    std::string words(uint32_t button)
    {
        const std::array<std::string, 2> sides = bothSides(button);
        return sides[0] + (sides[0].empty() || sides[1].empty() ? "" : ", ") + sides[1];
    }

    std::string control(uint32_t button)
    {
        const std::array<std::string, 2> sides = bothSides(button);
        return sides[1].empty() ? sides[0] : sides[1];
    }

    bool holdOpensSettings()
    {
        std::lock_guard<std::recursive_mutex> lock(g_mutex);
        if (!g_read)
            refresh();
        return g_hold;
    }
}
