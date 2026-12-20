// What the parts of the DLL are told of the game: where its things are, what it draws, its pads and the engine's own keys.
// plugin.cpp makes it all out of the recomp's plugin interface (sc3_plugin.h); nothing else here knows of that.
//
// The game's memory is only read (but for the few places guest.h names). Guest addresses index it directly after masking
// (sc3a_guest_ptr below).
#pragma once

#include <cstdint>

constexpr uint32_t SC3A_RAM_SIZE = 32u * 1024u * 1024u;

// What the game is and where its things are, for the disc it was built from.
struct Sc3aHost
{
    uint8_t *rdram;       // the EE's 32 MB
    const char *title;    // "Soulcalibur III (USA)"
    const char *boot_elf; // "SLUS_212.16", "SCES_533.12", "SCKA_200.59"
    const char *serial;   // "SLUS-21216" ...
    // sc3_addresses.txt's names, in this disc's column
    uint32_t addr_text;         // Text: the text renderer (mode, string, argument)
    uint32_t addr_text_state;   // TextState: font, colour, position of the next draw
    uint32_t addr_labels;       // Labels: picture labels (items, count, alpha index)
    uint32_t addr_two_d;        // TwoD: +0x4C the labels' texture file
    uint32_t addr_frame_kick;   // FrameKick: once per game frame
    uint32_t addr_frame_number; // FrameNumber
    uint32_t addr_scene;        // Scene: the screen the game is in
    uint32_t addr_screen_mode;  // ScreenMode: pointer; +0x50 non-zero in 16:9
    uint32_t addr_fight_phase;  // FightPhase: where a fight is (docs/GAME.md)
};

enum : uint32_t
{
    SC3A_EV_TEXT = 1,       // before the text renderer runs: a[0] mode, a[1] string, a[2] argument
    SC3A_EV_TEXT_DONE = 2,  // after it: a[0] mode, a[1] the guest sp the call had
    SC3A_EV_LABELS = 3,     // before the labels draw: a[0] items, a[1] count, a[2] alpha index, a[3] texture file
    SC3A_EV_FRAME = 4,      // before the frame's kick: a[0] FrameNumber, a[1] Scene
    SC3A_EV_TEXT_PIECE = 5, // a formatted piece about to be drawn (markup applied, %s filled in): text, length, x, y
};

struct Sc3aEvent
{
    uint32_t kind; // SC3A_EV_*
    uint32_t ra;   // the guest return address: which game code made the call
    uint32_t sp;   // the guest stack pointer at the call
    uint32_t a[4]; // per kind, see above
    const char *text; // a piece: valid during the event only, length bytes
    uint32_t length;
    float x, y; // where it begins, in pixels of the 640 x 448 screen
};

// One player's pad, as read from this PC's keyboard and controllers (never from anywhere else).
struct Sc3aPad
{
    uint32_t player;        // 0: the keyboard and the first controller; 1: the second controller
    uint32_t buttons;       // the PS2's bits: SC3A_PAD_*
    uint8_t rx, ry, lx, ly; // 0x80 at rest
    uint8_t pressure[12];   // right, left, up, down, triangle, circle, cross, square, L1, L2, R1, R2
};

enum : uint32_t
{
    SC3A_PAD_SELECT = 1 << 0, SC3A_PAD_L3 = 1 << 1, SC3A_PAD_R3 = 1 << 2, SC3A_PAD_START = 1 << 3,
    SC3A_PAD_UP = 1 << 4, SC3A_PAD_RIGHT = 1 << 5, SC3A_PAD_DOWN = 1 << 6, SC3A_PAD_LEFT = 1 << 7,
    SC3A_PAD_L2 = 1 << 8, SC3A_PAD_R2 = 1 << 9, SC3A_PAD_L1 = 1 << 10, SC3A_PAD_R1 = 1 << 11,
    SC3A_PAD_TRIANGLE = 1 << 12, SC3A_PAD_CIRCLE = 1 << 13, SC3A_PAD_CROSS = 1 << 14, SC3A_PAD_SQUARE = 1 << 15
};

// A function of the game to run at the frame's end: what it returns is dropped.
struct Sc3aCall
{
    uint32_t address; // where the function begins, in this disc's program
    uint32_t a[4];    // a0 to a3
    float f[2];       // f12, f13
};

// What the engine's own keys have done: value, or text.
enum : uint32_t
{
    SC3A_WIN_NOTICE = 1,     // a line shown over the game: text
    SC3A_WIN_SETTINGS = 2,   // the settings window (F2): 1 open, 0 closed
    SC3A_WIN_FRAME_RATE = 3, // the frame rate display (F3): 1 on, 0 off
    SC3A_WIN_MODE = 4,       // F11: 0 a window, 1 full screen, 2 borderless
    SC3A_WIN_SPEED = 5,      // the game's speed in percent, 0 unlimited: not 100 while fast forward is held
    SC3A_WIN_CAPTURE = 6,    // F8: a picture captured
    SC3A_WIN_NEXT_FRAME = 7, // F10, while the game is paused
};

// A guest address in EE RAM as a host pointer, or null when it is not RAM (the scratchpad, devices).
inline const uint8_t *sc3a_guest_ptr(const uint8_t *rdram, uint32_t address, uint32_t size)
{
    if (address >= 0x80000000u && address < 0xC0000000u)
        address &= 0x1FFFFFFFu;
    else if (address >= 0x20000000u && address < 0x40000000u)
        address &= 0x0FFFFFFFu;
    if (address >= SC3A_RAM_SIZE || size > SC3A_RAM_SIZE - address)
        return nullptr;
    return rdram + address;
}
