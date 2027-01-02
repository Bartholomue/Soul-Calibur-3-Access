#include "chronicles.h"
#include "fight.h"
#include "guest.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <deque>
#include <map>
#include <set>
#include <tuple>
#include <utility>

namespace sc3a::chronicles
{
    using guest::f32;
    using guest::u16;
    using guest::u32;
    using guest::u8;

    namespace
    {
        bool near(float a, float b, float by) { return std::fabs(a - b) <= by; }
        bool visibleText(const Text &t) { return (t.rgba >> 24) >= 0x10 && !t.text.empty(); }

        // ---- the windows

        // The panel at the bottom (a unit's or a stronghold's): three lines 21 pixels apart, words at x 130 and what they
        // say further right, under the name at x 98. L1 and R1 turn a unit's pages: level, record, strength.
        bool panelWord(const std::string &s)
        {
            for (const char *w : {"Health", "Weapon", "Durability", "Mission", "Wins", "Losses", "EXP", "STR", "VIT", "AGI"})
                if (s == w)
                    return true;
            return s.compare(0, 6, "Level ") == 0;
        }

        void readPanel(std::vector<Text> &texts, Page &page)
        {
            std::vector<Text *> words;
            for (Text &t : texts)
                if (t.font == 1 && t.x < 140.0f && t.y > 280.0f && panelWord(t.text))
                    words.push_back(&t);
            if (words.size() < 2)
                return;
            std::sort(words.begin(), words.end(), [](const Text *a, const Text *b) { return a->y < b->y; });
            // Two pages drawn at once while they turn ("Wins 0 106. STR."): neither, for those frames.
            bool turning = false;
            for (size_t k = 1; k < words.size(); ++k)
                turning = turning || near(words[k]->y, words[k - 1]->y, 4.0f);
            if (turning)
            {
                for (Text &t : texts)
                    t.taken = t.taken || (t.font == 1 && t.y > words.front()->y - 40.0f);
                return;
            }
            for (Text *w : words)
            {
                w->taken = true;
                std::string line = w->text;
                for (Text &v : texts)
                    if (!v.taken && v.font == 1 && v.x > w->x + 40.0f && near(v.y, w->y, 4.0f))
                    {
                        v.taken = true;
                        line += (line.compare(0, 6, "Level ") == 0 ? ", " : " ") + (v.text == "none" ? "nothing" : v.text);
                    }
                if (line.size() > 17 && line.compare(0, 8, "Mission ") == 0 && line.find("Nothing") != std::string::npos)
                    continue; // "Mission ---- Nothing ----": a stronghold like any other
                if (line.compare(0, 8, "Mission ") == 0)
                    line.erase(0, 8); // "POISON" says it (the user, 2026-12-14)
                if (const size_t most = line.find("/---"); most != std::string::npos) // the EXP of who can rise no more
                    line.resize(most);
                page.panel += (page.panel.empty() ? "" : " ") + line + ".";
            }
            for (Text &t : texts)
                if (!t.taken && t.font == 1 && t.x < 120.0f && t.y < words.front()->y - 12.0f && t.y > words.front()->y - 40.0f)
                {
                    t.taken = true;
                    page.name = t.text;
                }
        }

        bool red(uint32_t rgba) { return (rgba & 0xFFFFFFu) == 0x00007Fu; }
        bool hasSmallLetters(const std::string &s)
        {
            return std::any_of(s.begin(), s.end(), [](unsigned char c) { return std::islower(c); });
        }
    }

    static const char *const kJoined = "Units That Have Joined You";

    // CHRONICLE RESULT's other page, on L1 and R1 when somebody has joined: "Level 21", "ABELIA" and "<Sword & Shield>" on a row for each. Its
    // columns are where the menu's are, so the general rules took the rows for the menu's. Empty when it isn't this page.
    static std::string joinedUnits(std::vector<Text> &texts)
    {
        const auto title = std::find_if(texts.begin(), texts.end(), [](const Text &t) { return t.text == kJoined && t.font == 1 && t.y < 90.0f; });
        if (title == texts.end())
            return {};
        title->taken = true;
        std::string out;
        for (Text &level : texts)
        {
            if (level.taken || level.font != 1 || level.x > 120.0f || level.text.compare(0, 6, "Level ") != 0)
                continue;
            std::vector<Text *> row;
            for (Text &t : texts)
                if (!t.taken && &t != &level && t.font == 1 && near(t.y, level.y, 4.0f))
                    row.push_back(&t);
            std::sort(row.begin(), row.end(), [](const Text *a, const Text *b) { return a->x < b->x; });
            level.taken = true;
            std::string line;
            for (Text *t : row)
            {
                t->taken = true;
                std::string word = t->text;
                word.erase(std::remove_if(word.begin(), word.end(), [](char c) { return c == '<' || c == '>'; }), word.end());
                line += (line.empty() ? "" : ", ") + word;
                if (t == row.front())
                    line += ", level " + level.text.substr(6);
            }
            out += (out.empty() ? ": " : " ") + (line.empty() ? level.text : line) + ".";
        }
        return kJoined + (out.empty() ? "." : out);
    }

    // CHRONICLE RESULT's first page: the goals reached are white, the others dim (202020).
    static std::string chronicleResult(std::vector<Text> &texts)
    {
        const std::string joined = joinedUnits(texts);
        std::string done, missed, more;
        const bool assessment = std::any_of(texts.begin(), texts.end(), [](const Text &t) { return t.text == "Assessment"; });
        for (Text &t : texts)
        {
            if (t.font == 2 && t.text.size() > 5 && t.text.compare(t.text.size() - 5, 5, " Gold") == 0)
            {
                t.taken = true;
                more = "Gold: " + t.text.substr(0, t.text.size() - 5) + "." + (more.empty() ? "" : " " + more);
            }
            else if (t.font == 0 && t.text.compare(0, 4, "Time") == 0 && t.text.size() > 4 && std::isdigit(static_cast<unsigned char>(t.text[4])))
            {
                t.taken = true;
                std::string time = t.text.substr(4); // 00'14"04
                std::replace_if(time.begin(), time.end(), [](char c) { return c == '\'' || c == '"'; }, ':');
                more += (more.empty() ? "" : " ") + std::string("Time: ") + time + ".";
            }
            else if (assessment && t.text == "Assessment")
                t.taken = true;
            else if (assessment && t.font == 0 && near(t.x, 56.0f, 12.0f) && t.y > 90.0f && t.y < 320.0f)
            {
                t.taken = true;
                std::string &to = (t.rgba & 0xFFu) <= 0x48u ? missed : done;
                to += (to.empty() ? "" : " ") + t.text;
            }
        }
        if (!joined.empty())
            return joined; // the gold and the time were said with the first page
        std::string out;
        if (!done.empty())
            out = "Achieved: " + done;
        if (!missed.empty())
            out += (out.empty() ? "" : " ") + std::string("Not achieved: ") + missed;
        return out + (out.empty() || more.empty() ? "" : " ") + more;
    }

    Page arrange(std::vector<Text> &texts)
    {
        Page page;
        for (Text &t : texts)
        {
            // FIELD MAP's two lines at the bottom take turns every second; the map is read as ever.
            t.taken = t.text == "NOW LOADING" || t.text == "Confirm battlefield." || t.text == "Cross or Circle Back";
            if (t.text == "Victory Conditions" || t.text == "Loss Conditions")
                t.text += ":";
        }
        static int fieldMap = 0; // frames since one of them was drawn (there is a gap between the two)
        fieldMap = std::any_of(texts.begin(), texts.end(), [](const Text &t) { return t.taken && t.text != "NOW LOADING"; }) ? 0 : fieldMap + 1;
        for (Text &t : texts)
            if ((t.text == "1P PAUSE" || t.text == "2P PAUSE") && fieldMap < 20 && std::none_of(texts.begin(), texts.end(), [](const Text &o) { return o.text == "CLOSE"; }))
                t.taken = true;
        // The units of ours that have fallen, in the corner with their empty bars, drawn anew after each battle and speech: "ABELIA is retreating." has said it.
        for (Text &t : texts)
            if (t.font == 0 && t.y > 325.0f && (near(t.x, 32.0f, 2.0f) || near(t.x, 252.0f, 2.0f)) && ours(t.text))
                t.taken = true;
        readPanel(texts, page);
        const bool briefing = std::any_of(texts.begin(), texts.end(), [](const Text &t) { return t.text == "CHRONICLE BRIEFING"; });
        page.briefing = briefing;
        const auto drawn = [&](const char *what) { return std::any_of(texts.begin(), texts.end(), [&](const Text &t) { return t.text == what; }); };
        // Of a chronicle lost, and of the page that says that somebody has joined, the heading is drawn 5 frames after the rest: nothing is read
        // until then (half a second at most), or it cuts the rest off.
        static int headless = 0;
        const bool result = drawn("CHRONICLE RESULT");
        headless = !result && (drawn("Assessment") || drawn(kJoined)) ? headless + 1 : 0;
        if (result)
            page.result = chronicleResult(texts);
        else if (headless > 0 && headless <= 30)
            for (Text &t : texts)
                t.taken = true;
        if (!briefing)
            return page;
        // The line at the bottom turns from one to the other every second: "START BUTTON: Briefing Menu", "Unit Menu".
        for (Text &t : texts)
        {
            if (t.font == -1 && (t.text == "Unit Menu" || t.text.compare(0, 13, "START BUTTON:") == 0))
            {
                t.taken = true; // (its buttons: buttons.h)
            }
            // The numbers of the starting places, on the small map at the right (chronicle 15's "1" is at 339; the list's names are centred on 208).
            if (t.font == 1 && t.x > 300.0f && t.text.size() == 1 && t.text[0] >= '1' && t.text[0] <= '9')
            {
                t.taken = true;
                page.places = true;
            }
            if (t.text.compare(0, 14, "SELECTED UNIT ") == 0)
            {
                t.taken = true;
                page.selected = "Selected units: " + t.text.substr(14);
            }
        }
        // A message over the list ("Select sortie members." / "Press Cross or Circle to continue."), in the list's own font
        // and grey: its lines are sentences, the list's names are capitals.
        const auto message = std::find_if(texts.begin(), texts.end(), [](const Text &t) {
            return t.font == 1 && t.text.size() > 12 && t.text.compare(t.text.size() - 12, 12, "to continue.") == 0;
        });
        if (message != texts.end())
        {
            page.window = true;
            for (Text &t : texts)
                if (t.font != 2 && !(t.font == 1 && hasSmallLetters(t.text)))
                    t.taken = true;
            return page;
        }
        // A menu over the list (Unit Menu, BRIEFING MENU): a red heading and rows centred on the screen, where the list's are
        // centred on x 208. The list's row stays lit behind it.
        const auto heading = std::find_if(texts.begin(), texts.end(), [](const Text &t) {
            return t.font == 1 && red(t.rgba) && t.x >= 200.0f && visibleText(t);
        });
        if (heading != texts.end())
        {
            page.window = true;
            page.heading = heading->text;
            heading->taken = true;
            for (Text &t : texts)
                if (t.font == 1 && t.x < 200.0f)
                    t.taken = true;
        }
        // A question over the list ("Sortie with these members.", ERASE's): the list is drawn behind it, its selected row still blinking, and
        // the screen never came to rest. Its rows are 32 apart from y 97, in capitals (names have no others); the question's lines are neither.
        const auto answer = [&](const char *word) {
            return std::find_if(texts.begin(), texts.end(), [&](const Text &t) { return t.font == 1 && !t.taken && t.text == word; });
        };
        if (const auto yes = answer("Yes"), no = answer("No"); yes != texts.end() && no != texts.end() && near(yes->y, no->y, 2.0f))
        {
            page.window = true;
            for (Text &t : texts)
                if (t.font == 1 && t.x < 208.0f && !hasSmallLetters(t.text))
                    for (int row = 0; row < 6; ++row)
                        t.taken = t.taken || near(t.y, 97.0f + 32.0f * static_cast<float>(row), 2.0f);
        }
        // EQUIP's two pages, beside the panel: "SELECT DISCIPLINE", "SELECT WEAPON".
        for (Text &t : texts)
            if (t.font == 0 && t.y < 90.0f && t.text.compare(0, 7, "SELECT ") == 0)
            {
                page.window = t.taken = true;
                page.heading = t.text;
            }
        return page;
    }

