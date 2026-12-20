#include "select.h"
#include "effects.h"
#include "guest.h"

namespace sc3a::select
{
    using guest::u32;
    using guest::u8;

    namespace
    {
        constexpr uint32_t kScene = 11;
        // What a task is, by the word at +0x4C (the table of its functions).
        constexpr uint32_t kSelectTask = 0x57E9B8, kWeaponTask = 0x57EC28, kPanelTask = 0x57EB68;

        // The panels' pictures (+0x68): 1 none (an empty panel), and in Battle Theater, where the empty ones are choices,
        // 0 RANDOM and 0xB RANDOM CREATION. The others are characters, the memory cards and the bonus characters.
        constexpr uint32_t kNoPicture = 1, kRandom = 0, kRandomCreation = 0xB;

        // A panel of the grid, 58 x 46 pixels, the first at 59, 303: its slot, or -1.
        int panelSlot(uint32_t task)
        {
            const float column = (guest::f32(task + 0x70) - 59.0f) / 58.0f, row = (guest::f32(task + 0x74) - 303.0f) / 46.0f;
            if (!(column > -0.5f && column < 9.5f && row > -0.5f && row < 2.5f))
                return -1;
            return static_cast<int>(row + 0.5f) * 10 + static_cast<int>(column + 0.5f);
        }

        // The regular characters' own weapons: the first two have the same name, player 1's and player 2's. Not so for
        // one character ("The Silent", "The Mute"), nor for custom characters (their first two may be "Kunai" twice,
        // the discipline's and a weapon's).
        constexpr const char *kOwnWeapons[] = {
            "Shishi-Oh", "Scarlet Thunder", "Rekki-Maru & Mekki-Maru", "Soryuju", "Manas & Ayus",
            "Sword & Elk Shield", "Requiem", "Onslaught", "Valentine", "Kali-Yuga", "No Name",
            "Grudge Ax & Aya Shield", "Yoshimitsu", "Soul Edge (Phantom)", "Kulutues", "Soul Edge & Nirvana",
            "Flambert", "Syi Salika & Loka Luha", "Digamma Sword & Nemea Shield", "White Storm", "Ugetsu Kageuchi",
            "Kafziel", "Aiselne Drossel", "Irkalla",
        };
        constexpr uint32_t kMaxEffects = 4; // the icons a weapon can have

        // The effects of the weapon shown, from the icons the task has made for it, and the panel that explains them.
        void readEffects(uint32_t task, Player &p)
        {
            p.panel = guest::u16(task + 0xB0) != 0;
            // +0x88: another weapon is being loaded, and the icons are still the last one's. +0x54: the weapon.
            p.loaded = u32(task + 0x88) == 0 && u32(task + 0x54) != 0;
            if (const uint32_t panel = u32(task + 0x118); guest::isPointer(panel))
                p.page = static_cast<int>(u32(panel + 0x80));
            if (guest::u16(task + 0x84) == 0) // the Tutorial, World Competition: no icons, and the panel says this
            {
                p.effects = "Weapon effects disabled in this mode.";
                return;
            }
            if (!p.loaded)
                return;
            const uint32_t count = u32(task + 0x114);
            for (uint32_t i = 0; i < count && i < kMaxEffects; ++i)
                effects::add(p.effects, u8(task + 0x110 + i));
        }
    }

    const char *randomName(Random r)
    {
        return r == Random::Regular ? "RANDOM" : r == Random::Creation ? "RANDOM CREATION" : "";
    }

    const char *randomWords(Random r)
    {
        return r == Random::Regular    ? "Regular characters will be selected at random."
               : r == Random::Creation ? "Use a custom character with parts selected at random."
                                       : "";
    }

    const char *ownWeapon(const std::string &name, int weapon)
    {
        if (weapon != 0 && weapon != 1)
            return "";
        const size_t first = name.find_first_not_of(' '), last = name.find_last_not_of(' ');
        if (first == std::string::npos)
            return "";
        const std::string trimmed = name.substr(first, last - first + 1);
        for (const char *own : kOwnWeapons)
            if (trimmed == own)
                return weapon == 0 ? " 1P" : " 2P";
        return "";
    }

    Player equipped()
    {
        Player p;
        uint32_t t = guest::usaDisc() ? u32(guest::kRootTask) : 0;
        for (int n = 0; n < guest::kMaxTasks && guest::isPointer(t); ++n, t = u32(t))
            if (u32(t + 0x4C) == kWeaponTask)
            {
                p.weapon = static_cast<int>(u32(t + 0x7C));
                p.character = u32(t + 0x78);
                readEffects(t, p);
                break;
            }
        return p;
    }

    State read(uint32_t scene)
    {
        State s;
        if (scene != kScene || !guest::usaDisc())
            return s;
        bool empty[30] = {}, random[30] = {}, creation[30] = {}; // each panel is two sprites, with the same picture
        uint32_t t = u32(guest::kRootTask);
        for (int n = 0; n < guest::kMaxTasks && guest::isPointer(t); ++n, t = u32(t))
        {
            const uint32_t kind = u32(t + 0x4C);
            if (kind == kSelectTask)
            {
                s.on = true;
                for (uint32_t i = 0; i < 2; ++i)
                {
                    const uint8_t state = u8(t + 0x52 + i); // 0 a character, 3 a weapon, 6, 7 and 12 done, 8 and 9 the handicap, 2 and 13 not playing
                    Player &p = s.player[i];
                    p.state = state;
                    p.choosing = state == 0 || state == 3;
                    // 7: the weapon chosen still loads, and the other may be choosing already; 6: before the handicap.
                    p.done = state == 6 || state == 7 || state == 12;
                    p.handicap = state == 8 || state == 9;
                    p.slot = u8(t + 0x60 + i);
                    p.emptySlot = state == 0 && u8(t + 0x5A + i) == 0xFF; // its costume: none. And no picture: below
                }
            }
            else if (kind == kPanelTask)
            {
                if (const int slot = panelSlot(t); slot >= 0)
                {
                    const uint32_t picture = u32(t + 0x68);
                    empty[slot] = empty[slot] || picture == kNoPicture;
                    random[slot] = random[slot] || picture == kRandom;
                    creation[slot] = creation[slot] || picture == kRandomCreation;
                }
            }
            else if (kind == kWeaponTask)
            {
                const uint32_t player = u32(t + 0x60) - 1;
                if (player < 2)
                {
                    s.player[player].weapon = static_cast<int>(u32(t + 0x7C));
                    s.player[player].character = u32(t + 0x78);
                    readEffects(t, s.player[player]);
                }
            }
        }
        for (Player &p : s.player)
        {
            const bool on = p.state == 0 && p.slot >= 0 && p.slot < 30;
            p.noPicture = on && empty[p.slot];
            p.emptySlot = p.emptySlot && p.noPicture;
            p.random = !on ? Random::No : random[p.slot] ? Random::Regular : creation[p.slot] ? Random::Creation : Random::No;
        }
        return s;
    }
}
