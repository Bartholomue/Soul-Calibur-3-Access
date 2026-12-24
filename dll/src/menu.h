// Our settings menu: its pages, options and words, and where the player is in it. keys.cpp says when it opens and what is
// pressed; screen.cpp speaks what these return. Rules: docs/READING.md, "Our keys".
#pragma once

#include "tones.h"

#include <string>

namespace sc3a::menu
{
    std::string open();           // "SC3 Access Settings. Descriptions. Characters: Manual"
    std::string move(int step);   // up -1, down 1: the option come to, with its value
    std::string change(int step); // left -1, right 1: the new value, which is live and saved; on Learn Sounds the sound's next form, round and round
    std::string page(int step);   // L1 -1, R1 1: the page, then its first option
    std::string describe();       // what the option does as it is now

    bool learning();              // on Learn Sounds: coming to a sound plays it, and not the menu's own

    // The sound to play after a change: a volume's, at its new loudness, or the one being learned. tone -1: none of ours.
    struct Sample
    {
        int tone = -1;
        tones::Place place;
        int volume = 0;
    };
    Sample sample();

    // "Engine Settings: Press F2, PS, or hold SELECT + R3. Settings: Hold SELECT. Unit Info: L3 and R3. Context Key: Press R3.", said after the memory card check: the controller's names, as the player has them.
    std::string keysInWords();
    // What a disc other than the USA one lacks, said as the game starts: without it the silence of fights passes for a fault. Empty on the USA disc, and once Play SC3 Access.exe has warned of it (RegionWarning).
    std::string discInWords();
}
