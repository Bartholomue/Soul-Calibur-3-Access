// The player's options and the file they are kept in: settings.ini beside the DLL, which no release contains, so an update
// leaves it alone. The bootstrapper reads it too (UpdateEngine), and writes it on its own question's No. What each option does: docs/READING.md, "Our keys". Their names and words on the menu: menu.cpp.
#pragma once

#include <string>

namespace sc3a::settings
{
    // In the order of the file's sections. All are switches (on or off) but QuickTimeHandicap, UnitSpeechDelay and the volumes, numbers.
    enum Option
    {
        Characters,
        Costumes,
        CreatedCharacters,
        Stages,
        Weapons,
        WeaponEffects,
        CreationItems,
        Gauges, // "Alignment and Temperament"
        Surroundings, // Chronicles' map
        Gallery,      // the Museum's Art Gallery
        ButtonsInterrupt,
        ButtonHelp,      // the buttons a screen shows (buttons.h)
        HealthReport,    // on: Verbose ("TAKI, 200."), off: Brief ("200")
        QuickTimeHandicap, // frames before a quick-time prompt's buttons are drawn that they are read
        UnitSpeechDelay,   // milliseconds that Chronicles' map is held after L1 or R1 (chronicles::hold())
        SaleStatusFirst,   // the Shop: "Sold out." or "Not enough gold." before the item, not after its price
        UiSounds,
        Ambience, // the volume of the stages' own sounds: 12 is the game's own
        MySide,    // "My Side", when two people play (cues.cpp, mine()): on: player 2's, off: player 1's
        MyAttacks, // the volumes of our sounds in a fight (cues.h): "My Action Cues"
        OpponentAttacks,
        AttackTiming,  // "Action Cue Timing": on: Active (as an attack can first hit), off: Startup (as it begins)
        MyPosture,       // "My Posture Cues": crouching and standing up
        OpponentPosture,
        MyHealth, // "My Health Monitor"
        OpponentHealth,
        Pings, // "Player Pings": L3 and R3
        RingEdge,   // the volumes of the sounds that go on near the ring's edge and a wall (ring.h): "Ring Edge Cues"
        Walls,      // "Wall Cues"
        GrabIndicator, // the volume of its tick
        GrabView,   // "Grab View": whose grab's reach is ticked for: on: the opponent's, off: the player's
        Bomb,       // "Bomb Cues": the volume of the bomb's ticks in Blast Chase
        ContactAlert, // the volume of the sounds on Chronicles' map: units that meet, a stronghold attacked, a unit that arrives
        UpdateEngine, // the bootstrapper asks GitHub for a newer recomp at each start
        UpdateAccess, // and for a newer version of this
        RegionWarning, // still to be warned that the disc isn't the USA one: off once the bootstrapper has. Not in the menu
        Options
    };
    constexpr int kQuickTimeMost = 8, kQuickTimeDefault = 0;
    constexpr int kSpeechDelayMost = 5000, kSpeechDelayStep = 250; // milliseconds, the user's wish (2026-12-27); 0 is off
    constexpr int kVolumeMost = 15, kVolumeDefault = 12; // as the game's own volumes; 0 is off

    // Reads the file in this folder (its last slash included); what is missing or not understood is the default.
    void load(const std::string &folder);

    // Descriptions on Automatic, the interrupting, Button Help, the health with its name, the sounds, the updates or the disc's warning on.
    // What each is by default: kEntries in settings.cpp. A number is on when it isn't 0.
    bool on(Option option);
    // The option's value: 0 or 1 for a switch.
    int value(Option option);
    bool isNumber(Option option);
    bool isVolume(Option option);
    int step(Option option); // how far one press of Left or Right changes a number

    // Changed and saved at once. A number is kept within its range, on one of its steps.
    void set(Option option, int value);
}
