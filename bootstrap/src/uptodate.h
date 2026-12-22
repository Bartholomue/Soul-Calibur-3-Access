// Whether the built game is still the one its source makes, without asking sc3_build.py. Its answer depends on the
// folder's path: in a recomp that was renamed or moved it builds everything again, for half an hour, with nothing new.
#pragma once

#include <string>

namespace boot
{
    // True when the game was built from the release of the recomp that is in source\. When not, an update has put another there
    // since, whoever installed it and however long ago, and most of the build is done again.
    bool sameRelease(const std::string &source, const std::string &game);

    // True when the game was built from this release of the recomp (what SC3 Launcher goes by), after an older Access's
    // overlay was last taken out of the source, and its folder was not left half written. A build that was stopped before its last step leaves the game as it was: it counts as up to date.
    bool gameUpToDate(const std::string &source, const std::string &game, const std::string &build);

    // True unless a build was stopped while it wrote into the game's folder: a game that is there can be played.
    bool whole(const std::string &build);

    // True when the recomp's folder was renamed or moved since the game was built: whatever is built next, all of it is.
    bool moved(const std::string &build);
}
