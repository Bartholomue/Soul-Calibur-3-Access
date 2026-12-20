// What of the last lines was probably heard, for the log: a screen reader doesn't say how far it has come, so it is reckoned from their length.
// Times are in seconds, from any clock.
#pragma once

#include <cstdio>
#include <string>
#include <vector>

namespace sc3a::speech
{
    class Heard
    {
    public:
        // A fast listener's speed: a slower one hears less than this says, never more.
        static constexpr double kBytesPerSecond = 30.0;

        void said(const std::string &text, double now)
        {
            while (!m_lines.empty() && m_lines.front().to <= now)
                m_lines.erase(m_lines.begin());
            const double from = m_lines.empty() ? now : m_lines.back().to;
            m_lines.push_back({text, from, from + static_cast<double>(text.size()) / kBytesPerSecond});
        }

        // Speech stops now: the lines that had not been said to their end, "after 0.35 s: Kafziel 1P" or "not begun: ...".
        std::vector<std::string> cut(double now)
        {
            std::vector<std::string> out;
            for (const Line &l : m_lines)
            {
                if (l.to <= now)
                    continue;
                char when[32];
                std::snprintf(when, sizeof when, "after %.2f s: ", now - l.from);
                out.push_back((now >= l.from ? when : std::string("not begun: ")) + start(l.text));
            }
            m_lines.clear();
            return out;
        }

    private:
        struct Line
        {
            std::string text;
            double from, to;
        };
        std::vector<Line> m_lines;

        // The whole line is above in the log. Never half a UTF-8 character.
        static std::string start(const std::string &text)
        {
            size_t n = 50;
            if (text.size() <= n)
                return text;
            while (n > 0 && (static_cast<unsigned char>(text[n]) & 0xC0) == 0x80)
                --n;
            return text.substr(0, n) + "...";
        }
    };
}
