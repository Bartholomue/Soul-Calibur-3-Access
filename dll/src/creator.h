// Character Creation (scene 39, USA): its menus, the editor's pages and lists, the colours and Name Entry, and Standard
// Character Color Edit (scene 40), read from the
// game's own state, with descriptions of our own for what the screen shows only as pictures (hair, clothes, faces,
// colours). Rules: docs/READING.md, "Character Creation". Addresses: docs/GAME.md.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace sc3a::creator
{
    // A text on the screen, as screen.cpp has it.
    struct Drawn
    {
        std::string text;
        int font = 0;
        float x = 0, y = 0;
        bool selected = false; // the focus, as the general rules find it (the one that blinks)
        uint32_t rgb = 0;      // its colour now, red low
    };
    enum class Kind // which of the player's settings decides whether it is said
    {
        Game,      // what the screen shows: always
        Item,      // our description of a hairstyle, a face, clothes, an outfit
        Character, // of a saved character
        Gauges,    // the alignment and the temperament
    };
    struct Say
    {
        std::string text;
        bool interrupt = false; // a move: over what is being said. Else behind it (a description)
        Kind kind = Kind::Game;
    };
    enum class Result
    {
        Off,     // not here, or something not known here is up: the general rules read the screen
        Wait,    // the general rules read this screen, but not yet: part of it is still to be drawn
        Reading, // this screen is read here
    };

    // Once a frame. Fills `say` with what to speak now.
    Result frame(uint32_t scene, const std::vector<Drawn> &drawn, std::vector<Say> &say);

    // For the context key: our description of what is selected, then the gauges in the editor. "" when there is nothing to
    // describe. wait: it is not settled yet (the gauges still slide): ask again next frame.
    std::string about(bool &wait);

    // The next frame() reads the screen as if the player had just come to it (our settings menu has closed over it).
    void arrive();

    // A colour in words ("dark red"), from the game's rgb (red in the low byte). skin: as it looks on the body, which is
    // much paler than the colour chosen.
    std::string colourName(uint32_t rgb, bool skin = false);

    // Our description of a part ("Hair", "Crew Cut"), or "" when there is none. gender: 0 male, 1 female.
    std::string describe(int gender, const std::string &part, const std::string &name);
    // The same by the game's number for it, as the Armor Shop has it.
    std::string describe(int number);

    // A created character in the select screen's list of a memory card (card 0 or 1; row "2: ANBU"), in words made from
    // what its record says it wears: nothing is written for a character. "" when the record isn't found.
    std::string cardCharacter(int card, const std::string &row);
}