    std::string selectedFile(std::vector<Text> &texts, std::string &heading)
    {
        constexpr uint32_t kFiles = 0x57D0A0; // its task: the file selected at +0x80
        constexpr float kTop = 80.0f, kHigh = 96.0f;
        const bool page = std::any_of(texts.begin(), texts.end(), [](const Text &t) {
            return t.font == 1 && near(t.y, 34.0f, 4.0f) && t.text.size() > 5 && t.text.back() == '.';
        });
        if (!page || !guest::usaDisc())
            return {};
        std::string files[3];
        std::vector<Text *> lines;
        for (Text &t : texts)
            if (t.font == 1 && t.y >= kTop && t.y < kTop + 3 * kHigh)
                lines.push_back(&t);
        std::sort(lines.begin(), lines.end(), [](const Text *a, const Text *b) { return a->y < b->y; });
        for (const Text *t : lines)
        {
            std::string &file = files[static_cast<int>((t->y - kTop) / kHigh)];
            file += (file.empty() ? "" : ", ") + t->text;
        }
        for (const std::string &file : files)
            if (file.compare(0, 8, "Data No.") != 0 && file != "No data.")
                return {};
        uint32_t selected = 3;
        for (const uint32_t task : guest::tasks())
            if (u32(task + 0x4C) == kFiles)
                selected = u32(task + 0x80);
        if (selected > 2)
            return {};
        for (Text *t : lines)
            t->taken = true;
        for (Text &t : texts)
            if (t.font == 1 && near(t.y, 34.0f, 4.0f))
            {
                t.taken = true;
                heading = t.text.substr(0, t.text.size() - 1);
            }
        // Two empty ones would sound the same.
        static const char *const kPlaces[3] = {"top", "middle", "bottom"};
        return files[selected] == "No data." ? std::string("No data, ") + kPlaces[selected] : files[selected];
    }

    std::string battleResult(std::vector<Text> &texts, bool fresh)
    {
        static std::string last;
        static int still = 0;
        if (fresh)
            last.clear(), still = 0;
        if (std::none_of(texts.begin(), texts.end(), [](const Text &t) { return t.text == "NEXT EXP"; }))
        {
            last.clear(), still = 0;
            return {};
        }
        static const std::pair<const char *, const char *> kRows[] = {{"LV.", "Level"}, {"EXP", "EXP"}, {"NEXT EXP", "next EXP"}, {"WINS", "wins"}, {"LOSSES", "losses"}, {"DRAWS", "draws"}};
        std::string now;
        for (const auto &[drawn, said] : kRows)
            for (Text &t : texts)
                if (t.font == 1 && t.text == drawn)
                {
                    t.taken = true;
                    for (Text &v : texts)
                        if (v.font == 1 && near(v.y, t.y, 4.0f) && v.x > t.x && v.x - t.x < 150.0f && std::isdigit(static_cast<unsigned char>(v.text[0])))
                        {
                            v.taken = true;
                            now += (now.empty() ? "" : ", ") + std::string(said) + " " + v.text;
                        }
                }
        for (Text &t : texts) // the names round its chart, which has no numbers
            if (t.font == 0 && (t.text == "HP" || t.text == "STR" || t.text == "AGI" || t.text == "VIT"))
                t.taken = true;
        still = now == last ? still + 1 : 0;
        last = now;
        return now.empty() || still < 90 ? std::string() : now + ".";
    }

    std::string grades(const std::string &help)
    {
        static const std::string kStart = "Field Map: ";
        if (help.compare(0, kStart.size(), kStart) != 0)
            return {};
        std::string out, what, word;
        for (size_t i = kStart.size(); i <= help.size(); ++i)
        {
            if (i < help.size() && help[i] != ' ')
            {
                word += help[i];
                continue;
            }
            if (word.size() == 1 && !what.empty()) // the grade
                out += (out.empty() ? "" : " ") + what + ": " + word + ".", what.clear();
            else if (!word.empty())
                what += (what.empty() ? "" : " ") + word;
            word.clear();
        }
        return out;
    }

    std::vector<std::string> placeNames(const std::vector<std::pair<float, float>> &at, const std::vector<std::pair<float, float>> &among)
    {
        std::vector<std::string> names(at.size());
        if (at.empty())
            return names;
        const auto &first = among.empty() ? at[0] : among[0];
        float x0 = first.first, x1 = x0, z0 = first.second, z1 = z0;
        for (const auto &[x, z] : among.empty() ? at : among)
            x0 = std::min(x0, x), x1 = std::max(x1, x), z0 = std::min(z0, z), z1 = std::max(z1, z);
        const auto third = [](float v, float lo, float hi) { return hi - lo < 1.0f ? 1 : v < lo + (hi - lo) / 3 ? 0 : v > hi - (hi - lo) / 3 ? 2 : 1; };
        for (size_t i = 0; i < at.size(); ++i)
        {
            const int column = third(at[i].first, x0, x1), row = third(at[i].second, z0, z1); // z grows down the screen
            static const char *const kNames[3][3] = {{"north-west", "north", "north-east"}, {"west", "central", "east"}, {"south-west", "south", "south-east"}};
            names[i] = kNames[row][column];
        }
        // Two of one name: told apart by the way they lie from each other.
        std::map<std::string, std::vector<size_t>> same;
        for (size_t i = 0; i < names.size(); ++i)
            same[names[i]].push_back(i);
        for (auto &[name, list] : same)
        {
            if (list.size() < 2)
                continue;
            float dx = 0, dz = 0;
            for (size_t i : list)
                for (size_t j : list)
                    dx = std::max(dx, std::fabs(at[i].first - at[j].first)), dz = std::max(dz, std::fabs(at[i].second - at[j].second));
            const bool across = dx > dz;
            std::sort(list.begin(), list.end(), [&](size_t a, size_t b) { return across ? at[a].first < at[b].first : at[a].second < at[b].second; });
            for (size_t k = 0; k < list.size(); ++k)
                names[list[k]] = std::string(k == 0 ? (across ? "left " : "upper ") : k + 1 == list.size() ? (across ? "right " : "lower ") : "middle ") + name;
        }
        return names;
    }

    std::vector<std::string> placeNumbers(const std::vector<std::string> &names, const std::vector<std::pair<float, float>> &at, const std::vector<bool> &main)
    {
        std::vector<std::string> numbers(names.size());
        std::map<std::string, std::vector<size_t>> same;
        for (size_t i = 0; i < names.size(); ++i)
            same[names[i]].push_back(i);
        for (auto &[name, list] : same)
        {
            if (list.size() < 2)
                continue;
            // Counted the way their part of the map is: "middle west" between "left west" and "right west" from left to right, else downwards.
            const bool across = std::find(names.begin(), names.end(), "left " + name.substr(name.find(' ') + 1)) != names.end();
            std::sort(list.begin(), list.end(), [&](size_t a, size_t b) {
                return main[a] != main[b] ? main[b] : across ? at[a].first < at[b].first : at[a].second < at[b].second;
            });
            const auto ordinary = std::count_if(list.begin(), list.end(), [&](size_t i) { return !main[i]; });
            for (size_t k = 0; k < list.size(); ++k)
                if (main[list[k]] || ordinary > 1) // the only one beside a main one needs none
                    numbers[list[k]] = " " + std::to_string(k + 1);
        }
        return numbers;
    }

    float fromLine(float x, float z, float ax, float az, float bx, float bz)
    {
        const float dx = bx - ax, dz = bz - az, square = dx * dx + dz * dz;
        const float along = square > 0 ? std::clamp(((x - ax) * dx + (z - az) * dz) / square, 0.0f, 1.0f) : 0.0f;
        return std::hypot(ax + along * dx - x, az + along * dz - z);
    }

    namespace
    {
        // ---- the field map, from the game's state

        constexpr uint32_t kMap = 0x57EE18, kCursor = 0x583A18, kPanel = 0x5830F0;
        constexpr uint32_t kUnits = 0x5370B0, kUnitSize = 0xF0, kMaxUnits = 20;
        constexpr uint32_t kBases = 0x538374, kBaseSize = 0x4C, kMaxBases = 20;
        constexpr uint32_t kNodeSize = 0x68, kNoNode = 0xFFFFu;
        // What loses each chronicle (docs/GAME.md): 4 bytes each, how many conditions, then their kinds; the chronicle being played.
        constexpr uint32_t kLosses = 0x5A7BA0, kLossRows = 21, kBridgeLost = 2, kBridge = 0x29, kGame = 0x5324D0, kChronicle = 0x12CB0;
        constexpr uint32_t kFates = 0x126A8; // from kGame's address: 4 bytes for each unit, by the number in its record: how many went before it, and how (16 bits each: 0 rescued, 1 killed, 2 still there)
        constexpr uint32_t kMissions = 0x59B6B4, kMissionNames = 0x59D7D0, kMissionTexts = 0x4B2530;
        constexpr uint32_t kRoute = 0x537000; // the route being chosen
        constexpr uint32_t kRouteCount = 0x5370AC, kPointer = 0x536FF0;
        constexpr size_t kMaxRoute = 62; // points: the game stops at 63
        constexpr uint32_t kUnitMenu = 0x536EC8, kUnitMenuKind = 0x583F60;
        constexpr uint32_t kBase = 1000; // in one list with units: a stronghold's number is from here, a unit's place in the table under it

        struct Node
        {
            uint32_t address = 0;
            uint32_t kind() const { return u8(address + 2); } // 0 a point of a road, 1 a main stronghold, 2 a stronghold, 3 a fork
            bool oursAtFirst() const { return u8(address + 9) == 0; }
            float x() const { return f32(address + 0xC); }
            float z() const { return f32(address + 0x14); }
        };
        struct Unit
        {
            uint32_t address = 0;
            bool ours = false;
            bool rescue = false; // neither ours nor the enemy's: a soldier to be reached and saved, whom the enemy attacks (chronicle 8's Halteese)
            int state = 0; // 1 standing, 3 walking, 4 attacking a stronghold
            float x = 0, z = 0;
            uint32_t node = kNoNode, next = kNoNode, destination = kNoNode; // between node and next when it walks
            std::string name;     // "MEMORY", "enemy Infantry 2"
            std::string kind;     // not ours: the name without its number, "enemy Infantry"
            std::string number;   // "2", or none when there is only one of its kind
        };
        struct Base
        {
            uint32_t node = kNoNode;
            // main: a side's own from the start. One that was taken is a stronghold like the others: where the chronicle goes on (chronicle 9), there would be
            // two of ours, and it is lost with the first alone (the game's 0x2C8AA8). bridge: the chronicle is lost with it.
            bool ours = false, main = false, bridge = false;
            uint32_t level = 0, durability = 0, most = 0, inside = 0;
            float x = 0, z = 0;
            std::string place;  // "north-east"
            std::string number; // " 2", when another has the same place: "middle west 2"
            std::string mission; // what its battles are fought under, "POISON": "" for none
            std::vector<uint32_t> units;
        };
        struct Field
        {
            uint32_t nodes = 0, cursor = 0, panel = 0;
            uint32_t clock = 0; // frames time has run on this map (timeRuns()): 0 before the chronicle starts, and still under menus and messages
            std::map<uint32_t, Unit> units; // by place in the game's table
            std::vector<Base> bases;

            Node node(uint32_t id) const { return {nodes + id * kNodeSize}; }
            uint32_t id(uint32_t address) const
            {
                return address < nodes || address >= nodes + 1000 * kNodeSize ? kNoNode : (address - nodes) / kNodeSize;
            }
            std::vector<uint32_t> links(uint32_t id) const
            {
                std::vector<uint32_t> out;
                for (uint32_t k = 0; k < 8; ++k)
                    if (const uint32_t n = u16(node(id).address + 0x48 + k * 2); n != kNoNode && n < 1000)
                        out.push_back(n);
                return out;
            }
            const Base *at(uint32_t id) const
            {
                for (const Base &b : bases)
                    if (b.node == id)
                        return &b;
                return nullptr;
            }
        };

        // Whether a D-pad is held, or a left stick pushed.
        bool dpad() { return (guest::held() & 0x3C00u) != 0 || guest::stickPushed(); }

        std::string unitType(uint32_t model)
        {
            static const char *const kTypes[] = {"Cavalry", "Infantry", "Knight", "Bandit"};
            return model >= 0x3A && model <= 0x3D ? kTypes[model - 0x3A] : "unit";
        }

        // An army's name, by its number in a unit's record; its shield and colour on the map tell a sighted player.
        std::string armyName(uint32_t army)
        {
            static const char *const kArmies[] = {"Grandall", "Dalkia", "Halteese", "Maletta", "Bandit", "Rebel", "Arthias"};
            return army >= 1 && army <= 7 ? kArmies[army - 1] : "other";
        }

        // What a unit that isn't ours is called by, at a place of the table: "enemy Infantry", "Halteese Knight". One that is gone too: its place keeps
        // its record and its state, 7, and nobody else gets it. "" for ours and for a place never used.
        std::string kindOf(uint32_t unit)
        {
            const uint32_t record = u32(unit + 0x4C), type = u32(unit + 0xDC);
            const bool gone = u32(unit + 0x20) == 0;
            if (u32(unit + 0x48) != 0 || (gone && (u8(unit + 0x3A) != 7 || !guest::isPointer(record) || type < 0x3A || type > 0x3D)))
                return {};
            const bool rescue = guest::isPointer(record) && u8(record + 0x30) != 0;
            return (rescue ? armyName(u8(record + 0xA)) : std::string("enemy")) + " " + unitType(type);
        }

        // How a unit to be rescued ended, once it is gone: the game keeps it for each of them.
        bool rescued(const Unit &u)
        {
            const uint32_t game = u32(kGame), record = u32(u.address + 0x4C);
            return guest::isPointer(game) && guest::isPointer(record) && u16(game + kFates + u16(record + 4) * 4 + 2) == 0;
        }

