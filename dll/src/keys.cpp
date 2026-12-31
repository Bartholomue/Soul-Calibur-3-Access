#include "keys.h"

#include <cstdlib>
#include <cstring>
#include <mutex>

namespace sc3a::keys
{
    namespace
    {
        struct Player
        {
            uint32_t raw = 0;     // what is pressed on the PC
            uint32_t trapped = 0; // kept from the game until released
            bool sticks[2] = {false, false}; // the same of the right and left stick
            // The context key, and L3 on Chronicles' map, while they are down.
            struct Down
            {
                bool on = false, inMenu = false; // pressed with the menu open: a press belongs to the side of the menu it began on
                uint32_t since = 0;
            } context, position;
            // SELECT held alone, outside the menu: the settings menu at kOpenHold, wherever the player is, a fight too.
            bool select = false;
            uint32_t selectSince = 0;
            uint32_t sent = 0, sentUntil = 0; // our own short press
            uint32_t late = 0, owed = 0; // pressed while the map is held, for the game to get after it: still down, and let go of already
        };

        std::mutex g_mutex; // pad() is called on the window's thread, the others on the game's
        Player g_players[kPlayers];
        uint32_t g_tick = 0;
        bool g_open = false, g_fighting = false, g_prompt = false;
        int g_owner = 0; // who opened the menu: only their buttons work it
        bool g_context = false; // the context key is ours though g_fighting
        bool g_match = false;
        bool g_map = false; // L3 is ours: Chronicles' map
        bool g_hold = false, g_letGo = false; // hold(), letGo()
        std::vector<Event> g_events;

        // The order of Sc3aPad::pressure.
        constexpr uint32_t kPressure[12] = {SC3A_PAD_RIGHT, SC3A_PAD_LEFT,   SC3A_PAD_UP,    SC3A_PAD_DOWN,
                                            SC3A_PAD_TRIANGLE, SC3A_PAD_CIRCLE, SC3A_PAD_CROSS, SC3A_PAD_SQUARE,
                                            SC3A_PAD_L1,    SC3A_PAD_L2,     SC3A_PAD_R1,    SC3A_PAD_R2};
        constexpr uint8_t kRest = 0x80;

        void tell(What what, int player, int side = 0) { g_events.push_back({what, player, side}); }

        // What is held as the menu closes, or the stick pushed, is not the game's until it has been let go.
        void close(What why, int player)
        {
            g_open = false;
            for (Player &p : g_players)
                p.trapped |= p.raw, p.sticks[0] = p.sticks[1] = true, p.select = false;
            tell(why, player);
        }

        // Whether the context key is ours now, with the menu closed.
        bool contextOurs() { return !g_fighting || g_context; }

        void press(int player, uint32_t button)
        {
            Player &p = g_players[player];
            tell(What::Press, player);
            const bool owner = player == g_owner;
            // SELECT stays the game's: held alone it opens our menu later (frame()). START+SELECT, or any button with it, is the game's.
            // One player at a time: pressed while the other's is down, it is the game's alone, however long it is held (the user, 2026-12-22).
            p.select = button == kSettingsButton && !g_open && p.raw == button && (g_players[1 - player].raw & kSettingsButton) == 0;
            p.selectSince = g_tick;
            // SELECT and R3 together open or close the recomp's settings window (0.9.0): R3 is then neither our key nor the game's.
            if (!g_open && (button == kSettingsButton || button == kContextButton) && (p.raw & kSettingsButton) && (p.raw & kContextButton))
            {
                p.context.on = false;
                if (button == kContextButton)
                {
                    p.trapped |= button;
                    return;
                }
            }
            if (!g_open && g_match)
                for (int side = 0; side < 2; ++side)
                    if (button == kHealthButtons[side])
                    {
                        p.trapped |= button;
                        tell(What::Health, player, side);
                        return;
                    }
            if (button == kContextButton && (g_open ? owner : contextOurs()))
            {
                p.context = {true, g_open, g_tick};
                p.trapped |= button;
                return;
            }
            if (button == kPositionButton && !g_open && g_map)
            {
                p.position = {true, false, g_tick};
                p.trapped |= button;
                return;
            }
            if (!g_open && g_hold && (button & (SC3A_PAD_L1 | SC3A_PAD_R1)) == 0)
                p.trapped |= button, p.late |= button, g_letGo = true;
            if (!g_open)
                return;
            p.trapped |= button;
            if (!owner)
                return;
            switch (button)
            {
            case SC3A_PAD_UP: tell(What::Up, player); break;
            case SC3A_PAD_DOWN: tell(What::Down, player); break;
            case SC3A_PAD_LEFT: tell(What::Left, player); break;
            case SC3A_PAD_RIGHT: tell(What::Right, player); break;
            case SC3A_PAD_CROSS:
            case SC3A_PAD_SQUARE: tell(What::Lower, player); break;
            case SC3A_PAD_CIRCLE:
            case SC3A_PAD_TRIANGLE: tell(What::Raise, player); break;
            case SC3A_PAD_L1: tell(What::PageLeft, player); break;
            case SC3A_PAD_R1: tell(What::PageRight, player); break;
            default: close(What::Close, player); break; // SELECT too
            }
        }

