// The game's memory (the PS2's 32 MiB, "guest" RAM), and the few things drawn from it that more than one part reads. An
// address that is not RAM reads as 0. Addresses and layouts: docs/GAME.md.
#pragma once

#include "host.h"

#include <cstring>
#include <string>

namespace sc3a::guest
{
    inline Sc3aHost g_host{}; // what the recomp says of the game: set by plugin.cpp before anything else runs

    // The disc most addresses were found on: what reads RAM by address is for it alone.
    inline bool usaDisc() { return g_host.serial != nullptr && std::strcmp(g_host.serial, "SLUS-21216") == 0; }

    inline const uint8_t *ptr(uint32_t address, uint32_t size) { return sc3a_guest_ptr(g_host.rdram, address, size); }

    template <typename T>
    T read(uint32_t address)
    {
        T v{};
        if (const uint8_t *p = ptr(address, sizeof(T)))
            std::memcpy(&v, p, sizeof(T));
        return v;
    }
    inline uint8_t u8(uint32_t address) { return read<uint8_t>(address); }
    inline uint16_t u16(uint32_t address) { return read<uint16_t>(address); }
    inline uint32_t u32(uint32_t address) { return read<uint32_t>(address); }
    inline float f32(uint32_t address) { return read<float>(address); }

    // Only ambience.cpp, chronicles.cpp (the cursor in MOVE, and time held by hold()), creator.cpp (the palette's cursor: take()) and testing.cpp change the
    // game's memory (docs/DESIGN.md).
    template <typename T>
    void write(uint32_t address, T v)
    {
        if (uint8_t *p = const_cast<uint8_t *>(ptr(address, sizeof(T))))
            std::memcpy(p, &v, sizeof(T));
    }

    // Whether a word can be a pointer to the game's data.
    inline bool isPointer(uint32_t v) { return v >= 0x100000u && v < SC3A_RAM_SIZE; }

    // The scene's first task (its address is here); each task begins with the next one's address.
    constexpr uint32_t kRootTask = 0x4EE024;

    // The scene's tasks in their order: "for (const uint32_t t : tasks())". None on another disc than the USA one.
    class tasks
    {
    public:
        struct End
        {
        };
        struct Iterator
        {
            uint32_t task;
            int left; // a list that never ends is left after this many
            uint32_t operator*() const { return task; }
            Iterator &operator++() { return task = u32(task), --left, *this; }
            bool operator!=(End) const { return left > 0 && isPointer(task); }
        };
        Iterator begin() const { return {usaDisc() ? u32(kRootTask) : 0, 400}; }
        End end() const { return {}; }
    };

    // A fight (docs/GAME.md, "Fight state"): the scene, the Museum's character viewer too; from its phase (addr_fight_phase), 1 while a pause menu is
    // open; and each fighter's block (side 0: player 1's, USA), in which the health is, a float, after the most it can be.
    constexpr uint32_t kFightScene = 8, kPause = 0x34, kHealth = 0x37E4;
    constexpr uint32_t fighter(int side) { return 0x4B2740u + static_cast<uint32_t>(side) * 0x1D780u; }

    // The controllers (USA; docs/GAME.md has the buttons' bits): what is held on one, or on either; and whether a left stick is pushed.
    // Player 2's can play the single-player modes, so whoever asks what the player does asks about both.
    constexpr uint32_t pad(int player) { return 0x46DB10u + static_cast<uint32_t>(player) * 0xD0u; }
    inline uint32_t held(int player) { return u32(pad(player)) & 0xFFFFu; }
    inline uint32_t held() { return held(0) | held(1); }
    inline bool stickPushed()
    {
        for (int player = 0; player < 2; ++player)
            for (uint32_t axis = 0x96; axis < 0x98; ++axis)
                if (const int v = u8(pad(player) + axis); v < 0x50 || v > 0xB0)
                    return true;
        return false;
    }

    // A string, up to its NUL or `max` bytes.
    inline std::string text(uint32_t address, size_t max = 512)
    {
        std::string s;
        for (size_t i = 0; i < max; ++i)
        {
            const uint8_t c = u8(address + static_cast<uint32_t>(i));
            if (c == 0)
                break;
            s += static_cast<char>(c);
        }
        return s;
    }

    // Sprite i of a batch of labels. The outlined font's glyph, from where it is in the texture (a 51-column grid of
    // 20-pixel cells on a 1024 x 512 page), is the character - 32 on the USA disc.
    struct Label
    {
        float x = 0, y = 0, width = 0;
        uint32_t rgba = 0;
        int glyph = 0;
    };
    inline Label label(uint32_t items, int32_t i)
    {
        const uint32_t p = items + static_cast<uint32_t>(i) * 0x28u;
        const int column = static_cast<int>((f32(p + 8) * 1024.0f - 1.5f) / 20.0f);
        const int row = static_cast<int>((f32(p + 0xC) * 512.0f - 1.0f) / 20.0f + 0.5f);
        const bool secondPage = static_cast<int8_t>(u8(p + 0x24)) == 1;
        return {f32(p), f32(p + 4), f32(p + 0x1C), u32(p + 0x18), row * 51 + column + (secondPage ? 0x4FB : 0)};
    }
}