        // On different sides: ours, the enemy's, and those to be rescued.
        bool opposed(const Unit &a, const Unit &b) { return a.ours != b.ours || a.rescue != b.rescue; }

        // A mission's name, as the panel has it (the game's 0x202708), by its number, the stronghold's level and its side: "" for none.
        std::string missionName(uint32_t number, uint32_t level, bool enemy)
        {
            if (number >= 105 || level < 1 || level > 5 || u32(kMissions + ((number * 5 + level - 1) * 2 + (enemy ? 1 : 0)) * 8) == 0)
                return {};
            const uint32_t texts = u32(kMissionTexts), name = u16(kMissionNames + number * 2), count = u32(texts + 4);
            if (!guest::isPointer(texts) || name == 0 || name > count || count > 0x4000)
                return {};
            std::string out;
            for (const char c : guest::text(texts + 8 + count * 4 + u32(texts + 4 + name * 4), 32))
                if (c != ' ' || (!out.empty() && out.back() != ' ')) // "PARALYSIS    GLUE"
                    out += c;
            return out;
        }

        // Whether losing the bridge's stronghold loses this chronicle ("Loss of the bridge stronghold."): only the fifth, on the USA disc.
        bool bridgeCounts()
        {
            const uint32_t game = u32(kGame), chronicle = guest::isPointer(game) ? u32(game + kChronicle) : kLossRows;
            if (chronicle >= kLossRows)
                return false;
            const uint32_t row = kLosses + chronicle * 4, count = u8(row);
            for (uint32_t k = 1; k <= count && k < 4; ++k)
                if (u8(row + k) == kBridgeLost)
                    return true;
            return false;
        }

        // The map's own counter (+0x78) is none of time: it only goes on while an enemy is neither attacking nor fighting, and is 0 again after each battle.
        // With every enemy left at our main stronghold it stayed 0, and nothing was said on the map any more (chronicle 9).
        uint32_t g_ran = 0;

        // Whether an attack is another than the one last seen at `then`: left alone for longer than 10 seconds of the map's time. Not when that time has begun anew.
        bool anotherAttack(uint32_t now, uint32_t then) { return now > then && now - then > 600; }

        bool readField(Field &f)
        {
            uint32_t map = 0;
            for (const uint32_t a : guest::tasks())
            {
                const uint32_t kind = u32(a + 0x4C);
                if (kind == kMap)
                    map = a;
                else if (kind == kCursor)
                    f.cursor = a;
                else if (kind == kPanel)
                    f.panel = a;
            }
            if (map == 0 || f.cursor == 0 || u32(map + 0x68) != kUnits || !guest::isPointer(u32(map + 0x5C)))
                return false;
            f.nodes = u32(map + 0x5C) + 0x1C;
            f.clock = g_ran != 0 ? g_ran : u32(map + 0x78) != 0 ? 1 : 0; // (the counter tells of a save state loaded under a menu)
            std::vector<std::pair<float, float>> where;
            std::vector<bool> mains;
            const bool bridge = bridgeCounts();
            for (uint32_t i = 0; i < kMaxBases; ++i)
            {
                const uint32_t b = kBases + i * kBaseSize;
                Base base;
                base.node = f.id(u32(b));
                if (!guest::isPointer(u32(b)) || base.node == kNoNode)
                    break;
                base.bridge = bridge && u16(f.node(base.node).address + 0x24) == kBridge;
                base.ours = u32(b + 0x30) == 0;
                base.main = f.node(base.node).kind() == 1 && base.ours == f.node(base.node).oursAtFirst();
                base.level = u32(b + 4), base.durability = u32(b + 8), base.most = u32(b + 0xC), base.inside = u32(b + 0x10);
                base.mission = missionName(u16(f.node(base.node).address + 0x2A), base.level, !base.ours);
                for (uint32_t k = 0; k < base.inside && k < 5; ++k)
                    base.units.push_back(u32(b + 0x14 + k * 4));
                base.x = f.node(base.node).x(), base.z = f.node(base.node).z();
                where.emplace_back(base.x, base.z);
                mains.push_back(f.node(base.node).kind() == 1);
                f.bases.push_back(base);
            }
            const std::vector<std::string> places = placeNames(where), numbers = placeNumbers(places, where, mains);
            for (size_t i = 0; i < f.bases.size(); ++i)
                f.bases[i].place = places[i], f.bases[i].number = numbers[i];
            // Units of one kind are told apart by a number (the user, 2026-12-26), from their order in the table: it stays whoever falls, and after a battle.
            std::string kinds[kMaxUnits];
            for (uint32_t i = 0; i < kMaxUnits; ++i)
                kinds[i] = kindOf(kUnits + i * kUnitSize);
            for (uint32_t i = 0; i < kMaxUnits; ++i)
            {
                Unit u;
                u.address = kUnits + i * kUnitSize;
                u.state = u8(u.address + 0x3A);
                if (u32(u.address + 0x20) == 0 || u.state >= 6)
                    continue;
                u.ours = u32(u.address + 0x48) != 0;
                u.x = f32(u.address), u.z = f32(u.address + 8);
                u.node = f.id(u32(u.address + 0x24));
                u.next = f.id(u32(u.address + 0x28));
                u.destination = f.id(u32(u.address + 0x2C));
                if (const uint32_t record = u32(u.address + 0x4C); !u.ours && guest::isPointer(record))
                {
                    u.rescue = u8(record + 0x30) != 0;
                }
                if (u.ours)
                    u.name = guest::text(0xC0F6E0u + u8(u.address + 0x36) * 0x6F0u, 16);
                else
                {
                    u.name = u.kind = kinds[i];
                    if (std::count(kinds, kinds + kMaxUnits, u.kind) > 1)
                        u.number = std::to_string(1 + std::count(kinds, kinds + i, u.kind)), u.name += " " + u.number;
                }
                if (u.name.empty())
                    u.name = "our " + unitType(u32(u.address + 0xDC));
                f.units[i] = u;
            }
            return true;
        }

        // The stronghold a unit is in, or null.
        const Base *inside(const Field &f, const Unit &u)
        {
            for (const Base &b : f.bases)
                if (std::find(b.units.begin(), b.units.end(), u.address) != b.units.end())
                    return &b;
            return nullptr;
        }

        // ---- in words

        uint32_t moving();
        uint32_t pointOf(const Field &f, const Unit &u);

        // "main", "bridge": those that a chronicle can be lost with; the others by their place.
        std::string which(const Base &b) { return b.main ? "main" : b.bridge ? "bridge" : b.place + b.number; }
        // "your west stronghold", "enemy west stronghold". Its level is told only where a shoulder button took the cursor to it (the user, 2027-01-02), in front:
        // "level 3 enemy west stronghold"; level 1, which isn't fortified, has none there. The map shows it over each stronghold, the enemy's too.
        std::string baseName(const Base &b, bool level = false)
        {
            const std::string fortified = level && b.level > 1 ? "level " + std::to_string(b.level) + " " : std::string();
            return (b.ours ? "your " + fortified : fortified + "enemy ") + which(b) + " stronghold";
        }
        std::string capital(std::string s)
        {
            if (!s.empty())
                s[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(s[0])));
            return s;
        }

        // A unit as the map calls it, and the name the panel gives: "MEMORY", "Enemy Knight 2, NOTUS", "Halteese Infantry 1, LERAJE". A soldier without a
        // name has the army's there, "HALTEESE", which is said already.
        std::string withSide(const Unit &u, const std::string &name)
        {
            if (u.ours)
                return name;
            if (!u.rescue)
                return capital(u.name) + ", " + name;
            const std::string army = armyName(u8(u32(u.address + 0x4C) + 0xA));
            const bool same = army.size() == name.size() && std::equal(army.begin(), army.end(), name.begin(), [](unsigned char a, unsigned char b) { return std::toupper(a) == std::toupper(b); });
            return same ? u.name : u.name + ", " + name;
        }

        // The panel of a unit whose type its name has just said: "Level 22, Knight. Health ..." without the "Knight".
        std::string withoutType(const Unit &u, std::string panel)
        {
            const std::string type = ", " + unitType(u32(u.address + 0xDC)) + ".";
            if (const size_t at = panel.find(type); !u.ours && at != std::string::npos)
                panel.erase(at, type.size() - 1);
            return panel;
        }

        // The panel of a stronghold without its level, "GRANDALL. Durability ..." for "Level 3, GRANDALL. Durability ...": the name has it, or it isn't told.
        std::string withoutLevel(const Base &b, std::string panel)
        {
            const std::string level = "Level " + std::to_string(b.level);
            if (panel.compare(0, level.size() + 2, level + ", ") == 0 || panel.compare(0, level.size() + 2, level + ". ") == 0)
                panel.erase(0, level.size() + 2);
            return panel;
        }

        // The way from one place to another, as the D-pad has it.
        std::string direction(float dx, float dz)
        {
            const float ax = std::fabs(dx), az = std::fabs(dz);
            const std::string across = dx > 0 ? "right" : "left", along = dz > 0 ? "down" : "up";
            return ax < 0.4f * az ? along : az < 0.4f * ax ? across : along + " and " + across;
        }

        // The strongholds the road that leaves `from` through `first` leads to, over its forks but not through a stronghold:
        // nearest first, with how far they are.
        std::vector<std::pair<float, const Base *>> roadTo(const Field &f, uint32_t from, uint32_t first)
        {
            const auto step = [&](uint32_t a, uint32_t b) { return std::hypot(f.node(a).x() - f.node(b).x(), f.node(a).z() - f.node(b).z()); };
            std::vector<std::pair<float, const Base *>> ends;
            std::map<uint32_t, float> best{{from, 0.0f}};
            std::vector<std::pair<float, uint32_t>> open{{step(from, first), first}};
            while (!open.empty() && best.size() < 1000)
            {
                const auto it = std::min_element(open.begin(), open.end());
                const auto [far, id] = *it;
                open.erase(it);
                if (best.count(id))
                    continue;
                best[id] = far;
                if (const Base *b = f.at(id))
                {
                    ends.emplace_back(far, b);
                    continue;
                }
                for (uint32_t n : f.links(id))
                    if (!best.count(n))
                        open.emplace_back(far + step(id, n), n);
            }
            return ends;
        }

        // "your east stronghold", "your north and enemy east strongholds": three at most, but for a route's.
        std::string baseNames(const std::vector<std::pair<float, const Base *>> &ends, size_t most = 3)
        {
            std::string out;
            const size_t count = std::min(ends.size(), most);
            for (size_t k = 0; k < count; ++k)
            {
                std::string name = baseName(*ends[k].second);
                if (count > 1)
                    name.resize(name.size() - std::string(" stronghold").size());
                out += (k == 0 ? "" : k + 1 == count ? " and " : ", ") + name;
            }
            return count > 1 ? out + " strongholds" : out;
        }

        // Where a road heads: from a point of it, a few points on.
        std::string heading(const Field &f, uint32_t from, uint32_t first)
        {
            uint32_t was = from, id = first;
            for (int k = 0; k < 3 && f.links(id).size() == 2 && f.at(id) == nullptr; ++k)
            {
                const std::vector<uint32_t> next = f.links(id);
                const uint32_t on = next[0] == was ? next[1] : next[0];
                was = id, id = on;
            }
            return direction(f.node(id).x() - f.node(from).x(), f.node(id).z() - f.node(from).z());
        }

        // On a map without strongholds (chronicle 20) a place is told by the part of the roads it is in, and by what the road does there.
        std::string partOf(const Field &f, uint32_t node)
        {
            const uint32_t points = u32(f.nodes - 0x1C);
            std::vector<std::pair<float, float>> all;
            for (uint32_t k = 0; k < points && k < 1000; ++k)
                all.emplace_back(f.node(k).x(), f.node(k).z());
            return placeNames({{f.node(node).x(), f.node(node).z()}}, all)[0];
        }

        // "the south end of the road", "a fork in the center": "" where it only goes on.
        std::string landmark(const Field &f, uint32_t node)
        {
            const size_t ways = f.links(node).size();
            const std::string part = partOf(f, node), in = part == "central" ? "in the center" : "in the " + part;
            if (ways == 1)
                return part == "central" ? "an end of the road " + in : "the " + part + " end of the road";
            return ways > 2 ? "a fork " + in : std::string();
        }

        // There, what the road that leaves `from` through `first` comes to: the units on the first point of it where any stand, else the next fork or end.
        std::string nextOn(const Field &f, uint32_t from, uint32_t first)
        {
            const uint32_t mover = moving();
            for (uint32_t was = from, id = first, k = 0; k < 1000; ++k)
            {
                std::vector<std::string> units;
                for (const auto &[i, u] : f.units)
                    if (i != mover && pointOf(f, u) == id)
                        units.push_back(u.name);
                std::string names;
                for (size_t n = 0; n < units.size(); ++n)
                    names += (n == 0 ? "" : n + 1 == units.size() ? " and " : ", ") + units[n];
                if (!names.empty())
                    return names;
                const std::vector<uint32_t> next = f.links(id);
                if (next.size() != 2)
                    return landmark(f, id);
                const uint32_t on = next[0] == was ? next[1] : next[0];
                was = id, id = on;
            }
            return {};
        }

