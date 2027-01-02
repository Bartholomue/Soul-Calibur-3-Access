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

    // Whether a unit of the player's in this sortie has this name (the roster alone has people who are the enemy's too, LUNA).
    bool ours(const std::string &name);

    struct Say
    {
        std::string text;
        bool interrupt = false;
        bool urgent = false; // an enemy that comes close: a press doesn't cut it off, nor what is said next
    };
    // Once a frame, on the field map: what to say of it now. quiet: nothing else is on the screen (no story, menu, message).
    // listed: the panel's unit is a row of the menu that is open (a stronghold's, of who is in it), which says its name.
    // lookAround: what is around, as position() has it, is said by itself too, when the cursor stops.
    // buttonHelp: "Circle: Go there." behind the stop suggested for what is too far.
    void map(const Page &page, bool quiet, bool listed, bool lookAround, bool buttonHelp, uint32_t frame, std::vector<Say> &say);

    // In a battle of a chronicle, the mission it is fought under, when the picture shows it ("POISON": the fighters are in green flames), else "".
    std::string battleMission();

    // Once a frame, in every scene: what has just begun on the map (docs/GAME.md, "Who faces whom"). Not for the enemy's strongholds, nor for a soldier to be
    // rescued; nor what went on already as the map came.
    struct Contact
    {
        bool units = false; // BATTLE can be chosen for one of our units: it and an enemy unit have met, or it is at a stronghold of ours that is attacked
        bool siege = false; // the enemy has begun to attack a stronghold of ours
        bool assault = false; // one of ours has begun to attack a stronghold of the enemy's
        bool arrival = false; // one of ours has arrived where it was sent, as map() says it, and attacks nobody there
    };
    Contact contact();

    // Whether there is a map that is the player's: L3 and R3 have something to say there.
    bool onMap();

    // Where the cursor is on the map, for L3, behind what is there: "MEMORY: 12, 40.", "Enemy central stronghold: ...", "Road: ...", or the
    // numbers alone off the roads. Then what is nearest in the four directions, but for what it is on; in MOVE, where the roads lead. "12, 40" is 12 to the east and 40 to the north of the south-west corner of the roads, in the
    // measure that distances are said in. Of the unit or stronghold it is on, if any; in MOVE, of the route's end. "" without a map that is the player's.
    std::string position(const Page &page);

    // For the context key, R3, with nothing open over the map: how what is there is, "Health 300/424. Facing enemy Infantry 2.", "Durability 100/100. Empty.", then
    // the units of the other side as near as the warnings call close, with their distance, or that there are none. On an empty spot the enemy's.
    std::string condition(const Page &page);

    // For the tests: the numbers of position() from the corner (the least x, the greatest z) and the place.
    std::string coordinates(float west, float south, float x, float z);

    // For the tests: how far a place is from the line between a and b.
    float fromLine(float x, float z, float ax, float az, float bx, float bz);

    // The next map() reads what the cursor is on as if the player had just come to the map (our settings menu has closed).
    void arrive();

    // In MOVE, after "Too far for one move: go to ...": whether that stop can still be gone to, so that Circle is ours; then the next map() puts the cursor on it,
    // and after it the game is to get its Circle, once.
    bool suggests();
    void goToStop();
    bool confirms();

    // A save state was loaded: all that is known of the map is of another moment, and what differs now is no news.
    void loaded();

    // Whether time passes on the field map, now: not before the chronicle starts, nor under a menu or a message. Once a frame.
    bool timeRuns();

    // Once a frame, after timeRuns(); here: in Chronicles' scene. Unit Speech Delay: L1 or R1 pressed while time runs holds the map for so many frames, each press anew, by
    // the game's own way of holding it for FIELD MAP; letGo ends it, as does the game when something happens. True while it is held, and until time runs again.
    bool hold(bool here, uint32_t frames, bool letGo);

    // For the tests: one point of the compass for each stronghold ("north-east", "upper east"), from where they are.
    // `among`: places that span the map, when it isn't these alone.
    std::vector<std::string> placeNames(const std::vector<std::pair<float, float>> &at, const std::vector<std::pair<float, float>> &among = {});
    // Behind those names, " 1", " 2" where two are still the same (the user, 2026-12-28): from left to right or downwards, the main ones last. Else "".
    std::vector<std::string> placeNumbers(const std::vector<std::string> &names, const std::vector<std::pair<float, float>> &at, const std::vector<bool> &main);

    // UNIT TYPE's help, "Field Map: Move B Attack S Defend B Attack Stronghold B", with a pause after each grade, for the context key:
    // "Move: B. Attack: S. Defend: B. Attack Stronghold: B." "" for any other text.
    std::string grades(const std::string &help);
}
