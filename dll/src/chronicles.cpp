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

    // CHRONICLE RESULT's first page: the goals reached are white, the others dim (202020).
    static std::string chronicleResult(std::vector<Text> &texts)
    {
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
        readPanel(texts, page);
        const bool briefing = std::any_of(texts.begin(), texts.end(), [](const Text &t) { return t.text == "CHRONICLE BRIEFING"; });
        page.briefing = briefing;
        const auto drawn = [&](const char *what) { return std::any_of(texts.begin(), texts.end(), [&](const Text &t) { return t.text == what; }); };
        // Of a chronicle lost, the page's heading is drawn 5 frames after the rest: nothing is read until then (half a second at most).
        static int headless = 0;
        const bool result = drawn("CHRONICLE RESULT");
        headless = !result && drawn("Assessment") ? headless + 1 : 0;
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
            // The numbers of the starting places, on the small map at the right.
            if (t.font == 1 && t.x > 340.0f && t.text.size() == 1 && t.text[0] >= '1' && t.text[0] <= '9')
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

    std::vector<std::string> placeNames(const std::vector<std::pair<float, float>> &at)
    {
        std::vector<std::string> names(at.size());
        if (at.empty())
            return names;
        float x0 = at[0].first, x1 = x0, z0 = at[0].second, z1 = z0;
        for (const auto &[x, z] : at)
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

    namespace
    {
        // ---- the field map, from the game's state

        constexpr uint32_t kMap = 0x57EE18, kCursor = 0x583A18, kPanel = 0x5830F0;
        constexpr uint32_t kUnits = 0x5370B0, kUnitSize = 0xF0, kMaxUnits = 20;
        constexpr uint32_t kBases = 0x538374, kBaseSize = 0x4C, kMaxBases = 20;
        constexpr uint32_t kNodeSize = 0x68, kNoNode = 0xFFFFu;
        // What loses each chronicle (docs/GAME.md): 4 bytes each, how many conditions, then their kinds; the chronicle being played.
        constexpr uint32_t kLosses = 0x5A7BA0, kLossRows = 21, kBridgeLost = 2, kBridge = 0x29, kGame = 0x5324D0, kChronicle = 0x12CB0;
        constexpr uint32_t kMissions = 0x59B6B4, kMissionNames = 0x59D7D0, kMissionTexts = 0x4B2530;
        constexpr uint32_t kRoute = 0x537000; // the route being chosen
        constexpr uint32_t kRouteCount = 0x5370AC, kPointer = 0x536FF0;
        constexpr size_t kMaxRoute = 62; // points: the game stops at 63
        constexpr uint32_t kUnitMenu = 0x536EC8, kUnitMenuKind = 0x583F60;

        struct Node
        {
            uint32_t address = 0;
            uint32_t kind() const { return u8(address + 2); } // 0 a point of a road, 1 a main stronghold, 2 a stronghold, 3 a fork
            float x() const { return f32(address + 0xC); }
            float z() const { return f32(address + 0x14); }
        };
        struct Unit
        {
            uint32_t address = 0;
            bool ours = false;
            int state = 0; // 1 standing, 3 walking, 4 attacking a stronghold
            float x = 0, z = 0;
            uint32_t node = kNoNode, next = kNoNode, destination = kNoNode; // between node and next when it walks
            std::string name;
        };
        struct Base
        {
            uint32_t node = kNoNode;
            bool ours = false, main = false, bridge = false; // bridge: the chronicle is lost with it
            uint32_t level = 0, durability = 0, most = 0, inside = 0;
            float x = 0, z = 0;
            std::string place; // "north-east"
            std::string mission; // what its battles are fought under, "POISON": "" for none
            std::vector<uint32_t> units;
        };
        struct Field
        {
            uint32_t nodes = 0, cursor = 0, panel = 0;
            uint32_t clock = 0; // frames since the chronicle started: 0 before, and still under menus and messages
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
            f.clock = u32(map + 0x78);
            std::vector<std::pair<float, float>> where;
            const bool bridge = bridgeCounts();
            for (uint32_t i = 0; i < kMaxBases; ++i)
            {
                const uint32_t b = kBases + i * kBaseSize;
                Base base;
                base.node = f.id(u32(b));
                if (!guest::isPointer(u32(b)) || base.node == kNoNode)
                    break;
                base.main = f.node(base.node).kind() == 1;
                base.bridge = bridge && u16(f.node(base.node).address + 0x24) == kBridge;
                base.ours = u32(b + 0x30) == 0;
                base.level = u32(b + 4), base.durability = u32(b + 8), base.most = u32(b + 0xC), base.inside = u32(b + 0x10);
                base.mission = missionName(u16(f.node(base.node).address + 0x2A), base.level, !base.ours);
                for (uint32_t k = 0; k < base.inside && k < 5; ++k)
                    base.units.push_back(u32(b + 0x14 + k * 4));
                base.x = f.node(base.node).x(), base.z = f.node(base.node).z();
                where.emplace_back(base.x, base.z);
                f.bases.push_back(base);
            }
            const std::vector<std::string> places = placeNames(where);
            for (size_t i = 0; i < f.bases.size(); ++i)
                f.bases[i].place = places[i];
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
                if (u.ours)
                    u.name = guest::text(0xC0F6E0u + u8(u.address + 0x36) * 0x6F0u, 16);
                if (u.name.empty())
                    u.name = (u.ours ? "our " : "enemy ") + unitType(u32(u.address + 0xDC));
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

        // "main", "bridge": those that a chronicle can be lost with; the others by their place.
        std::string which(const Base &b) { return b.main ? "main" : b.bridge ? "bridge" : b.place; }
        std::string baseName(const Base &b)
        {
            return (b.ours ? "your " : "enemy ") + which(b) + " stronghold";
        }
        std::string capital(std::string s)
        {
            if (!s.empty())
                s[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(s[0])));
            return s;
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

        // "your east stronghold", "your north and enemy east strongholds": three at most.
        std::string baseNames(const std::vector<std::pair<float, const Base *>> &ends)
        {
            std::string out;
            const size_t count = std::min<size_t>(ends.size(), 3);
            for (size_t k = 0; k < count; ++k)
            {
                std::string name = baseName(*ends[k].second);
                if (count > 1) // "your north and enemy east strongholds"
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

        // "Up to the enemy main stronghold, down to your main stronghold."
        std::string roadsFrom(const Field &f, uint32_t id)
        {
            std::string out;
            for (uint32_t n : f.links(id))
                if (const auto ends = roadTo(f, id, n); !ends.empty())
                    out += (out.empty() ? "" : ", ") + heading(f, id, n) + " to " + baseNames(ends);
            return out.empty() ? out : capital(out) + ".";
        }

        std::string wherePoint(const Field &f, uint32_t node)
        {
            if (const Base *b = f.at(node))
                return "At " + baseName(*b) + ".";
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

        // The stronghold of the other side it is attacking, or null: it stands a step away from it (4.2 seen). A unit
        // of the other side just as near is what it faces, unless the stronghold is closer still.
        const Base *attacked(const Field &f, const Unit &u)
        {
            if (u.state != 4)
                return nullptr;
            const bool met = std::any_of(f.units.begin(), f.units.end(), [&](const auto &e) {
                return e.second.ours != u.ours && e.second.state == 4 && std::hypot(e.second.x - u.x, e.second.z - u.z) < 5.0f;
            });
            for (const Base &b : f.bases)
                if (b.ours != u.ours && std::hypot(b.x - u.x, b.z - u.z) < (met ? 4.0f : 5.0f))
                    return &b;
            return nullptr;
        }

        // The unit of the other side it has met on the road, or null.
        const Unit *facing(const Field &f, const Unit &u)
        {
            if (u.state != 4 || attacked(f, u) != nullptr)
                return nullptr;
            for (const auto &[i, e] : f.units)
                if (e.ours != u.ours && e.state == 4 && std::hypot(e.x - u.x, e.z - u.z) < 5.0f)
                    return &e;
            return nullptr;
        }

        std::string whereIs(const Field &f, const Unit &u)
        {
            if (const Base *b = inside(f, u))
                return "In " + baseName(*b) + ".";
            if (const Base *b = attacked(f, u))
                return "Attacking " + baseName(*b) + ".";
            if (u.ours && u.state == 3 && u.destination != kNoNode)
                if (const Base *b = f.at(u.destination))
                    return "On the way to " + baseName(*b) + ".";
            const std::string where = u.node == kNoNode ? std::string() : wherePoint(f, u.node);
            if (const Unit *e = facing(f, u))
                return "Facing " + e->name + (where.empty() ? "." : ". " + where);
            return where;
        }

        std::string insideOf(const Base &b)
        {
            return b.inside == 0 ? "Empty." : b.inside == 1 ? "1 unit inside." : std::to_string(b.inside) + " units inside.";
        }

        std::string stateOf(const Base &b)
        {
            return (b.mission.empty() ? std::string() : b.mission + ". ") + "Level " + std::to_string(b.level) + ". Durability " + std::to_string(b.durability) + "/" + std::to_string(b.most) +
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

        // The nearest stronghold or unit in each of the four directions, but for what the cursor is on: kind 1 a unit, 2 a
        // stronghold (as the panel has it), and its index.
        std::string around(const Field &f, float x, float z, uint32_t kind = 0, uint32_t index = 0)
        {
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
                if (kind != 2 || index != k)
                    look(f.bases[k].x, f.bases[k].z, baseName(f.bases[k]));
            for (const auto &[i, u] : f.units)
                if (f.at(u.node) == nullptr && (kind != 1 || index != i))
                    look(u.x, u.z, u.name);
            std::string out;
            for (int k = 0; k < 4; ++k)
                if (!found[k].name.empty())
                    out += (out.empty() ? "" : " ") + std::string(kWays[k]) + ": " + found[k].name + ".";
            return out;
        }

        // The strongholds of the map, ours first, when it opens: what the small map in the corner shows.
        std::string overview(const Field &f)
        {
            std::string out;
            for (bool ours : {true, false})
            {
                std::string list, main;
                for (const Base &b : f.bases)
                    if (b.ours == ours && (b.main || b.bridge))
                    {
                        const std::string one = "the " + which(b) + " one " + (b.place == "central" ? "in the center" : "in the " + b.place);
                        main = main.empty() ? one : b.main ? one + ", " + main : main + ", " + one;
                    }
                    else if (b.ours == ours)
                        list += (list.empty() ? "" : ", ") + b.place;
                if (!main.empty())
                    list = main + (list.empty() ? "" : ", ") + list;
                if (!list.empty())
                    out += (out.empty() ? "" : " ") + std::string(ours ? "Your strongholds: " : "Enemy strongholds: ") + list + ".";
            }
            return out;
        }

        // ---- an enemy unit that comes close

        // How far along the roads the places around a unit are, up to `most`. Not past one of our strongholds: the enemy has to
        // take it first.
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
                if (const Base *b = f.at(id); b != nullptr && b->ours)
                    continue;
                for (const uint32_t n : f.links(id))
                    if (!best.count(n))
                        open.emplace_back(far + std::hypot(f.node(n).x() - f.node(id).x(), f.node(n).z() - f.node(id).z()), n);
            }
            return best;
        }

        // What a sighted player sees coming on the map, and is said once for each enemy and what it comes close to, until it is
        // well away again: "Enemy Infantry close to your north stronghold. Distance 14.". Units walk 1 to 2.5 a second in the
        // map's measure, and attack from about 4. Only an enemy that moves, and not where it goes, which the map doesn't show.
        constexpr float kClose = 15.0f, kAway = 20.0f;
        constexpr uint32_t kBase = 1000; // a stronghold's number is from here, a unit's under it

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
                if (u.ours)
                    continue;
                const bool first = enemies.count(i) == 0;
                Enemy &e = enemies[i];
                if (!first && std::hypot(e.x - u.x, e.z - u.z) > 0.01f)
                    e.moved = f.clock;
                e.x = u.x, e.z = u.z;
                if (inside(f, u) != nullptr)
                {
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
                    float far = 1e9f;
                    const float straight = std::hypot(o.x - u.x, o.z - u.z);
                    for (const uint32_t n : {o.node, o.next})
                        if (const auto at = roads.find(n); at != roads.end())
                            far = std::min(far, at->second + std::hypot(f.node(n).x() - o.x, f.node(n).z() - o.z));
                    if (far > kAway)
                        continue;
                    if ((o.node == u.node && o.next == u.next) || (o.node == u.next && o.next == u.node))
                        far = straight; // on the same stretch
                    near.push_back({std::max(far, straight), k, o.x, o.z, o.name});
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
                    say.push_back({capital(u.name) + " close to " + names + ". Distance " + std::to_string(std::lround(nearest)) + ".", true, true});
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

        // The units and strongholds of a side that a route can be laid to, nearest along the roads first. Units seen out on the
        // map: an enemy inside a stronghold is only part of its count there. Time stands still in MOVE, so the order does too. The route
        // goes round the enemy's strongholds, which no unit can pass until they fall: through one only when there is no other way.
        std::vector<Target> targets(const Field &f, uint32_t start, bool ours)
        {
            const auto step = [&](uint32_t a, uint32_t b) { return std::hypot(f.node(a).x() - f.node(b).x(), f.node(a).z() - f.node(b).z()); };
            std::map<uint32_t, std::pair<float, uint32_t>> best; // how far, and the point before
            std::vector<std::pair<float, std::pair<uint32_t, uint32_t>>> open{{0.0f, {start, kNoNode}}};
            while (!open.empty() && best.size() < 1000)
            {
                const auto it = std::min_element(open.begin(), open.end());
                const auto [far, at] = *it;
                open.erase(it);
                if (!best.emplace(at.first, std::make_pair(far, at.second)).second)
                    continue;
                const Base *b = f.at(at.first);
                const float past = at.first != start && b != nullptr && !b->ours ? 10000.0f : 0.0f;
                for (uint32_t n : f.links(at.first))
                    if (!best.count(n))
                        open.push_back({far + past + step(at.first, n), {n, at.first}});
            }
            std::vector<Target> out;
            const auto add = [&](uint32_t what, uint32_t node) {
                const auto found = best.find(node);
                if (found == best.end())
                    return;
                Target t{found->second.first, what, node, {}};
                for (uint32_t n = node; n != kNoNode; n = best[n].second)
                {
                    if (!t.route.empty())
                        t.along += step(n, t.route.front());
                    t.route.insert(t.route.begin(), n);
                }
                if (t.route.size() <= kMaxRoute)
                    out.push_back(t);
            };
            for (size_t k = 0; k < f.bases.size(); ++k)
                if (f.bases[k].ours == ours && f.bases[k].node != start)
                    add(kBase + static_cast<uint32_t>(k), f.bases[k].node);
            const uint32_t mover = moving();
            for (const auto &[i, u] : f.units)
            {
                if (u.ours != ours || i == mover)
                    continue;
                if (!ours && inside(f, u) != nullptr)
                    continue;
                // Between two points of the road: the one it is drawn closer to.
                uint32_t node = u.node;
                const uint32_t next = u.next;
                const auto off = [&](uint32_t n) { return std::hypot(f.node(n).x() - u.x, f.node(n).z() - u.z); };
                if (node != kNoNode && next != kNoNode && off(next) < off(node))
                    node = next;
                if (!ours || node != start)
                    add(i, node);
            }
            std::sort(out.begin(), out.end());
            return out;
        }

        // Puts the cursor at the end of a route, as it would be had the player steered it there: the game keeps the points it
        // came over, and they are the way the unit will go. Its pointer and the map's are centred, as when MOVE begins.
        void layRoute(const Field &f, const std::vector<uint32_t> &route)
        {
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

        // The enemy strongholds a route goes through on its way: the unit has to take them first.
        std::string through(const Field &f, const std::vector<uint32_t> &route)
        {
            std::vector<std::pair<float, const Base *>> on;
            for (size_t k = 1; k + 1 < route.size(); ++k)
                if (const Base *b = f.at(route[k]); b != nullptr && !b->ours)
                    on.emplace_back(static_cast<float>(k), b);
            return on.empty() ? std::string() : " Through " + baseNames(on) + ".";
        }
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
    }

    void arrive() { g_arrived = true; }

    bool timeRuns()
    {
        static uint32_t last = 0;
        static int still = 100; // frames the clock has stood still
        uint32_t clock = 0;
        for (const uint32_t a : guest::tasks())
            if (u32(a + 0x4C) == kMap && u32(a + 0x68) == kUnits)
                clock = u32(a + 0x78);
        still = clock != 0 && last != 0 && clock != last ? 0 : still + 1;
        last = clock;
        return still < 4;
    }

    std::string battleMission()
    {
        if (!guest::usaDisc())
            return {};
        // Of what can be in force in the battle, what can be seen. Flames, sparks, lightning or rings on a fighter (POISON 3F, CURE 1E, ICE 5, ALL GUARD BREAK 36,
        // ALL UNBLOCKABLE 35, PARALYSIS 34, SMASH 30), the countdown of QUAKE (32), a fighter pulled (GLUE, SEPARATE 17) or pushed (WHIRLWIND, HOLY WINGS 4).
        constexpr uint32_t kBattle = 0x5389E0, kFirst = 17; // the missions' place in the game's list of rules
        constexpr uint32_t kSeen[] = {0x3F, 0x1E, 0x05, 0x36, 0x35, 0x34, 0x30, fight::kQuake, 0x17, 0x04};
        const uint32_t rule = u32(kBattle);
        if (rule < kFirst || rule >= kFirst + 105 * 10)
            return {};
        const bool seen = std::any_of(std::begin(kSeen), std::end(kSeen), fight::inForce);
        const uint32_t which = rule - kFirst; // (number * 5 + level - 1) * 2 + side
        return seen ? missionName(which / 10, which % 10 / 2 + 1, which % 2 != 0) : std::string();
    }

    std::string surroundings()
    {
        Field f;
        if (!guest::usaDisc() || !readField(f) || f.clock == 0 || u32(f.cursor + 0x90) == 6)
            return {};
        if (u32(kRoute + 0x10) == 3)
        {
            const uint32_t end = u32(kRoute + 0x20);
            return end < 1000 ? roadsFrom(f, end) : std::string();
        }
        const bool on = f.panel != 0;
        return around(f, f32(f.cursor + 0x60), f32(f.cursor + 0x68), on ? u32(f.panel + 0x54) : 0, on ? u32(f.panel + 0x58) : 0);
    }

    std::string coordinates(float west, float south, float x, float z)
    {
        // The cursor can go a little past the last road.
        const auto whole = [](float v) { return std::to_string(std::max(0L, std::lround(v))); };
        return whole(x - west) + ", " + whole(south - z); // z grows down the screen
    }

    std::string position(const Page &page)
    {
        Field f;
        if (!guest::usaDisc() || !readField(f) || f.clock == 0 || u32(f.cursor + 0x90) == 6)
            return {};
        const uint32_t points = u32(f.nodes - 0x1C); // how many the roads have
        if (points == 0 || points > 1000)
            return {};
        float west = f.node(0).x(), south = f.node(0).z();
        for (uint32_t k = 1; k < points; ++k)
            west = std::min(west, f.node(k).x()), south = std::max(south, f.node(k).z());
        float x = f32(f.cursor + 0x60), z = f32(f.cursor + 0x68);
        if (u32(kRoute + 0x10) == 3)
        {
            if (const uint32_t end = u32(kRoute + 0x20); end < points)
                x = f.node(end).x(), z = f.node(end).z();
        }
        else if (!page.panel.empty() && f.panel != 0)
        {
            const uint32_t kind = u32(f.panel + 0x54), index = u32(f.panel + 0x58);
            if (const auto u = f.units.find(index); kind == 1 && u != f.units.end())
                x = u->second.x, z = u->second.z;
            else if (kind == 2 && index < f.bases.size())
                x = f.bases[index].x, z = f.bases[index].z;
        }
        return coordinates(west, south, x, z);
    }

    void map(const Page &page, bool quiet, bool lookAround, uint32_t frame, std::vector<Say> &say)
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
        };
        static std::map<uint32_t, Doing> doing; // the units, by place in the table
        struct Held
        {
            bool ours;
            uint32_t durability, attacked; // attacked: the frame it last lost some
        };
        static std::map<uint32_t, Held> held; // the strongholds, by node
        static bool mine = false;             // the player moved the cursor last
        static bool covered = false;          // a menu or a message was open over the map since the last thing said
        static std::string about;             // in a menu over the map: whose panel it is, as last said
        static std::string lastAround;        // what was around an empty spot, as last said

        Field f;
        if (!guest::usaDisc() || !readField(f))
            return;
        if (frame - last > 30 || frame < last) // another map, or back from a fight
            target.clear(), panel.clear(), doing.clear(), held.clear(), choosing = covered = mine = false, steady = rest = 0;
        if (g_arrived) // what is around an empty spot too, though nobody moved to it just now
            target.clear(), lastAround.clear(), choosing = false, mine = true;
        g_arrived = false;
        last = frame;
        constexpr uint32_t kL1 = 0x4, kR1 = 0x80, kL2 = 0x2, kR2 = 0x10, kJumps = kL1 | kR1 | kL2 | kR2;
        static uint32_t lastButtons = 0; // the controllers' buttons, a frame ago
        const uint32_t buttons = guest::held(), pressed = buttons & ~lastButtons;
        lastButtons = buttons;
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
                say.push_back({capital(it->second.name) + " is defeated.", false});
                it = doing.erase(it);
            }
            else
                ++it;
        for (const auto &[i, u] : f.units)
        {
            const auto was = doing.find(i);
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
                else if (u.state == 4 && state != 4)
                {
                    if (const Base *b = attacked(f, u))
                        say.push_back({u.name + " attacks " + baseName(*b) + ".", false});
                    else if (const Unit *e = facing(f, u))
                        say.push_back({u.name + " meets " + e->name + ".", false});
                }
                else if (u.state < 3 && state == 3 && u.destination == kNoNode)
                {
                    const std::string at = whereIs(f, u);
                    say.push_back({u.name + " has arrived." + (at.empty() ? "" : " " + at), false});
                }
            }
            doing[i] = {u.state, u.destination, u.name};
        }

        // The strongholds: the game's banners don't say which ("Allied stronghold has fallen!").
        for (const Base &b : f.bases)
        {
            const auto was = held.find(b.node);
            if (was == held.end())
            {
                held[b.node] = {b.ours, b.durability, 0};
                continue;
            }
            Held &h = was->second;
            const std::string name = which(b) + " stronghold";
            if (h.ours != b.ours)
                say.push_back({b.ours ? "The " + name + " is yours." : "The " + name + " is lost.", false});
            else if (b.ours && b.durability < h.durability)
            {
                if (h.attacked == 0 || f.clock - h.attacked > 600) // it loses some every second: once for an attack
                    say.push_back({"Your " + name + " is under attack.", false});
                h.attacked = f.clock;
            }
            h.ours = b.ours, h.durability = b.durability;
        }

        const uint32_t mode = u32(kRoute + 0x10);
        if (mode == 3) // MOVE: the route to a destination, along the roads
        {
            const uint32_t end = u32(kRoute + 0x20);
            mine = false;
            if (end >= 1000)
                return;
            // L1 and R1: our units and strongholds, as the game's own L1 and R1 on the open map; L2 and R2 the enemy's (the game
            // does nothing with them here). Cross is left to the player.
            static uint32_t picked[2] = {kNoNode, kNoNode}; // what was last jumped to, enemy and ours
            if (!choosing)
                picked[0] = picked[1] = kNoNode;
            if (const uint32_t press = pressed & kJumps; quiet && press != 0)
            {
                const bool ours = (press & (kL2 | kR2)) == 0, back = (press & (ours ? kL1 : kL2)) != 0;
                const std::vector<Target> list = targets(f, u16(kRoute + 0x2C), ours);
                choosing = covered = true;
                routeEnd = routeSeen = end;
                if (list.empty())
                {
                    say.push_back({ours ? "Nothing else of yours to go to." : "Nothing of the enemy's to go to.", true});
                    return;
                }
                const auto was = std::find_if(list.begin(), list.end(), [&](const Target &t) { return t.what == picked[ours]; });
                const size_t count = list.size(), at = static_cast<size_t>(was - list.begin());
                const Target &to = list[was == list.end() ? (back ? count - 1 : 0) : (at + (back ? count - 1 : 1)) % count];
                picked[ours] = to.what;
                layRoute(f, to.route);
                routeEnd = routeSeen = to.node;
                std::string name, details;
                float x = 0, z = 0;
                if (to.what >= kBase)
                {
                    const Base &b = f.bases[to.what - kBase];
                    name = baseName(b), details = stateOf(b), x = b.x, z = b.z;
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
                say.push_back({capital(name) + ". Distance " + std::to_string(std::lround(far)) + ". " + details + through(f, to.route), true});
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
            mine = how == 1 && (mine || dpad()); // (1 too when the game brings it back, after a battle or MOVE)
        const std::string now = page.name + "|" + page.panel;
        steady = now == seen ? steady + 1 : 0;
        seen = now;
        std::string whose;
        if (f.panel != 0)
            whose = std::to_string(u32(f.panel + 0x54)) + ":" + std::to_string(u32(f.panel + 0x58));
        if (!quiet && !covered)
            panel.clear(), about = target; // the panel as the menu opens is no news, though the health changed since it was read
        covered = covered || !quiet;
        if (!quiet || steady < 3)
        {
            // In the Unit Menu, L1 and R1 turn the panel's pages.
            // A stronghold's menu lists the units in it, and the panel follows the row: after the row's name, which comes some
            // frames later. (On CLOSE the panel is the stronghold's again, as read before.)
            if (!quiet && !page.panel.empty() && whose != about)
            {
                if (steady < 12)
                    return;
                if (!whose.empty() && whose[0] == '1')
                    say.push_back({page.panel, false});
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
            if (kind == 1 && f.units.count(index))
            {
                const Unit &u = f.units[index];
                const std::string where = whereIs(f, u);
                text = (u.ours ? page.name : "Enemy, " + page.name) + ". " + page.panel + " " + where;
            }
            else if (kind == 2 && index < f.bases.size())
                text = capital(baseName(f.bases[index])) + ". " + page.panel + " " + insideOf(f.bases[index]);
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
            say.push_back({text, !justOrdered});
        if (opened != f.nodes)
        {
            opened = f.nodes;
            say.push_back({overview(f), false});
        }
    }
}
