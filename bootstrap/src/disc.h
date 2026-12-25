// Which discs Soulcalibur III Access is made for, and whether the player's is one of them. The recomp plays others too (European, Korean,
// modified ones): there the fights have none of our sounds and less is read, and main.cpp warns of it once (RegionWarning, settings.h).
#pragma once

#include <string>

namespace boot
{
    // Before the build, from what sc3_build.py --check says of the disc: "USA disc (SLUS-21216)". False for one called a
    // "fan mod"; else goes by the serial, which a modified disc shares with the one it is made from. True when there is none: nothing to warn of.
    bool supportedDisc(const std::string &what);

    // Once built, from the game folder's sc3_build.json: goes by the SHA-1 of the disc's program, which tells a modified disc too. True when it has none.
    bool supportedGame(const std::string &json);
}
