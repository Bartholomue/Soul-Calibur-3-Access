// Chronicles of the Sword (scene 44, USA): the briefing's windows, put in an order the general rules can read, and the
// field map, which the game draws without a word: what the cursor is on, what lies around it, the roads while a unit's
// destination is chosen, and what our units do. Rules: docs/READING.md, "Chronicles". Addresses: docs/GAME.md.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace sc3a::chronicles
{
    constexpr uint32_t kScene = 44, kMenuScene = 41;

    // A text on the screen, as screen.cpp has it.
    struct Text
    {
        std::string text;
        int font = 0; // -1: a label
        float x = 0, y = 0;
        uint32_t rgba = 0;
        bool taken = false; // out: not for the general rules
    };
    struct Page
    {
        std::string panel;    // the panel at the bottom as a sentence, its name left out: "Level 1, Infantry. Health ..."
        std::string name;     // its name: "BARBARIAN", empty for a stronghold
        std::string selected; // "Selected units: 1/2" (the briefing)
        std::string heading;  // of the window, or of the EQUIP page: "Unit Menu", "SELECT WEAPON"
        std::string result;   // CHRONICLE RESULT: what was achieved and what wasn't, the gold and the time
        bool places = false;  // the page of starting places: their numbers are on the small map
        bool briefing = false; // the briefing's list of units, not the map
        bool window = false;  // a menu or a message is open over the page
    };
    // Reads the frame's texts: marks as taken the panel, and what is behind an open window.
    Page arrange(std::vector<Text> &texts);

    // The page of starting places: where a member of the sortie starts, "1, on the road between ...", or nothing.
    std::string startingPlace(const Page &page, const std::string &name);

    // The three saved games, to load (kMenuScene) or to save over (kScene): only their colour shows which is selected. Takes them
    // and their heading out of the texts. Gives the one selected, "" when it isn't that page.
    std::string selectedFile(std::vector<Text> &texts, std::string &heading);

    // BATTLE RESULT, after a battle of a chronicle: its table as a sentence, taken out of the texts. Its EXP counts up and the
    // page slides in: empty until the numbers have stood still for a moment. fresh: the page has just come, with the numbers from before the battle.
    std::string battleResult(std::vector<Text> &texts, bool fresh);

    struct Say
    {
        std::string text;
        bool interrupt = false;
        bool urgent = false; // an enemy that comes close: what is said next waits for it
    };
    // Once a frame, on the field map: what to say of it now. quiet: nothing else is on the screen (no story, menu, message).
    // lookAround: what surroundings() gives is said by itself too, when the cursor stops (outside MOVE, on nothing).
    void map(const Page &page, bool quiet, bool lookAround, uint32_t frame, std::vector<Say> &say);

    // In a battle of a chronicle, the mission it is fought under, when the picture shows it ("POISON": the fighters are in green flames), else "".
    std::string battleMission();

    // For the context key, with nothing open over the map: what is nearest to the cursor in the four directions, but for what it
    // is on; in MOVE, where the roads lead from the route's end. "" without a map that is the player's.
    std::string surroundings();

    // Where the cursor is on the map, for L3: "12, 40" is 12 to the east and 40 to the north of the south-west corner of the roads, in the
    // measure that distances are said in. Of the unit or stronghold it is on, if any; in MOVE, of the route's end. "" without a map that is the player's.
    std::string position(const Page &page);

    // For the tests: the same from the corner (the least x, the greatest z) and the place.
    std::string coordinates(float west, float south, float x, float z);

    // The next map() reads what the cursor is on as if the player had just come to the map (our settings menu has closed).
    void arrive();

    // Whether time passes on the field map, now: not before the chronicle starts, nor under a menu or a message. Once a frame.
    bool timeRuns();

    // For the tests: one point of the compass for each stronghold ("north-east", "upper east"), from where they are.
    std::vector<std::string> placeNames(const std::vector<std::pair<float, float>> &at);

    // UNIT TYPE's help, "Field Map: Move B Attack S Defend B Attack Stronghold B", with a pause after each grade, for the context key:
    // "Move: B. Attack: S. Defend: B. Attack Stronghold: B." "" for any other text.
    std::string grades(const std::string &help);
}
