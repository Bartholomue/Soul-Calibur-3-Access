#include "competition.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace sc3a::competition
{
    namespace
    {
        bool near(float a, float b, float by) { return std::fabs(a - b) <= by; }

        bool startsWith(const std::string &s, const char *with) { return s.rfind(with, 0) == 0; }

        bool endsWith(const std::string &s, const std::string &with)
        {
            return s.size() >= with.size() && s.compare(s.size() - with.size(), with.size(), with) == 0;
        }

        std::string joined(const std::vector<std::string> &names)
        {
            std::string out;
            for (const std::string &n : names)
                out += (out.empty() ? "" : ", ") + n;
            return out;
        }

        std::string counted(int n, const char *one, const char *many)
        {
            return std::to_string(n) + " " + (n == 1 ? one : many);
        }

        // The page's big title (font 2).
        std::string titleOf(const std::vector<Text> &texts)
        {
            for (const Text &t : texts)
                if (t.font == 2 && t.y < 60.0f)
                    return t.text;
            return {};
        }

        // ---- the tournament: a bracket of eight, or the last four

        // The names are in a column on the left, the lines of the bracket beside them are pictures. Who is out is drawn
        // at alpha 0x20, the others at 0x7F. So the bracket is told from the names: a pair with both in is a match to
        // come, one with one in is decided, and the same again between the pairs' winners.
        constexpr uint32_t kOutAlpha = 0x40;

        struct Entry
        {
            std::string name;
            bool in = false, player = false;
        };

        struct Match
        {
            Entry a, b;
        };

        struct Half // a part of the bracket: the one left in it (when its matches are all decided), and its matches to come
        {
            Entry left;
            std::vector<Match> matches;
        };

        Half halfOf(const std::vector<Entry> &rows, size_t from, size_t to)
        {
            if (to - from == 1)
                return {rows[from].in ? rows[from] : Entry{}, {}};
            const size_t middle = from + (to - from) / 2;
            Half a = halfOf(rows, from, middle), b = halfOf(rows, middle, to), both;
            both.matches = a.matches;
            both.matches.insert(both.matches.end(), b.matches.begin(), b.matches.end());
            if (a.left.in && b.left.in)
                both.matches.push_back({a.left, b.left});
            else if (both.matches.empty())
                both.left = a.left.in ? a.left : b.left;
            return both;
        }

        void bracket(std::vector<Text> &texts, const std::string &title, Page &page)
        {
            static constexpr float eight[] = {80, 114, 146, 180, 226, 260, 292, 326}, four[] = {97, 163, 243, 309};
            std::string group;
            const Text *marker = nullptr; // "1P" (or "2P", by the controller), over the line that leaves the player's name
            for (Text &t : texts)
            {
                if (t.font == 1 && near(t.y, 31.0f, 6.0f))
                    group = t.text, t.taken = true;
                else if (t.font == 0 && (t.text == "1P" || t.text == "2P"))
                    marker = &t, t.taken = true;
            }
            const bool last = startsWith(title, "Final");
            std::vector<Entry> rows(last ? 4 : 8);
            bool any = false, playerHere = false;
            for (Text &t : texts)
                for (size_t k = 0; k < rows.size(); ++k)
                    if (t.font == 1 && !t.taken && near(t.y, last ? four[k] : eight[k], 8.0f))
                    {
                        rows[k] = {t.text, (t.rgba >> 24) >= kOutAlpha, marker != nullptr && near(marker->y + 10.0f, t.y, 8.0f)};
                        playerHere = playerHere || rows[k].player;
                        any = t.taken = true;
                    }
            page.focus = group;
            if (!any)
            {
                page.lines.push_back("No players yet");
                return;
            }
            const Half all = halfOf(rows, 0, rows.size());
            std::string own; // what there is to say of the player
            for (const Match &m : all.matches)
                if (m.a.player || m.b.player)
                    own = "Next match: " + m.a.name + " against " + m.b.name;
                else
                    page.lines.push_back(m.a.name + " against " + m.b.name);
            if (all.left.in)
            {
                const std::string won = all.left.name + (last ? " wins the tournament" : " wins the group");
                if (all.left.player)
                    own = won;
                else
                    page.lines.push_back(won);
            }
            if (playerHere && own.empty())
                for (const Entry &e : rows)
                    if (e.player)
                        own = e.name + (e.in ? " goes through" : " is out"); // the others' matches are still to be decided
            if (!own.empty())
                page.focus += (page.focus.empty() ? "" : ". ") + own;
        }

        // ---- the league: who beat whom, and two matches of the list under it

        void chart(std::vector<Text> &texts, Page &page)
        {
            // The list: "2nd Match" over "Player   VS   CUTIEPIE", twice, the first the one selected. "Next Match" stands
            // over it while that is the match to come; "1P" or "2P" is over the player's name there.
            std::string count;
            bool next = false;
            const Text *marker = nullptr;
            struct Line
            {
                std::string match, left, right;
            } lines[2];
            for (Text &t : texts)
            {
                if (t.font == 0 && (t.text == "1P" || t.text == "2P"))
                    marker = &t, t.taken = true;
                if (t.font != 1)
                    continue;
                if (near(t.y, 300.0f, 6.0f))
                {
                    next = next || t.text == "Next Match";
                    if (startsWith(t.text, "Match "))
                        count = t.text;
                }
                for (int k = 0; k < 2; ++k)
                {
                    const float y = 322.0f + 42.0f * static_cast<float>(k);
                    if (near(t.y, y, 6.0f) && endsWith(t.text, "Match"))
                        lines[k].match = t.text;
                    else if (near(t.y, y + 17.0f, 6.0f) && t.text != "VS")
                        (t.x < 200.0f ? lines[k].left : lines[k].right) = t.text;
                }
                t.taken = true;
            }
            const auto against = [](const Line &l) { return l.left + " against " + l.right; };
            if (!lines[0].left.empty() && !lines[0].right.empty())
                page.focus = (next && count.size() > 6 ? "Next match, " + count.substr(6) : count) + ": " + against(lines[0]);
            if (!next)
                return; // looking through the list: the match is enough
            if (!lines[1].left.empty() && !lines[1].right.empty())
                page.lines.push_back("Then " + lines[1].match + ": " + against(lines[1]));

            // The table: numbered rows 26 pixels apart from y 90, the same numbers as columns 30 pixels apart from x 331;
            // "W" or "L" of the row's player against the column's. The player's row is said; the ranking has the others'.
            if (marker == nullptr)
                return;
            const std::string player = marker->x < 320.0f ? lines[0].left : lines[0].right;
            std::string names[8], results[8];
            int own = -1;
            for (const Text &t : texts)
            {
                const int row = static_cast<int>(std::lround((t.y - 90.0f) / 26.0f));
                if (t.font != 1 || row < 0 || row >= 8 || !near(t.y, 90.0f + 26.0f * static_cast<float>(row), 4.0f) || t.x < 110.0f)
                    continue;
                if (t.x < 315.0f)
                {
                    names[row] = t.text;
                    if (t.text == player && own < 0)
                        own = row;
                }
            }
            if (own < 0)
                return;
            std::vector<std::string> won, lost;
            for (const Text &t : texts)
            {
                const int column = static_cast<int>(std::lround((t.x - 330.0f) / 30.3f));
                if (t.font == 1 && t.x >= 315.0f && column >= 0 && column < 8 && near(t.y, 91.0f + 26.0f * static_cast<float>(own), 4.0f))
                    results[column] = t.text;
            }
            for (int k = 0; k < 8; ++k)
                if (results[k] == "W")
                    won.push_back(names[k]);
                else if (results[k] == "L")
                    lost.push_back(names[k]);
            if (!won.empty() || !lost.empty())
                page.lines.push_back(player + (won.empty() ? "" : " won against " + joined(won)) +
                                     (lost.empty() ? "" : (won.empty() ? " lost to " : ", lost to ") + joined(lost)));
            page.lines.push_back("Right: League Ranking"); // drawn at the top with an arrow
        }

        // Rows of five columns from y 135, 30 pixels apart: "1st", the name, "W:1", "L:0", "100.0%" (of the battles won).
        void ranking(std::vector<Text> &texts, Page &page)
        {
            struct Row
            {
                std::string rank, name, won, lost, battles;
            } rows[8];
            for (Text &t : texts)
            {
                if (t.font != 1)
                    continue;
                t.taken = true; // the columns' headings too, and "League Chart", the page beside this one
                const int k = static_cast<int>(std::lround((t.y - 135.0f) / 30.0f));
                if (k < 0 || k >= 8 || t.y < 125.0f)
                    continue;
                if (startsWith(t.text, "W:"))
                    rows[k].won = t.text.substr(2);
                else if (startsWith(t.text, "L:"))
                    rows[k].lost = t.text.substr(2);
                else if (endsWith(t.text, "%"))
                    rows[k].battles = t.text;
                else
                    (t.x < 130.0f ? rows[k].rank : rows[k].name) = t.text;
            }
            for (const Row &r : rows)
                if (!r.name.empty())
                    page.lines.push_back(r.rank + " " + r.name + ", " + counted(std::atoi(r.won.c_str()), "win", "wins") + ", " +
                                         counted(std::atoi(r.lost.c_str()), "loss", "losses") + ", " + r.battles +
                                         (&r == rows ? " of battles won" : ""));
        }

        // ---- the bonus after a competition

        // "Wins   Result   Bonus" over "7 Wins   1st   18900 Gold", the championships in a row and the total with their
        // gold, and the player's record in all. The gold is "0 Gold" for half a second, then counts up, first to what the wins
        // give, where it rests for two seconds, then with the prize: left out until all of it is there.
        void bonus(std::vector<Text> &texts, Page &page, int whole)
        {
            std::string competition, wins, result, gold, championships, more, total, records[4];
            static const char *const names[] = {"Match Records", "Match Win Ratio", "Battle Records", "Battle Win Ratio"};
            for (Text &t : texts)
            {
                if (t.font == 2 && t.text == "Fight Record")
                    t.taken = true;
                if (t.font != 1)
                    continue;
                t.taken = true;
                if (near(t.y, 56.0f, 6.0f))
                    competition = t.text;
                else if (near(t.y, 115.0f, 6.0f))
                    (t.x < 200.0f ? wins : t.x < 400.0f ? result : gold) = t.text;
                else if (near(t.y, 146.0f, 6.0f))
                    (t.x < 400.0f ? championships : more) = t.text;
                else if (near(t.y, 176.0f, 6.0f) && t.x >= 400.0f)
                    total = t.text;
                for (size_t k = 0; k < 4; ++k) // ": Wins: 7" and "Losses: 0" beside "Match Records"
                    if (near(t.y, 258.0f + 30.0f * static_cast<float>(k), 6.0f) && t.x >= 200.0f)
                        records[k] += startsWith(t.text, ": ") ? t.text.substr(2) : ", " + t.text;
            }
            const std::string none = "0 Gold";
            if (!total.empty())
                page.total = std::atoi(total.c_str());
            const bool settled = whole > 0 ? page.total >= whole : std::atoi(wins.c_str()) == 0 || gold != none;
            if (!competition.empty())
                page.lines.push_back(competition);
            if (!wins.empty())
                page.lines.push_back(wins + ", Result: " + result);
            if (!championships.empty())
                page.lines.push_back(championships + (more.empty() || more == none || !settled ? "" : ", " + more));
            for (size_t k = 0; k < 4; ++k)
                if (!records[k].empty())
                    page.lines.push_back(std::string(names[k]) + ": " + records[k]);
            if (settled && !gold.empty() && !total.empty())
                page.lines.push_back("Bonus: " + gold + ". Total: " + total);
        }
    }

    bool menuRow(const Text &t) { return t.font == 1 && (near(t.y, 185.0f, 6.0f) || near(t.y, 252.0f, 6.0f)); }

    Page read(std::vector<Text> &texts, int whole)
    {
        Page page;
        for (Text &t : texts)
            t.hint = t.font < 0 && t.x >= 380.0f && t.y >= 380.0f;
        const std::string title = titleOf(texts);
        if (endsWith(title, " Tournament"))
            bracket(texts, title, page);
        else if (title == "League Chart")
            chart(texts, page);
        else if (title == "League Ranking")
            ranking(texts, page);
        else if (title == "Competition Bonus")
            bonus(texts, page, whole);
        else if (title.empty() || title == "World Competition")
        {
            // The schedule of the twelve rounds ("Round 3", "Africa 1st Stage", ...) slides across both menus for ever.
            Text *round = nullptr, *stage = nullptr; // "Round : 1/12" over "North America 1st Stage": one heading
            for (Text &t : texts)
            {
                t.taken = t.font == 0 && near(t.y, 92.0f, 3.0f);
                if (t.font == 1 && near(t.y, 16.0f, 6.0f) && startsWith(t.text, "Round : "))
                    round = &t;
                else if (t.font == 1 && near(t.y, 48.0f, 6.0f))
                    stage = &t;
            }
            if (round != nullptr && stage != nullptr)
            {
                page.title = "Round " + round->text.substr(8) + ", " + stage->text;
                round->taken = stage->taken = true;
            }
        }
        return page;
    }
}