        void release(int player, uint32_t button)
        {
            Player &p = g_players[player];
            p.trapped &= ~button;
            p.owed |= p.late & button;
            p.late &= ~button;
            if (button == kSettingsButton)
                p.select = false;
            if (button != kContextButton && button != kPositionButton)
                return;
            const bool context = button == kContextButton;
            Player::Down &key = context ? p.context : p.position;
            const Player::Down was = key;
            key.on = false;
            if (!was.on || was.inMenu != g_open)
                return;
            if (g_open)
                tell(What::Describe, player);
            else if (context ? !contextOurs() : !g_map)
                return; // pressed before the fight began, or before something opened over the map: neither ours any more nor the game's
            else if (g_tick - was.since >= kHold)
                p.sent = button, p.sentUntil = g_tick + kPassthrough + 1; // (+1: this frame's read may be over)
            else
                tell(context ? What::Context : What::Position, player);
        }

        bool centred(uint8_t v) { return std::abs(static_cast<int>(v) - kRest) < 0x30; }
    }

    void pad(Sc3aPad &pad)
    {
        if (pad.player >= kPlayers)
            return;
        std::lock_guard<std::mutex> lock(g_mutex);
        Player &p = g_players[pad.player];
        const int player = static_cast<int>(pad.player);
        const uint32_t pressed = pad.buttons & ~p.raw, released = p.raw & ~pad.buttons;
        p.raw = pad.buttons;
        for (uint32_t bit = 1; bit < 0x10000u; bit <<= 1)
            if (released & bit)
                release(player, bit);
        for (uint32_t bit = 1; bit < 0x10000u; bit <<= 1)
            if (pressed & bit)
                press(player, bit);

        uint8_t *const sticks[2][2] = {{&pad.rx, &pad.ry}, {&pad.lx, &pad.ly}};
        for (int s = 0; s < 2; ++s)
        {
            if (!g_open && centred(*sticks[s][0]) && centred(*sticks[s][1]))
                p.sticks[s] = false;
            else if (!g_open && g_hold)
                g_letGo = true;
            if (g_open || p.sticks[s])
                *sticks[s][0] = *sticks[s][1] = kRest;
        }
        const uint32_t sent = p.sent != 0 && static_cast<int32_t>(p.sentUntil - g_tick) > 0 ? p.sent : 0;
        pad.buttons = g_open ? 0 : (pad.buttons & ~p.trapped) | sent;
        for (int i = 0; i < 12; ++i)
            if ((pad.buttons & kPressure[i]) == 0)
                pad.pressure[i] = 0;
            else if (sent & kPressure[i])
                pad.pressure[i] = 0xFF;
    }

    void frame(bool fighting, bool context, bool match, bool prompt, bool map)
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        ++g_tick;
        g_fighting = fighting;
        g_context = context;
        g_match = match;
        g_map = map;
        if (g_open && prompt && !g_prompt)
            close(What::Cut, g_owner); // the prompt wants its buttons now, and the player didn't choose it
        g_prompt = prompt;
        for (int player = 0; player < kPlayers; ++player)
        {
            Player &p = g_players[player];
            if (!p.select || g_open || g_tick - p.selectSince < kOpenHold)
                continue;
            p.select = false;
            g_open = true; // in a fight too: the game goes on, and the player chose it (the user, 2026-12-18)
            g_owner = player;
            tell(What::Open, player);
        }
    }

    void hold(bool on)
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        if (g_hold && !on)
            for (Player &p : g_players)
            {
                p.trapped &= ~p.late;
                if (p.owed != 0)
                    p.sent = p.owed, p.sentUntil = g_tick + kPassthrough + 1;
                p.late = p.owed = 0;
            }
        if (on != g_hold)
            g_letGo = false;
        g_hold = on;
    }

    bool letGo()
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        return g_letGo;
    }

    bool menuOpen()
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        return g_open;
    }

    std::vector<Event> events()
    {
        std::vector<Event> out;
        std::lock_guard<std::mutex> lock(g_mutex);
        out.swap(g_events);
        return out;
    }

    void reset()
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        for (Player &p : g_players)
            p = {};
        g_open = g_fighting = g_prompt = g_context = g_match = g_map = g_hold = g_letGo = false;
        g_owner = 0;
        g_events.clear();
    }
}