        // "Up to enemy main stronghold, down to your main stronghold."
        std::string roadsFrom(const Field &f, uint32_t id)
        {
            std::string out;
            if (f.bases.empty())
            {
                for (uint32_t n : f.links(id))
                    if (const std::string to = nextOn(f, id, n); !to.empty())
                        out += (out.empty() ? "" : ", ") + heading(f, id, n) + " to " + to;
                return out.empty() ? out : capital(out) + ".";
            }
            for (uint32_t n : f.links(id))
                if (const auto ends = roadTo(f, id, n); !ends.empty())
                    out += (out.empty() ? "" : ", ") + heading(f, id, n) + " to " + baseNames(ends);
            return out.empty() ? out : capital(out) + ".";
        }

        std::string wherePoint(const Field &f, uint32_t node)
        {
            if (const Base *b = f.at(node))
                return "At " + baseName(*b) + ".";
            if (f.bases.empty() && node < u32(f.nodes - 0x1C))
            {
                const std::string mark = landmark(f, node), part = partOf(f, node);
                return mark.empty() ? "In the " + (part == "central" ? std::string("center") : part) + "." : "At " + mark + ".";
            }
            // The nearest stronghold, and those the other ways lead to.
            std::vector<std::vector<std::pair<float, const Base *>>> ways;
            for (uint32_t n : f.links(node))
                if (auto ends = roadTo(f, node, n); !ends.empty())
                    ways.push_back(ends);
            if (ways.empty())
                return {};
            std::sort(ways.begin(), ways.end());
            const auto [nearFar, nearest] = ways[0][0];
            std::vector<std::pair<float, const Base *>> others;
            for (size_t k = 1; k < ways.size(); ++k)
                for (const auto &end : ways[k])
                    if (end.second != nearest && std::none_of(others.begin(), others.end(), [&](const auto &o) { return o.second == end.second; }))
                        others.push_back(end);
            std::sort(others.begin(), others.end());
            if (others.empty())
                return "Near " + baseName(*nearest) + ".";
            if (others.size() == 1 && nearFar >= 0.4f * (nearFar + others[0].first))
                return "Halfway between " + baseName(*nearest) + " and " + baseName(*others[0].second) + ".";
            return "Near " + baseName(*nearest) + ", on the road to " + baseNames(others) + ".";
        }

        constexpr uint32_t kStrongholds = 0x14; // at a unit's +0x34, whom it faces: from here on a stronghold's number, under it a unit's place in the table

        // Whether the game has it that a faces b, both by their addresses: +0x34 is the other's place in the table.
        bool faces(uint32_t a, uint32_t b) { return u16(a + 0x34) == (b - kUnits) / kUnitSize; }

        // The stronghold of the other side it is attacking, or null, by the game's own word for it (docs/GAME.md, "Who faces whom"): in a crowd some stand
        // 6 away (chronicle 9). Without one, by its place: a step away from it (4.2 seen). A unit of the other side just as near is what it faces, unless the stronghold is closer still.
        const Base *attacked(const Field &f, const Unit &u)
        {
            if (u.state != 4 || u.rescue)
                return nullptr;
            for (const Base &b : f.bases)
                if (b.ours != u.ours && u16(u.address + 0x34) == kStrongholds + u16(f.node(b.node).address + 0x24))
                    return &b;
            // Attacked as it besieges one, it turns to the attacker, from the same place and still in state 4 (chronicle 18).
            for (const auto &[i, e] : f.units)
                if (opposed(e, u) && e.state == 4 && faces(u.address, e.address) && std::hypot(e.x - u.x, e.z - u.z) < 5.0f)
                    return nullptr;
            const bool met = std::any_of(f.units.begin(), f.units.end(), [&](const auto &e) {
                return opposed(e.second, u) && e.second.state == 4 && std::hypot(e.second.x - u.x, e.second.z - u.z) < 5.0f;
            });
            for (const Base &b : f.bases)
                if (b.ours != u.ours && std::hypot(b.x - u.x, b.z - u.z) < (met ? 4.0f : 5.0f))
                    return &b;
            return nullptr;
        }

        // The unit of another side it has met on the road, or null. Of ours, one to be rescued comes before the enemies round it, which it meets next.
        const Unit *facing(const Field &f, const Unit &u)
        {
            if (u.state != 4 || attacked(f, u) != nullptr)
                return nullptr;
            // Who faces whom the game says itself: it fights the one the unit itself faces first, then the others in the table's order (chronicle 18).
            // By how near they stand, one that faces somebody else could be named.
            const auto rank = [&](const Unit &e) { return ((u.ours ? e.rescue : e.ours) ? 2 : 0) + (faces(u.address, e.address) ? 1 : 0); };
            const Unit *met = nullptr;
            for (const bool told : {true, false})
            {
                for (const auto &[i, e] : f.units)
                    if (opposed(e, u) && e.state == 4 && std::hypot(e.x - u.x, e.z - u.z) < 5.0f && (!told || faces(e.address, u.address) || faces(u.address, e.address)) &&
                        (met == nullptr || rank(e) > rank(*met)))
                        met = &e;
                if (met != nullptr)
                    break;
            }
            return met;
        }

        // What a unit is at: "" when it only stands or walks somewhere.
        std::string doingWhat(const Field &f, const Unit &u)
        {
            if (const Base *b = inside(f, u))
                return "In " + baseName(*b) + ".";
            if (const Base *b = attacked(f, u))
                return "Attacking " + baseName(*b) + ".";
            if (u.ours && u.state == 3 && u.destination != kNoNode)
                if (const Base *b = f.at(u.destination))
                    return "On the way to " + baseName(*b) + ".";
            const Unit *e = facing(f, u);
            return e != nullptr ? "Facing " + e->name + "." : std::string();
        }

        std::string whereIs(const Field &f, const Unit &u)
        {
            const std::string what = doingWhat(f, u);
            if (!what.empty() && what.compare(0, 7, "Facing ") != 0) // the others name the place
                return what;
            const std::string where = u.node == kNoNode ? std::string() : wherePoint(f, u.node);
            return what + (what.empty() || where.empty() ? "" : " ") + where;
        }

        // "Health 424/500.", as the panel has it, whatever it shows now (docs/GAME.md, "A unit's health"). "" when it can't be told.
        std::string healthOf(const Unit &u)
        {
            // How each of the game's 13 jobs grows: 99 rows of 12 bytes, the EXP it takes (32 bits), then the health (16).
            constexpr uint32_t kGrowth[13] = {0x538D78, 0x539220, 0x5396C8, 0x539B70, 0x53A018, 0x53A4C0, 0x53A968, 0x53AE10, 0x53B760, 0x53C0B0, 0x53BC08, 0x53B2B8, 0x53C558};
            constexpr uint32_t kLevels = 99, kRow = 12;
            const uint32_t game = u32(kGame), record = u32(u.address + 0x4C);
            if (!guest::isPointer(game) || (!u.ours && !guest::isPointer(record)))
                return {};
            const uint32_t place = u8(u.address + 0x36);
            const uint32_t job = u.ours ? u8(game + place * 0x6F0u + 0x6BB) : u8(record + 0xB);
            if (job >= 13)
                return {};
            uint32_t level = u.ours ? 1 : std::clamp<uint32_t>(u8(record + 0x1E), 1, kLevels);
            if (u.ours)
                for (const uint32_t exp = u32(game + 0x12360 + place * 20); level < kLevels && u32(kGrowth[job] + level * kRow) <= exp;)
                    ++level;
            float most = u16(kGrowth[job] + (level - 1) * kRow + 4);
            if (!u.ours)
                most *= static_cast<float>(u16(record + 0x22)) * 0.01f;
            const float now = u.ours ? f32(game + 0x131B0 + place * 0x18) : f32(game + 0x135A0 + u16(u.address + 0x38) * 8u);
            if (most < 1.0f)
                return {};
            return "Health " + std::to_string(static_cast<int>(now)) + "/" + std::to_string(static_cast<int>(most)) + ".";
        }

        std::string insideOf(const Base &b)
        {
            return b.inside == 0 ? "Empty." : b.inside == 1 ? "1 unit inside." : std::to_string(b.inside) + " units inside.";
        }

        // level: behind a name that tells it when it is fortified: "Level 1" when it isn't.
        std::string stateOf(const Base &b, bool level = false)
        {
            return (b.mission.empty() ? std::string() : b.mission + ". ") + (level && b.level < 2 ? "Level " + std::to_string(b.level) + ". " : std::string()) + "Durability " + std::to_string(b.durability) + "/" + std::to_string(b.most) +
                   ". " + insideOf(b);
        }

        // Units out on the roads within a step of a place.
        std::string unitsNear(const Field &f, float x, float z, float within, uint32_t but)
        {
            std::string out;
            for (const auto &[i, u] : f.units)
                if (i != but && std::hypot(u.x - x, u.z - z) <= within && inside(f, u) == nullptr)
                    out += (out.empty() ? "" : ", ") + u.name;
            return out.empty() ? out : capital(out) + " here.";
        }

        // The nearest stronghold or unit in each of the four directions, but for what the cursor is on: `but`, units by their place in the
        // table, strongholds from kBase on.
        std::string around(const Field &f, float x, float z, const std::vector<uint32_t> &but = {})
        {
            const auto there = [&](size_t what) { return std::find(but.begin(), but.end(), what) != but.end(); };
            struct Found
            {
                float far = 1e9f;
                std::string name;
            } found[4];
            static const char *const kWays[4] = {"Up", "Right", "Down", "Left"};
            const auto look = [&](float tx, float tz, const std::string &name) {
                const float dx = tx - x, dz = tz - z, far = std::hypot(dx, dz);
                Found &way = found[std::fabs(dz) >= std::fabs(dx) ? (dz < 0 ? 0 : 2) : (dx > 0 ? 1 : 3)];
                if (far < way.far)
                    way = {far, name};
            };
            for (size_t k = 0; k < f.bases.size(); ++k)
                if (!there(kBase + k))
                    look(f.bases[k].x, f.bases[k].z, baseName(f.bases[k]));
            for (const auto &[i, u] : f.units)
                if (f.at(u.node) == nullptr && !there(i))
                    look(u.x, u.z, u.name);
            std::string out;
            for (int k = 0; k < 4; ++k)
                if (!found[k].name.empty())
                    out += (out.empty() ? "" : " ") + std::string(kWays[k]) + ": " + found[k].name + ".";
            return out;
        }

        // The soldiers to be rescued, each kind with its places, in the strongholds' words: "Halteese Knight: 1 south-west, 2 west. Halteese Cavalry: north."
        std::string toRescue(const Field &f)
        {
            std::vector<std::pair<float, float>> bases, at;
            std::vector<std::string> names, numbers;
            for (const Base &b : f.bases)
                bases.emplace_back(b.x, b.z);
            for (const auto &[i, u] : f.units)
                if (u.rescue)
                    at.emplace_back(u.x, u.z), names.push_back(u.kind), numbers.push_back(u.number);
            const std::vector<std::string> places = placeNames(at, bases);
            std::string out;
            for (size_t i = 0; i < names.size(); ++i)
            {
                if (std::find(names.begin(), names.begin() + static_cast<std::ptrdiff_t>(i), names[i]) != names.begin() + static_cast<std::ptrdiff_t>(i))
                    continue; // told with the first of its kind
                std::string list;
                for (size_t k = i; k < names.size(); ++k)
                    if (names[k] == names[i])
                        list += (list.empty() ? "" : ", ") + numbers[k] + (numbers[k].empty() ? "" : " ") + places[k];
                out += " " + names[i] + ": " + list + ".";
            }
            return out;
        }

        // The strongholds of the map, ours first, when it opens: what the small map in the corner shows; and the soldiers to be rescued, who stand on the map itself (the user, 2026-12-26).
        std::string overview(const Field &f)
        {
            if (f.bases.empty())
                return "No strongholds." + toRescue(f);
            std::string out;
            for (bool ours : {true, false})
            {
                std::string list, main;
                for (const Base &b : f.bases)
                    if (b.ours == ours && (b.main || b.bridge))
                    {
                        const std::string one = which(b) + " in " + (b.place == "central" ? "center" : b.place); // "main in south"
                        main = main.empty() ? one : b.main ? one + ", " + main : main + ", " + one;
                    }
                    else if (b.ours == ours)
                        list += (list.empty() ? "" : ", ") + which(b);
                if (!main.empty())
                    list = main + (list.empty() ? "" : ", ") + list;
                if (!list.empty())
                    out += (out.empty() ? "" : " ") + std::string(ours ? "Your strongholds: " : "Enemy strongholds: ") + list + ".";
                if (ours) // before the enemy's long list: they are attacked at once
                    out += toRescue(f);
            }
            return out;
        }

        // ---- an enemy unit that comes close

        // Whose side it is on: ours, with anyone we have to save, or the enemy's.
        bool friendly(const Unit &u) { return u.ours || u.rescue; }

