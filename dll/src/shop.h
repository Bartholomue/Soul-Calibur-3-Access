// The Shop (scene 37, Mode Select's and Chronicles'): what its own state in RAM says before it is drawn, or never in words
// (USA). Which item the cursor is on, which tab, and the keeper's whole sentence while it is still being typed.
// Rules: docs/READING.md, "Shop". Addresses: docs/GAME.md, "The Shop".
#pragma once

#include <cstdint>
#include <string>

namespace sc3a::shop
{
    constexpr uint32_t kScene = 37;

    enum class Counter
    {
        Armor,
        Weapons,
        Items
    };
    struct State
    {
        bool known = false; // the rest is: in the Shop, on the USA disc
        Counter counter = Counter::Weapons;
        int item = -1;      // the game's number of the one selected in a list, its question included; -1 in the menu
        int row = -1;       // and the row of the list it is on, at the items' counter: several can be the same item ("Custom Character +1")
        std::string tab;    // the Armor Shop's, which are pictures: "Men, upper body"
        std::string keeper; // what the keeper is saying, on one line
    };
    State read(uint32_t scene);

    // Whether what is drawn of the keeper's words so far is the start of `keeper`: the same letters, whatever the spaces
    // and lines between them.
    bool startsWith(const std::string &keeper, const std::string &drawn);
}
