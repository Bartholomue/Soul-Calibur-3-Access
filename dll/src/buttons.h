// The buttons that a screen shows ("L1 or R1: Change Costume"), from the game's own lines with their pictures' codes ("$Q8/$Q6/ Change
// Costume"): what they say, and when. Button Help turns them off. Rules: docs/READING.md, "Button help".
#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace sc3a::buttons
{
    // A line cut at its pictures, "$Q<n>/": the text between them, one part more than there are pictures.
    struct Line
    {
        std::vector<std::string> parts;
        std::vector<int> icons;
    };
    Line split(const std::string &line);

    // What a line of buttons says, one phrase for each of them. help is false for any other line: one with words before its first
    // picture, or that goes on as a sentence ("Square to create new data"), or with a move's pictures in it.
    struct Help
    {
        bool help = false;
        std::vector<std::string> phrases; // none for pictures alone
    };
    Help read(const Line &line, std::string (*nameOf)(int icon));

    // "SELECT BUTTON: ICON DATA", written out by the game: "SELECT: ICON DATA". Empty for any other text.
    std::string written(const std::string &text);

    // Each phrase is told once on a page, behind everything else, as some take turns at one place and others blink.
    // "Cross or Circle: Confirm", "Triangle or Square: Back": the same in every menu, so never said (the user, 2026-12-20).
    bool universal(const std::string &phrase);

    class Teller
    {
    public:
        struct Now
        {
            uint32_t tick = 0;
            std::string page;     // another one: everything may be told again
            uint32_t spoke = 0;   // when something else of the screen was last said; 0: never (a save state just loaded)
            uint32_t pressed = 0; // when a button was last pressed
            bool idle = false;    // what was said is probably over
            bool keep = false; // a menu's page, whose hints may take turns at one place (the Shop, Character Creation) and are left and come back to: what is gone isn't told again when it comes back
        };
        // This frame's phrases, in reading order. Returns what to say now, or nothing.
        std::string frame(const std::vector<std::string> &phrases, const Now &now);
        // What was last told was cut off before it was heard.
        void unheard();
        void forget();

    private:
        struct Phrase
        {
            uint32_t since = 0, last = 0;
            int frames = 0;
            bool told = false;
        };
        std::map<std::string, Phrase> m_phrases;
        std::vector<std::string> m_told; // the last ones told
        bool m_cut = false; // they were cut off
        std::string m_page;
    };
}