        // How far along the roads the places around a unit are, up to `most`. Not past a stronghold of the other side (one of ours, for an enemy):
        // it has to be taken first.
        std::map<uint32_t, float> reach(const Field &f, const Unit &u, float most)
        {
            std::map<uint32_t, float> best;
            std::vector<std::pair<float, uint32_t>> open;
            for (const uint32_t n : {u.node, u.next})
                if (n != kNoNode)
                    open.emplace_back(std::hypot(f.node(n).x() - u.x, f.node(n).z() - u.z), n);
            while (!open.empty() && best.size() < 1000)
            {
                const auto it = std::min_element(open.begin(), open.end());
                const auto [far, id] = *it;
                open.erase(it);
                if (far > most || !best.emplace(id, far).second)
                    continue;
                if (const Base *b = f.at(id); b != nullptr && b->ours != friendly(u))
                    continue;
                for (const uint32_t n : f.links(id))
                    if (!best.count(n))
                        open.emplace_back(far + std::hypot(f.node(n).x() - f.node(id).x(), f.node(n).z() - f.node(id).z()), n);
            }
            return best;
        }

        // A place on the map: a point of a road, or between two of them.
        struct Place
        {
            float x = 0, z = 0;
            uint32_t node = kNoNode, next = kNoNode;
        };

        // How far a unit has to go to a place, by its reach(): never less than the straight line. 1e9 when that doesn't get there.
        float wayTo(const Field &f, const std::map<uint32_t, float> &roads, const Unit &u, const Place &to)
        {
            float far = 1e9f;
            const float straight = std::hypot(to.x - u.x, to.z - u.z);
            for (const uint32_t n : {to.node, to.next})
                if (const auto at = roads.find(n); at != roads.end())
                    far = std::min(far, at->second + std::hypot(f.node(n).x() - to.x, f.node(n).z() - to.z));
            if (far > 1e8f)
                return far;
            if ((to.node == u.node && to.next == u.next) || (to.node == u.next && to.next == u.node))
                far = straight; // on the same stretch
            return std::max(far, straight);
        }

        // What a sighted player sees coming on the map, and is said once for each enemy and what it comes close to, until it is
        // well away again: "Enemy Infantry close to your north stronghold. Distance 14.". Units walk 1 to 2.5 a second in the
        // map's measure, and attack from about 4. Only an enemy that moves, and not where it goes, which the map doesn't show.
        constexpr float kClose = 15.0f, kAway = 20.0f;

        void warn(const Field &f, std::vector<Say> &say)
        {
            struct Enemy
            {
                float x = 0, z = 0;
                uint32_t moved = 0;         // the clock when it last did
                std::set<uint32_t> warned;  // of ours: a unit's place in the table, or kBase + a stronghold's
            };
            static std::map<uint32_t, Enemy> enemies;
            static uint32_t nodes = 0, clock = 0;
            if (nodes != f.nodes || f.clock < clock)
                enemies.clear();
            else if (f.clock < clock + 6) // ten times a second; not at all while time stands still
                return;
            nodes = f.nodes, clock = f.clock;
            for (const auto &[i, u] : f.units)
            {
                if (u.ours || u.rescue)
                    continue;
                const bool first = enemies.count(i) == 0;
                Enemy &e = enemies[i];
                if (!first && std::hypot(e.x - u.x, e.z - u.z) > 0.01f)
                    e.moved = f.clock;
                e.x = u.x, e.z = u.z;
                if (inside(f, u) != nullptr)
                {
                    if (e.moved == 0 || f.clock - e.moved > 60) // it stays: not one that rides through on its way (chronicle 12: each was told twice)
                        e.warned.clear();
                    continue;
                }
                const std::map<uint32_t, float> roads = reach(f, u, kAway);
                struct Near
                {
                    float far;
                    uint32_t what;
                    float x, z;
                    std::string name;
                    bool operator<(const Near &o) const { return far < o.far; }
                };
                std::vector<Near> near;
                for (size_t k = 0; k < f.bases.size(); ++k)
                    if (const auto at = roads.find(f.bases[k].node); f.bases[k].ours && at != roads.end())
                        near.push_back({at->second, kBase + static_cast<uint32_t>(k), f.bases[k].x, f.bases[k].z, baseName(f.bases[k])});
                for (const auto &[k, o] : f.units)
                {
                    if (!o.ours || inside(f, o) != nullptr)
                        continue;
                    if (const float far = wayTo(f, roads, u, {o.x, o.z, o.node, o.next}); far <= kAway)
                        near.push_back({far, k, o.x, o.z, o.name});
                }
                std::sort(near.begin(), near.end());
                for (auto it = e.warned.begin(); it != e.warned.end();)
                    it = std::any_of(near.begin(), near.end(), [&](const Near &n) { return n.what == *it; }) ? std::next(it) : e.warned.erase(it);
                if (u.state == 4) // it has met somebody, or attacks: said already, by the one it is done to
                {
                    const Unit *met = facing(f, u);
                    const Base *hit = attacked(f, u);
                    for (const Near &n : near)
                        if (n.what >= kBase ? hit == &f.bases[n.what - kBase] : met != nullptr && f.units.at(n.what).address == met->address)
                            e.warned.insert(n.what);
                    continue;
                }
                if (e.moved == 0 || f.clock - e.moved > 60)
                    continue;
                std::string names;
                float nearest = 0;
                for (const Near &n : near)
                {
                    if (n.far > kClose || e.warned.count(n.what))
                        continue;
                    // Units that walk together, or stand at a stronghold, are one place.
                    const bool together = n.what < kBase && std::any_of(near.begin(), near.end(), [&](const Near &o) {
                        return e.warned.count(o.what) && std::hypot(o.x - n.x, o.z - n.z) < 5.0f;
                    });
                    e.warned.insert(n.what);
                    if (together)
                        continue;
                    if (names.empty())
                        nearest = n.far;
                    names += (names.empty() ? "" : " and ") + n.name;
                }
                if (!names.empty())
                    say.push_back({capital(u.name) + " close to " + names + ". Distance " + std::to_string(std::lround(nearest)) + ".", false, true});
            }
            for (auto it = enemies.begin(); it != enemies.end();)
                it = f.units.count(it->first) ? std::next(it) : enemies.erase(it);
        }

        // ---- MOVE: the cursor put on a unit or a stronghold

        // The unit a destination is being chosen for, by place in the table: the Unit Menu, still there, holds it.
        uint32_t moving()
        {
            const uint32_t menu = u32(kUnitMenu);
            return guest::isPointer(menu) && u32(menu + 0x4C) == kUnitMenuKind ? u32(menu + 0xB0) : kNoNode;
        }

        struct Target
        {
            float far = 0;
            uint32_t what = 0, node = kNoNode;       // a unit by its place in the table, or kBase + a stronghold's; the point of the road it is at
            std::vector<uint32_t> route;             // the points from the start to it, both ends included
            float along = 0;                         // how long the route is, in the map's own measure (a map is some 45 by 65)
            bool operator<(const Target &o) const { return far != o.far ? far < o.far : what > o.what; } // a stronghold before the units in it
        };

        // The point of the road a unit is at; between two of them, the one it is drawn closer to.
        uint32_t pointOf(const Field &f, const Unit &u)
        {
            const auto off = [&](uint32_t n) { return std::hypot(f.node(n).x() - u.x, f.node(n).z() - u.z); };
            return u.node != kNoNode && u.next != kNoNode && off(u.next) < off(u.node) ? u.next : u.node;
        }

        // A place no further than this from the line between two linked points is on the road; and what stands so near the cursor is what it is on.
        constexpr float kRoadSide = 1.5f;

        // The shortest ways along the roads from a point to every other: how far, and the point before. They go round the enemy's
        // strongholds, which no unit can pass until they fall: through one, at kThrough more, only when there is no other way.
        constexpr float kThrough = 10000.0f;
        using Ways = std::map<uint32_t, std::pair<float, uint32_t>>;
        Ways waysFrom(const Field &f, uint32_t start)
        {
            const auto step = [&](uint32_t a, uint32_t b) { return std::hypot(f.node(a).x() - f.node(b).x(), f.node(a).z() - f.node(b).z()); };
            Ways best;
            std::vector<std::pair<float, std::pair<uint32_t, uint32_t>>> open{{0.0f, {start, kNoNode}}};
            while (!open.empty() && best.size() < 1000)
            {
                const auto it = std::min_element(open.begin(), open.end());
                const auto [far, at] = *it;
                open.erase(it);
                if (!best.emplace(at.first, std::make_pair(far, at.second)).second)
                    continue;
                const Base *b = f.at(at.first);
                const float past = at.first != start && b != nullptr && !b->ours ? kThrough : 0.0f;
                for (uint32_t n : f.links(at.first))
                    if (!best.count(n))
                        open.push_back({far + past + step(at.first, n), {n, at.first}});
            }
            return best;
        }

        // The points of the way to one of them, both ends included.
        std::vector<uint32_t> routeTo(const Ways &ways, uint32_t node)
        {
            std::vector<uint32_t> out;
            for (uint32_t n = node; n != kNoNode; n = ways.at(n).second)
                out.push_back(n);
            std::reverse(out.begin(), out.end());
            return out;
        }

        // For a place too far for one move (the game stops a route at kMaxRoute): the stronghold to go to first, on the shortest way there in moves
        // the game allows, from stronghold to stronghold. The enemy's only when there is no way by ours alone, and never one behind another of theirs,
        // which has to fall first. None: nullptr.
        const Base *firstStop(const Field &f, uint32_t start, uint32_t node)
        {
            constexpr float kMove = 10.0f; // one move more is worth so much of a way round
            struct Stop
            {
                float far;
                uint32_t node, first; // the point, and the first stop on the way to it
                bool operator<(const Stop &o) const { return far != o.far ? far < o.far : node < o.node; }
            };
            std::vector<Stop> open{{0.0f, start, kNoNode}};
            std::set<uint32_t> done;
            while (!open.empty())
            {
                const auto it = std::min_element(open.begin(), open.end());
                const Stop at = *it;
                open.erase(it);
                if (at.node == node)
                    return f.at(at.first);
                if (!done.insert(at.node).second)
                    continue;
                const Ways ways = waysFrom(f, at.node);
                const auto leg = [&](uint32_t to, float more) {
                    const auto found = ways.find(to);
                    if (!done.count(to) && found != ways.end() && found->second.first < kThrough && routeTo(ways, to).size() <= kMaxRoute)
                        open.push_back({at.far + found->second.first + more + kMove, to, at.first == kNoNode ? to : at.first});
                };
                for (const Base &b : f.bases)
                    if (b.node != node)
                        leg(b.node, b.ours ? 0.0f : kThrough);
                leg(node, 0.0f);
            }
            return nullptr;
        }

        // The roads' corner, west and south, from which coordinates are counted.
        std::pair<float, float> corner(const Field &f)
        {
            const uint32_t points = std::min(u32(f.nodes - 0x1C), 1000u);
            float west = f.node(0).x(), south = f.node(0).z();
            for (uint32_t k = 1; k < points; ++k)
                west = std::min(west, f.node(k).x()), south = std::max(south, f.node(k).z());
            return {west, south};
        }

        // A point of the road to stop at on a route too long for one move, "the fork at 18, 63" (the user, 2026-12-30): the last fork one move gets to, easy
        // to find, or the last point of all when that saves a move. Its place in the route; 0, where the route starts, when a stronghold of the enemy's has to fall on the way, or when it leaves no less
        // of the way than `stop`, the stronghold of ours to go to.
        size_t stopOnRoad(const Field &f, const std::vector<uint32_t> &route, const Base *stop)
        {
            const size_t end = route.size() - 1, step = kMaxRoute - 1; // so many points on in one move
            if (end <= step || (stop != nullptr && !stop->ours))
                return 0;
            for (size_t k = 1; k < end; ++k)
                if (const Base *b = f.at(route[k]); b != nullptr && !b->ours)
                    return 0;
            const auto moves = [&](size_t from) { return (end - from + step - 1) / step; };
            size_t at = step;
            for (size_t k = step; k > 0 && moves(k) == moves(step); --k)
                if (f.links(route[k]).size() > 2 && f.at(route[k]) == nullptr)
                {
                    at = k;
                    break;
                }
            if (f.at(route[at]) != nullptr) // one of ours: named as such
                return 0;
            float left = 0;
            for (size_t k = at; k < end; ++k)
                left += std::hypot(f.node(route[k]).x() - f.node(route[k + 1]).x(), f.node(route[k]).z() - f.node(route[k + 1]).z());
            if (stop != nullptr)
            {
                const Ways ways = waysFrom(f, stop->node);
                if (const auto rest = ways.find(route[end]); rest != ways.end() && rest->second.first <= left)
                    return 0;
            }
            return at;
        }

        // "fork at 18, 63"
        std::string roadPoint(const Field &f, uint32_t node)
        {
            const auto [west, south] = corner(f);
            return (f.links(node).size() > 2 ? "fork at " : "road at ") + coordinates(west, south, f.node(node).x(), f.node(node).z());
        }

