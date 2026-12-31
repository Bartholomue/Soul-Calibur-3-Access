// The pause menu's Command List (the move list): the selected move read from the game's own list, with its command
// and attack levels. On screen the commands and levels are pictures and the selection is a green bar: none of it is
// text. USA disc only (the state's addresses).
#pragma once

#include <string>

namespace sc3a::movelist
{
    // Called each frame while the Command List's tab row is on the screen. True when the list is being read (the
    // generic screen reader stays quiet then); `say` gets the words when the selection or the tab changed.
    bool frame(std::string &say);

    // Leaves the list (the tab row is gone): the next frame() starts over, the tab named again.
    void reset();

    // A command string of the move list as words: "$Q24/$Q33/ $Q33/" -> "down back A, A".
    std::string spokenCommand(const std::string &raw);

    // A move icon ($Q24-$Q49) as words: "down back", "hold forward", "A", "hold B". Also used for commands the game puts
    // in other text (the Tutorial's "In your case, perhaps {c100}.").
    std::string iconWords(int n);

    // The attack levels' bytes as words ("high, mid"), or "" when one is not known.
    std::string spokenLevels(const std::string &raw);

    // And its other signs ("unblockable, switch to stance").
    std::string spokenProperties(const std::string &raw);

    // A whole move, from its four strings: "name. command. levels, other signs." Without a name (the bonus characters' moves) it begins with the command.
    std::string spokenMove(const std::string &name, const std::string &command, const std::string &levels, const std::string &properties);
}
