// Practice's Glossary (scene 48, USA): a term's page. The screen shows seven lines of a longer text, some words of it yellow,
// which the general rules took for a selected row. The whole text and the line it is scrolled to are in the game's memory
// (docs/GAME.md, "Glossary"). The list of terms is read by the general rules. Rules: docs/READING.md, "Glossary".
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace sc3a::glossary
{
    constexpr uint32_t kScene = 48;

    struct Say
    {
        std::string text;
        bool interrupt = true;
    };

    // Once a frame. True while a term's page is up: nothing else reads the screen then. term: its name, as it is drawn
    // above the page ("" when it isn't yet). Fills `say` with what to speak now.
    bool frame(uint32_t scene, const std::string &term, std::vector<Say> &say);

    // The next frame() reads the page as if the player had just come to it (our settings menu has closed over it).
    void arrive();

    // The page's text, from the game's string: its rows, the colours gone and the buttons' pictures as words.
    std::vector<std::string> rows(const std::string &raw);

    // All of it as one reading: "Advantage. Type: State. Explanation: A condition when...".
    std::string whole(const std::string &term, const std::vector<std::string> &rows);
}