        // The units and strongholds of a side that a road leads to, nearest along the roads first; soldiers to be rescued are on ours. Units seen out on the
        // map: an enemy inside a stronghold is only part of its count there. Time stands still in MOVE, so the order does too.
        // Those too far for one move (a longer route than kMaxRoute) are among them.
        std::vector<Target> targets(const Field &f, uint32_t start, bool ours)
        {
            const Ways best = waysFrom(f, start);
            std::vector<Target> out;
            const auto add = [&](uint32_t what, uint32_t node) {
                const auto found = best.find(node);
                if (found == best.end())
                    return;
                Target t{found->second.first, what, node, routeTo(best, node)};
                for (size_t k = 1; k < t.route.size(); ++k)
                    t.along += std::hypot(f.node(t.route[k]).x() - f.node(t.route[k - 1]).x(), f.node(t.route[k]).z() - f.node(t.route[k - 1]).z());
                out.push_back(t);
            };
            for (size_t k = 0; k < f.bases.size(); ++k)
                if (f.bases[k].ours == ours && f.bases[k].node != start)
                    add(kBase + static_cast<uint32_t>(k), f.bases[k].node);
            const uint32_t mover = moving();
            for (const auto &[i, u] : f.units)
            {
                if ((u.ours || u.rescue) != ours || i == mover)
                    continue;
                if (!u.ours && inside(f, u) != nullptr)
                    continue;
                const uint32_t node = pointOf(f, u);
                if (!u.ours || node != start)
                    add(i, node);
            }
            std::sort(out.begin(), out.end());
            return out;
        }

        // Puts the cursor at the end of a route, as it would be had the player steered it there: the game keeps the points it
        // came over, and they are the way the unit will go. Its pointer and the map's are centred, as when MOVE begins.
        void layRoute(const Field &f, const std::vector<uint32_t> &route)
        {
            if (route.empty())
                return;
            const Node end = f.node(route.back());
            for (size_t k = 0; k < route.size(); ++k)
                guest::write(kRoute + 0x2C + static_cast<uint32_t>(k) * 2, static_cast<uint16_t>(route[k]));
            guest::write(kRoute + 0x2C + static_cast<uint32_t>(route.size()) * 2, static_cast<uint16_t>(0xFFFF));
            guest::write(kRouteCount, static_cast<uint16_t>(route.size()));
            guest::write(kRoute + 0x20, route.back());
            guest::write(kRoute + 0x24, 0xFFFFFFFFu); // not on its way to a next point
            guest::write(kRoute + 0x28, 0.0f);
            guest::write(kRoute, end.x());
            guest::write(kRoute + 4, f32(end.address + 0x10));
            guest::write(kRoute + 8, end.z());
            constexpr float kCentreX = 320.0f, kCentreY = 224.0f;
            guest::write(kPointer, kCentreX);
            guest::write(kPointer + 4, kCentreY);
            guest::write(f.cursor + 0x9C, kCentreX); // the pointer a frame ago: it hasn't moved, so the map doesn't scroll
            guest::write(f.cursor + 0xA0, kCentreY);
            // What the map is centred on: the cursor's copy, and the camera it is taken from in every frame.
            const uint32_t cameras = u32(0x516A20), which = u32(f.cursor + 0x88);
            const uint32_t camera = guest::isPointer(cameras) && which < 8 ? u32(cameras + 0xF8 + which * 4) : 0;
            for (const uint32_t at : {f.cursor + 0x60, guest::isPointer(camera) ? camera + 0x50 : f.cursor + 0x60})
            {
                guest::write(at, end.x());
                guest::write(at + 8, end.z());
            }
        }

        // The enemy strongholds a route goes through on its way: the unit has to take them first, so all of them (chronicle 11 has four in a row).
        std::string through(const Field &f, const std::vector<uint32_t> &route)
        {
            std::vector<std::pair<float, const Base *>> on;
            for (size_t k = 1; k + 1 < route.size(); ++k)
                if (const Base *b = f.at(route[k]); b != nullptr && !b->ours)
                    on.emplace_back(static_cast<float>(k), b);
            return on.empty() ? std::string() : " Through " + baseNames(on, on.size()) + ".";
        }
    }

    bool ours(const std::string &name)
    {
        if (guest::usaDisc())
            for (uint32_t i = 0; i < 42; ++i)
                if (u32(0xC221C0u + i * 0x18u) < 20 && guest::text(0xC0F6E0u + i * 0x6F0u, 16) == name)
                    return true;
        return false;
    }

    std::string startingPlace(const Page &page, const std::string &name)
    {
        Field f;
        if (!page.places || name.empty() || !guest::usaDisc() || !readField(f))
            return {};
        // The place each member has been given: in the roster, 0 for "1"; 0xFF for who isn't in the sortie.
        uint32_t place = 0xFF;
        for (uint32_t i = 0; i < 42 && place == 0xFF; ++i)
            if (guest::text(0xC0F6E0u + i * 0x6F0u, 16) == name)
                place = u32(0xC221C0u + i * 0x18u);
        // The map's data: how many points its roads have, how many starting places; after the points, 22 bytes for each place:
        // an id, the point it is at, its number from 0.
        constexpr uint32_t kHeader = 0x1C, kPlaceSize = 0x16;
        const uint32_t data = f.nodes - kHeader, points = u32(data), places = u32(data + 4);
        if (place >= places || points > 1000)
            return {};
        const uint32_t record = f.nodes + points * kNodeSize + place * kPlaceSize, point = u16(record + 2);
        const std::string number = std::to_string(place + 1);
        if (u16(record + 4) != place || point >= points)
            return number;
        std::string where = wherePoint(f, point);
        if (!where.empty())
            where[0] = static_cast<char>(std::tolower(static_cast<unsigned char>(where[0])));
        return number + (where.empty() ? "" : ", " + where);
    }

    namespace
    {
        bool g_arrived = false;
        std::vector<uint32_t> g_stop; // in MOVE, the route to the stop suggested for what is too far, or none
        bool g_toStop = false;        // goToStop(), for map()
        bool g_confirm = false;       // confirms()
        bool g_arrival = false;       // one of our units has arrived: for contact(), a frame later
        bool g_loaded = false, g_loadedContact = false; // loaded(), for map() and for contact()
        bool g_runs = false; // timeRuns(), this frame
    }

    void arrive() { g_arrived = true; }

    bool suggests()
    {
        // The cursor still on the unit, where the jump put it back.
        return !g_stop.empty() && guest::usaDisc() && u32(kRoute + 0x10) == 3 && u32(kRoute + 0x20) == g_stop.front() && u16(kRoute + 0x2C) == g_stop.front();
    }

    void goToStop() { g_toStop = true; }

    bool confirms() { return std::exchange(g_confirm, false); }

    void loaded() { g_loaded = g_loadedContact = true, g_ran = 0; }

    bool timeRuns()
    {
        constexpr uint32_t kReady = 2; // the map's +0x50; +0x54 is 1 while time runs
        uint32_t map = 0;
        for (const uint32_t a : guest::tasks())
            if (u32(a + 0x4C) == kMap && u32(a + 0x68) == kUnits && u32(a + 0x50) == kReady)
                map = a;
        g_runs = map != 0 && u32(map + 0x54) != 0;
        g_ran = map == 0 ? 0 : g_ran + (g_runs ? 1 : 0); // each battle's end makes the map anew
        return g_runs;
    }

    // GAME.md, "How the game holds the map". What we write has to be there anew each frame; only the mark stays, and is taken away.
    bool hold(bool here, uint32_t frames, bool letGo)
    {
        constexpr uint32_t kPart = kGame + 0x49B8, kStep = kGame + 0x49C4, kMark = kGame + 0x49D4, kUnitWindow = kGame + 0x49F8, kStartWindow = kGame + 0x49FC;
        constexpr uint32_t kPause = 0x4ED714, kSlots = kPause + 8, kCount = kPause + 0x1C, kPaused = kPause + 0x20;
        constexpr uint32_t kJump = 0x4 | 0x80; // L1, R1
        static uint32_t left = 0, last = 0; // frames to go; the buttons, a frame ago
        static int ending = 0, stale = 0;
        if (!here || !guest::usaDisc())
        {
            left = 0, ending = stale = 0;
            return false;
        }
        const uint32_t buttons = guest::held();
        const bool pressed = (buttons & ~last & kJump) != 0, was = left != 0;
        last = buttons;
        const bool open = u32(kPart) == 7 && u32(kStep) == 0xA && u32(kUnitWindow) == 0 && u32(kStartWindow) == 0; // the open map, no window over it
        if (frames == 0 || letGo || !open)
            left = 0;
        else if (pressed && (was || ending > 0 || (g_runs && u32(kPaused) == 0)))
            left = frames;
        else if (was)
            --left;
        if (left != 0)
        {
            for (const uint32_t slot : {kSlots, kSlots + 4}) // each player's: whoever plays, the other's is emptied by the game
                guest::write(slot, 1u);
            guest::write(kCount, 0u); // without a window the game empties them after two frames
            guest::write(kMark, 1u);  // FIELD MAP's: the cursor, L1 and R1 work
            ending = stale = 0;
            return true;
        }
        if (was)
        {
            if (u32(kUnitWindow) == 0 && u32(kStartWindow) == 0)
                guest::write(kSlots, 0u), guest::write(kSlots + 4, 0u);
            guest::write(kMark, 0u);
            ending = 10; // frames at most: it is two
        }
        else if (ending > 0)
            ending = g_runs || !open ? 0 : ending - 1;
        // The mark alone, in a save state made while we held the map: the game never leaves it so.
        stale = open && u32(kMark) == 1 && u32(kPaused) == 0 ? stale + 1 : 0;
        if (stale > 10)
            guest::write(kMark, 0u);
        return ending > 0;
    }

    std::string battleMission()
    {
        if (!guest::usaDisc())
            return {};
        // Of what can be in force in the battle, what can be seen. Flames, sparks, lightning or rings on a fighter (POISON 3F, CURE 1E, ICE 5, ALL GUARD BREAK 36,
        // ALL UNBLOCKABLE 35, PARALYSIS 34, SMASH 30), the countdown of QUAKE (32), a fighter pulled (GLUE, SEPARATE 17) or pushed (WHIRLWIND, HOLY WINGS 4),
        // the coins and their count (COIN COLLECTOR 48).
        constexpr uint32_t kBattle = 0x5389E0, kFirst = 17; // the missions' place in the game's list of rules
        constexpr uint32_t kSeen[] = {0x3F, 0x1E, 0x05, 0x36, 0x35, 0x34, 0x30, fight::kQuake, 0x17, 0x04, 0x48};
        const uint32_t rule = u32(kBattle);
        if (rule < kFirst || rule >= kFirst + 105 * 10)
            return {};
        const bool seen = std::any_of(std::begin(kSeen), std::end(kSeen), fight::inForce);
        const uint32_t which = rule - kFirst; // (number * 5 + level - 1) * 2 + side
        return seen ? missionName(which / 10, which % 10 / 2 + 1, which % 2 != 0) : std::string();
    }

    std::string coordinates(float west, float south, float x, float z)
    {
        // The cursor can go a little past the last road.
        const auto whole = [](float v) { return std::to_string(std::max(0L, std::lround(v))); };
        return whole(x - west) + ", " + whole(south - z); // z grows down the screen
    }

    namespace
    {
        // What L3 and R3 tell of: where the cursor is, or the route's end in MOVE, and what is there.
        struct Spot
        {
            Field f;
            bool move = false;
            Place at;                   // the points of the road it is at: none for a place off the roads
            std::vector<uint32_t> what; // units by their place in the table, or kBase + a stronghold's: none on an empty spot
            std::string name;           // of all that, "Road", or "" off the roads
            float west = 0, south = 0;  // the roads' corner
        };

        // False without a map that is the player's.
        bool readSpot(const Page &page, Spot &s)
        {
            Field &f = s.f;
            if (!guest::usaDisc() || !readField(f) || f.clock == 0 || u32(f.cursor + 0x90) == 6)
                return false;
            const uint32_t points = u32(f.nodes - 0x1C); // how many the roads have
            if (points == 0 || points > 1000)
                return false;
            std::tie(s.west, s.south) = corner(f);
            const auto putBase = [&](size_t k) {
                const Base &b = f.bases[k];
                s.what = {kBase + static_cast<uint32_t>(k)}, s.name = baseName(b), s.at = {b.x, b.z, b.node, kNoNode};
            };
            const auto addUnit = [&](uint32_t i, const Unit &u) {
                s.what.push_back(i);
                s.name += (s.name.empty() ? "" : " and ") + u.name;
            };
            s.move = u32(kRoute + 0x10) == 3;
            if (s.move)
            {
                const uint32_t end = u32(kRoute + 0x20);
                if (end >= points)
                    return false;
                s.at = {f.node(end).x(), f.node(end).z(), end, kNoNode};
                for (size_t k = 0; k < f.bases.size(); ++k)
                    if (f.bases[k].node == end)
                        putBase(k);
                if (s.what.empty())
                    for (const auto &[i, u] : f.units)
                        if (pointOf(f, u) == end)
                            addUnit(i, u);
                if (s.name.empty())
                    s.name = "Road";
                return true;
            }
            s.at = {f32(f.cursor + 0x60), f32(f.cursor + 0x68), kNoNode, kNoNode};
            if (!page.panel.empty() && f.panel != 0)
            {
                const uint32_t kind = u32(f.panel + 0x54), index = u32(f.panel + 0x58);
                if (const auto it = f.units.find(index); kind == 1 && it != f.units.end())
                {
                    const Unit &u = it->second;
                    s.what = {index}, s.name = page.name.empty() ? u.name : withSide(u, page.name), s.at = {u.x, u.z, u.node, u.next};
                }
                else if (kind == 2 && index < f.bases.size())
                    putBase(index);
            }
            // The panel is closed as the cursor sets off, and while the game takes it to what happens: what stands there is there all the same.
            const auto here = [&](float x, float z) { return std::hypot(x - s.at.x, z - s.at.z) <= kRoadSide; };
            if (s.what.empty())
                for (size_t k = 0; k < f.bases.size() && s.what.empty(); ++k)
                    if (here(f.bases[k].x, f.bases[k].z))
                    {
                        const Place cursor = s.at;
                        putBase(k);
                        s.at.x = cursor.x, s.at.z = cursor.z; // the coordinates stay the cursor's
                    }
            if (s.what.empty())
                for (const auto &[i, u] : f.units)
                    if (here(u.x, u.z))
                        addUnit(i, u);
            if (s.at.node == kNoNode) // the stretch of road it is on, if any
            {
                float nearest = kRoadSide;
                for (uint32_t a = 0; a < points; ++a)
                    for (const uint32_t b : f.links(a))
                        if (const float off = b < points ? fromLine(s.at.x, s.at.z, f.node(a).x(), f.node(a).z(), f.node(b).x(), f.node(b).z()) : 1e9f; off <= nearest)
                            nearest = off, s.at.node = a, s.at.next = b;
                if (s.name.empty() && s.at.node != kNoNode)
                    s.name = "Road";
            }
            return true;
        }

        // The units of the other side near a spot, nearest first, within what the warnings call close (kClose, along the roads; off the roads in a straight line):
        // at something of the enemy's ours, those in our strongholds too, and those to be saved; anywhere else the enemy's, out on the map as in the warnings.
        std::string opponentsNear(const Spot &s)
        {
            const Field &f = s.f;
            const auto isFriend = [&](uint32_t what) { return what >= kBase ? f.bases[what - kBase].ours : friendly(f.units.at(what)); };
            const bool theirs = !s.what.empty() && std::none_of(s.what.begin(), s.what.end(), isFriend);
            const bool foe = theirs && s.what.front() < kBase; // an enemy unit: how far it has to go, as in its warnings
            const std::map<uint32_t, float> its = foe ? reach(f, f.units.at(s.what.front()), kAway) : std::map<uint32_t, float>();
            std::vector<std::pair<float, std::string>> near;
            bool told = false;
            for (const auto &[i, u] : f.units)
            {
                if (friendly(u) != theirs || (!theirs && inside(f, u) != nullptr))
                    continue;
                if (std::find(s.what.begin(), s.what.end(), i) != s.what.end()) // both sides on one point: it has just been told of
                {
                    told = true;
                    continue;
                }
                const float far = s.at.node == kNoNode ? std::hypot(u.x - s.at.x, u.z - s.at.z)
                                  : foe                ? wayTo(f, its, f.units.at(s.what.front()), {u.x, u.z, u.node, u.next})
                                                       : wayTo(f, reach(f, u, kAway), u, s.at);
                if (far <= kClose)
                    near.emplace_back(far, u.name);
            }
            if (near.empty() && told)
                return {};
            if (near.empty())
                return theirs ? "None of your units near." : "No enemies near.";
            std::sort(near.begin(), near.end());
            std::string out;
            for (const auto &[far, name] : near)
                out += (out.empty() ? "" : " ") + capital(name) + ", distance " + std::to_string(std::lround(far)) + ".";
            return out;
        }
    }

    std::string position(const Page &page)
    {
        Spot s;
        if (!readSpot(page, s))
            return {};
        std::vector<uint32_t> but = s.what;
        for (const uint32_t what : s.what)
            if (const Base *b = what < kBase ? inside(s.f, s.f.units.at(what)) : nullptr) // the stronghold it is in lies nowhere from it
                but.push_back(kBase + static_cast<uint32_t>(b - s.f.bases.data()));
        const std::string more = s.move ? roadsFrom(s.f, s.at.node) : around(s.f, s.at.x, s.at.z, but);
        return (s.name.empty() ? "" : capital(s.name) + ": ") + coordinates(s.west, s.south, s.at.x, s.at.z) + "." + (more.empty() ? "" : " " + more);
    }

    std::string condition(const Page &page)
    {
        Spot s;
        if (!readSpot(page, s))
            return {};
        std::string out;
        for (const uint32_t what : s.what)
        {
            std::string one;
            if (what >= kBase)
            {
                const Base &b = s.f.bases[what - kBase];
                one = "Durability " + std::to_string(b.durability) + "/" + std::to_string(b.most) + ". " + insideOf(b);
            }
            else
            {
                const Unit &u = s.f.units.at(what);
                one = healthOf(u);
                if (const std::string doing = doingWhat(s.f, u); !doing.empty())
                    one += (one.empty() ? "" : " ") + doing;
                if (s.what.size() > 1 && !one.empty()) // several in one place: whose it is
                    one = capital(u.name) + ": " + one;
            }
            if (!one.empty())
                out += (out.empty() ? "" : " ") + one;
        }
        const std::string near = opponentsNear(s);
        return out + (out.empty() || near.empty() ? "" : " ") + near;
    }

    Contact contact()
    {
        static bool here = false;                             // the map was there a frame ago
        static std::set<std::pair<uint32_t, uint32_t>> known; // those who faced each other then: ours, the enemy's; or ours, and the stronghold attacked that it was at
        static std::map<std::pair<uint32_t, uint32_t>, uint32_t> besieged; // the strongholds attacked, and by which unit of ours, or 0, the enemy: when last, in frames time has run
        bool map = false;
        if (guest::usaDisc())
            for (const uint32_t a : guest::tasks())
                map = map || (u32(a + 0x4C) == kMap && u32(a + 0x68) == kUnits);
        if (g_loadedContact)
            here = g_loadedContact = false, known.clear(), besieged.clear();
        const bool arrival = std::exchange(g_arrival, false);
        if (!map)
        {
            here = false, known.clear(), besieged.clear();
            return {};
        }
        std::set<uint32_t> within; // the units in a stronghold: they fight for it by themselves, when it falls
        for (uint32_t b = kBases; b < kBases + kMaxBases * kBaseSize && guest::isPointer(u32(b)); b += kBaseSize)
            for (uint32_t k = 0; k < u32(b + 0x10) && k < 5; ++k)
                within.insert(u32(b + 0x14 + k * 4));
        std::vector<uint32_t> met[2]; // that have met somebody: the enemy's, ours
        for (uint32_t u = kUnits; u < kUnits + kMaxUnits * kUnitSize; u += kUnitSize)
        {
            if (u32(u + 0x20) == 0 || u8(u + 0x3A) != 4 || within.count(u) != 0)
                continue;
            const bool ours = u32(u + 0x48) != 0;
            const uint32_t record = u32(u + 0x4C);
            if (ours || !guest::isPointer(record) || u8(record + 0x30) == 0) // (a soldier to be rescued isn't fought)
                met[ours].push_back(u);
        }
        std::set<std::pair<uint32_t, uint32_t>> now;
        for (const uint32_t u : met[1])
            for (const uint32_t e : met[0])
                if (faces(u, e) || faces(e, u))
                    now.emplace(u, e);
        // One of ours at a stronghold of ours that is attacked can begin the battle too, whoever of them came first: the game's own rule for its menu (0x2C4F58).
        for (uint32_t b = kBases; b < kBases + kMaxBases * kBaseSize && guest::isPointer(u32(b)); b += kBaseSize)
            if (u32(b + 0x30) == 0 && std::any_of(met[0].begin(), met[0].end(), [&](uint32_t e) { return u16(e + 0x34) == kStrongholds + u16(u32(b) + 0x24); }))
                for (uint32_t u = kUnits; u < kUnits + kMaxUnits * kUnitSize; u += kUnitSize)
                    if (u32(u + 0x20) != 0 && u32(u + 0x48) != 0 && u32(u + 0x24) == u32(b) && u8(u + 0x3A) != 0 && u8(u + 0x3A) < 6)
                        now.emplace(u, b);
        Contact fresh;
        fresh.arrival = arrival;
        fresh.units = std::any_of(now.begin(), now.end(), [&](const auto &pair) { return known.count(pair) == 0; });
        // The strongholds, ours and the enemy's: as the first enemy turns to one of ours, not for those who join it; as each of ours turns to one of theirs.
        for (uint32_t b = kBases; b < kBases + kMaxBases * kBaseSize && guest::isPointer(u32(b)); b += kBaseSize)
        {
            const bool byUs = u32(b + 0x30) != 0; // the enemy's
            for (auto it = besieged.begin(); it != besieged.end();) // (it has changed hands)
                it = it->first.first == b && (it->first.second != 0) != byUs ? besieged.erase(it) : std::next(it);
            const uint32_t word = kStrongholds + u16(u32(b) + 0x24);
            for (const uint32_t u : met[byUs])
            {
                if (u16(u + 0x34) != word)
                    continue;
                const std::pair<uint32_t, uint32_t> key{b, byUs ? u : 0};
                const auto was = besieged.find(key);
                bool &begun = byUs ? fresh.assault : fresh.siege;
                begun = begun || was == besieged.end() || anotherAttack(g_ran, was->second);
                besieged[key] = g_ran;
            }
        }
        if (!here) // as the map comes, what goes on already is no news
            fresh = {};
        here = true, known = std::move(now);
        return fresh;
    }

    bool onMap()
    {
        Field f;
        return guest::usaDisc() && readField(f) && f.clock != 0 && u32(f.cursor + 0x90) != 6;
    }

    void map(const Page &page, bool quiet, bool listed, bool lookAround, bool buttonHelp, uint32_t frame, std::vector<Say> &say)
    {
        static uint32_t last = 0;          // the last frame on a map
        static uint32_t opened = 0;        // the roads (their address) of the map whose strongholds were listed
        static std::string target, panel;  // what the cursor is on, as last said
        static std::string seen;           // the panel of the last frames, and for how many
        static int steady = 0, rest = 0;
        static float lastX = 0, lastZ = 0;
        static uint32_t routeEnd = kNoNode; // the destination being chosen, as last said
        static int routeSteady = 0;
        static uint32_t routeSeen = kNoNode;
        static bool choosing = false;
        struct Doing
        {
            int state;
            uint32_t destination;
            std::string name;
            Unit unit;
            uint32_t met; // the unit it faces, its address, or 0
        };
        static std::map<uint32_t, Doing> doing; // the units, by place in the table
        struct Held
        {
            bool ours;
            uint32_t durability, attacked; // attacked: the frame it last lost some
            std::string name;              // "main stronghold": as it was called before it was taken
        };
        static std::map<uint32_t, Held> held; // the strongholds, by node
        static bool mine = false;             // the player moved the cursor last
        static bool jumped = false;           // L1 or R1 did, on the open map
        static bool covered = false;          // a menu or a message was open over the map since the last thing said
        static std::string about;             // in a menu over the map: whose panel it is, as last said
        static uint32_t toldAt = 0;           // when what the cursor is on was last said
        static std::string lastAround;        // what was around an empty spot, as last said

        Field f;
        if (!guest::usaDisc() || !readField(f))
            return;
        if (frame - last > 30 || frame < last || g_loaded) // another map, back from a fight, or a save state
            target.clear(), panel.clear(), doing.clear(), held.clear(), choosing = covered = mine = false, steady = rest = 0, g_stop.clear();
        if (g_arrived) // what is around an empty spot too, though nobody moved to it just now
            target.clear(), lastAround.clear(), choosing = false, mine = true;
        g_arrived = g_loaded = false;
        last = frame;
        constexpr uint32_t kL1 = 0x4, kR1 = 0x80, kL2 = 0x2, kR2 = 0x10, kJumps = kL1 | kR1 | kL2 | kR2;
        static uint32_t lastButtons = 0; // the controllers' buttons, a frame ago
        const uint32_t buttons = guest::held(), pressed = buttons & ~lastButtons;
        lastButtons = buttons;
        const bool toStop = std::exchange(g_toStop, false);
        if (f.clock == 0 || u32(f.cursor + 0x90) == 6) // the map is shown, but not the player's yet (or a story's)
            return;

        // An order taken: the cursor comes back to the unit, or to the stronghold it is in, and its name cut the words about it.
        static uint32_t ordered = 0, orderedUnit = kNoNode;
        if ((pressed & kJumps) != 0 || dpad())
            ordered = 0;

        warn(f, say);

        // What our units do: an order taken, a destination reached.
        for (auto it = doing.begin(); it != doing.end();)
            if (f.units.count(it->first) == 0)
            {
                say.push_back({capital(it->second.name) + (it->second.unit.rescue && rescued(it->second.unit) ? " is rescued." : " is defeated."), false});
                it = doing.erase(it);
            }
            else
                ++it;
        for (const auto &[i, u] : f.units)
        {
            const auto was = doing.find(i);
            const Unit *against = facing(f, u);
            const uint32_t met = against != nullptr ? against->address : 0;
            if (was != doing.end() && u.rescue && u.state == 4 && was->second.state != 4)
                if (against != nullptr && !against->ours) // its death counts, and nothing else tells of it
                    say.push_back({u.name + " is under attack. " + (u.node == kNoNode ? std::string() : wherePoint(f, u.node)), false});
            if (was != doing.end() && u.ours)
            {
                const int state = was->second.state;
                const uint32_t destination = was->second.destination;
                if (u.state == 3 && u.destination != kNoNode && (state != 3 || destination != u.destination) && state != 4)
                {
                    const Base *b = f.at(u.destination);
                    std::string to = b != nullptr ? baseName(*b) + "." : wherePoint(f, u.destination);
                    if (b == nullptr && !to.empty())
                        to = "a point " + std::string(1, static_cast<char>(std::tolower(static_cast<unsigned char>(to[0])))) + to.substr(1);
                    say.push_back({u.name + (to.empty() ? " sets out." : " sets out for " + to), false});
                    ordered = frame, orderedUnit = i;
                }
                else if (u.state == 4 && (state != 4 || (was->second.met == 0 && met != 0 && faces(u.address, met) && inside(f, *against) == nullptr)))
                // (state 4 already: attacked as it besieges a stronghold; who is inside is faced as it falls, and fights by itself)
                {
                    if (const Base *b = attacked(f, u))
                        say.push_back({u.name + " attacks " + baseName(*b) + ".", false});
                    else if (against != nullptr)
                        say.push_back({u.name + (against->rescue ? " reaches " : " meets ") + against->name + ".", false});
                }
                else if (u.state < 3 && state == 3 && u.destination == kNoNode)
                {
                    const std::string at = whereIs(f, u);
                    g_arrival = true;
                    say.push_back({u.name + " has arrived." + (at.empty() ? "" : " " + at), false});
                }
            }
            doing[i] = {u.state, u.destination, u.name, u, met};
        }

        // The strongholds: the game's banners don't say which ("Allied stronghold has fallen!").
        for (const Base &b : f.bases)
        {
            const auto was = held.find(b.node);
            if (was == held.end())
            {
                held[b.node] = {b.ours, b.durability, 0, which(b) + " stronghold"};
                continue;
            }
            Held &h = was->second;
            const std::string name = which(b) + " stronghold";
            if (h.ours != b.ours)
                say.push_back({capital(h.name) + (b.ours ? " is yours." : " is lost."), false});
            else if (b.ours && b.durability < h.durability)
            {
                if (h.attacked == 0 || anotherAttack(f.clock, h.attacked)) // it loses some every second: once for an attack
                    say.push_back({capital(baseName(b)) + " is under attack.", false});
                h.attacked = f.clock;
            }
            h.ours = b.ours, h.durability = b.durability, h.name = name;
        }

        const uint32_t mode = u32(kRoute + 0x10);
        if (mode == 3) // MOVE: the route to a destination, along the roads
        {
            const uint32_t end = u32(kRoute + 0x20);
            mine = false;
            if (end >= 1000)
                return;
            // L1 and R1: our units and strongholds, as the game's own L1 and R1 on the open map, and soldiers to be rescued; L2 and R2 the enemy's (the game
            // does nothing with them here). Cross is left to the player.
            static uint32_t picked[2] = {kNoNode, kNoNode}; // what was last jumped to, enemy and ours
            if (!choosing)
                picked[0] = picked[1] = kNoNode;
            // Circle: the route to the stop just suggested, the one nearer to what was too far, and then the game takes Circle as ever: the unit sets out (the user,
            // 2027-01-02). Until the cursor is steered, or jumps.
            if (!choosing || !suggests())
                g_stop.clear();
            if (quiet && toStop && !g_stop.empty())
            {
                layRoute(f, g_stop);
                routeEnd = routeSeen = g_stop.back();
                g_stop.clear();
                covered = g_confirm = true;
                return;
            }
            if (const uint32_t press = pressed & kJumps; quiet && press != 0)
            {
                const bool ours = (press & (kL2 | kR2)) == 0, back = (press & (ours ? kL1 : kL2)) != 0;
                const uint32_t start = u16(kRoute + 0x2C);
                const std::vector<Target> list = targets(f, start, ours);
                choosing = covered = true;
                routeEnd = routeSeen = end;
                g_stop.clear();
                if (list.empty())
                {
                    say.push_back({ours ? "Nothing else of yours to go to." : "Nothing of the enemy's to go to.", true});
                    return;
                }
                const auto was = std::find_if(list.begin(), list.end(), [&](const Target &t) { return t.what == picked[ours]; });
                const size_t count = list.size(), at = static_cast<size_t>(was - list.begin());
                const Target &to = list[was == list.end() ? (back ? count - 1 : 0) : (at + (back ? count - 1 : 1)) % count];
                picked[ours] = to.what;
                // Too far for one move: the cursor goes back to the unit, so that Cross sends it nowhere, not to what was jumped to before.
                const bool tooFar = to.route.size() > kMaxRoute;
                layRoute(f, tooFar ? std::vector<uint32_t>{start} : to.route);
                routeEnd = routeSeen = tooFar ? start : to.node;
                std::string name, details;
                float x = 0, z = 0;
                if (to.what >= kBase)
                {
                    const Base &b = f.bases[to.what - kBase];
                    name = baseName(b, true), details = stateOf(b, true), x = b.x, z = b.z;
                }
                else
                {
                    const Unit &u = f.units[to.what];
                    name = u.name, details = whereIs(f, u), x = u.x, z = u.z;
                }
                // Along the road, between points of it some 2 apart: never less than the straight line, for two that are close.
                float far = to.along;
                if (const auto mover = f.units.find(moving()); mover != f.units.end())
                    far = std::max(far, std::hypot(mover->second.x - x, mover->second.z - z));
                std::string stop;
                if (tooFar)
                {
                    const Base *first = firstStop(f, start, to.node);
                    const size_t on = stopOnRoad(f, to.route, first);
                    const std::string road = on == 0 ? std::string() : "the " + roadPoint(f, to.route[on]);
                    if (on != 0) // it leaves less of the way than the stronghold, or there is none
                        g_stop.assign(to.route.begin(), to.route.begin() + static_cast<std::ptrdiff_t>(on) + 1);
                    else if (first != nullptr)
                        g_stop = routeTo(waysFrom(f, start), first->node);
                    stop = "Too far for one move";
                    if (first != nullptr)
                        stop += ": go to " + baseName(*first) + " first" + (road.empty() ? "" : ", or closer, to " + road);
                    else if (!road.empty())
                        stop += ": go to " + road + " first";
                    stop += g_stop.empty() || !buttonHelp ? ". " : ". Circle: Go there. ";
                }
                say.push_back({capital(name) + ". Distance " + std::to_string(std::lround(far)) + ". " + stop + details + through(f, to.route), true});
                return;
            }
            routeSteady = end == routeSeen ? routeSteady + 1 : 0;
            routeSeen = end;
            if (!choosing)
                routeEnd = kNoNode;
            if (!quiet)
                return;
            const Base *b = f.at(end);
            // A stronghold is named as the cursor passes; the rest once it has stopped.
            static uint32_t passed = kNoNode;
            if (choosing && b != nullptr && passed != end && routeEnd != end)
                say.push_back({capital(baseName(*b)) + ".", true});
            passed = b != nullptr ? end : kNoNode;
            if (routeEnd == end || routeSteady < 15)
                return;
            std::string text;
            if (!choosing)
                text = "Choose the destination.";
            else if (b != nullptr)
                text = stateOf(*b);
            else
                text = "Road.";
            const std::string units = choosing ? unitsNear(f, f.node(end).x(), f.node(end).z(), 3.0f, moving()) : std::string();
            for (const std::string &more : {units, lookAround ? roadsFrom(f, end) : std::string()})
                if (!more.empty())
                    text += " " + more;
            say.push_back({text, b == nullptr || !choosing});
            choosing = true;
            routeEnd = end;
            covered = true; // the unit's name, when the cursor is back on it
            return;
        }
        choosing = false;

        // The cursor over the map.
        const float x = f32(f.cursor + 0x60), z = f32(f.cursor + 0x68);
        rest = near(x, lastX, 0.05f) && near(z, lastZ, 0.05f) ? rest + 1 : 0;
        lastX = x, lastZ = z;
        // Who moved it: the player (1, or 2 for L1 and R1), or the game, which takes it to what happens (the others; 0 at rest).
        if (const uint32_t how = u32(f.cursor + 0x90); how != 0)
        {
            mine = how == 1 && (mine || dpad()); // (1 too when the game brings it back, after a battle or MOVE)
            jumped = how == 2;
        }
        const std::string now = page.name + "|" + page.panel;
        steady = now == seen ? steady + 1 : 0;
        seen = now;
        std::string whose;
        if (f.panel != 0)
            whose = std::to_string(u32(f.panel + 0x54)) + ":" + std::to_string(u32(f.panel + 0x58));
        if (!quiet && !covered)
            // The panel as the menu opens is no news, though the health changed since it was read. (Opened so soon that its first row cut the name off: said behind it.)
            panel.clear(), about = frame - toldAt < 20 ? std::string() : target;
        covered = covered || !quiet;
        if (!quiet || steady < 3)
        {
            // In the Unit Menu, L1 and R1 turn the panel's pages.
            // A stronghold's menu lists the units in it, and the panel follows the row: after the row's name, which comes some
            // frames later. (On CLOSE the panel is the stronghold's again, as read before.)
            if (!quiet && !page.panel.empty() && whose != about)
            {
                // (The unit's own menu, opened before the cursor's new unit was read, has no such row: with its name, behind the menu's first row, which would
                // cut it off. "Level 23, Bandit ..." alone didn't tell whose: the user's log, 2026-12-28.)
                if (steady < (listed ? 12 : 30))
                    return;
                if (!whose.empty() && whose[0] == '1')
                {
                    const auto u = f.units.find(u32(f.panel + 0x58));
                    say.push_back({(listed || page.name.empty() || u == f.units.end() ? "" : withSide(u->second, page.name) + ". ") + page.panel, false});
                }
                about = whose;
                panel = page.panel;
                return;
            }
            if (!quiet && steady == 3 && !page.panel.empty() && !panel.empty() && page.panel != panel)
                say.push_back({page.panel, true});
            if (steady >= 3 && !page.panel.empty())
                panel = page.panel;
            return;
        }
        std::string on;
        std::string text;
        if (!page.panel.empty() && f.panel != 0)
        {
            const uint32_t kind = u32(f.panel + 0x54), index = u32(f.panel + 0x58);
            on = std::to_string(kind) + ":" + std::to_string(index);
            // Cross on a stronghold with units in it: the panel is the first one's, a few frames before their menu opens.
            if (kind == 1 && steady < 12 && !target.empty() && target[0] == '2' && u32(f.cursor + 0x90) != 2)
                return;
            // (Or the stronghold's own is still drawn: "Enemy Infantry, . Level 1, HALTEESE. Durability 130/150.")
            if (kind == 1 && page.name.empty())
                return;
            if (kind == 1 && f.units.count(index))
            {
                const Unit &u = f.units[index];
                const std::string where = whereIs(f, u);
                text = withSide(u, page.name) + ". " + withoutType(u, page.panel) + " " + where;
            }
            else if (kind == 2 && index < f.bases.size())
            {
                const Base &b = f.bases[index];
                const bool level = jumped && on != target; // (not when a window over it closes)
                text = capital(baseName(b, level)) + ". " + (level && b.level < 2 ? page.panel : withoutLevel(b, page.panel)) + " " + insideOf(b);
            }
            else
                text = page.name + ". " + page.panel;
        }
        else if (mine && rest >= 20 && steady >= 20)
        {
            on = "nothing at " + std::to_string(std::lround(x)) + "," + std::to_string(std::lround(z));
            if (lookAround)
                text = around(f, x, z);
            // The cursor stopped, then drew on a little: the same words are no news a moment later.
            static uint32_t lastTold = 0;
            if (on != target)
            {
                if (!text.empty() && text == lastAround && frame - lastTold < 60)
                    text.clear();
                else
                    lastAround = text;
                lastTold = frame;
            }
        }
        if (on.empty())
            return;
        const bool justOrdered = ordered != 0 && frame - ordered < 60;
        if (on == target)
        {
            if (covered && !page.panel.empty() && !(justOrdered && on == "1:" + std::to_string(orderedUnit))) // where the cursor still is, now that the window has closed
                say.push_back({text.substr(0, text.find('.') + 1), !justOrdered});
            covered = false;
            return;
        }
        covered = false;
        target = on;
        panel = page.panel;
        if (!text.empty())
            say.push_back({text, !justOrdered}), toldAt = frame;
        if (opened != f.nodes)
        {
            opened = f.nodes;
            say.push_back({overview(f), false});
        }
    }
}
