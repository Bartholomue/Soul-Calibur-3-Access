// What of the last lines was probably heard, for the log: a screen reader doesn't say how far it has come, so it is reckoned from their length.
// Times are in seconds, from any clock.
#pragma once

#include <algorithm>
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
                if (now < (l.from + l.to) / 2.0)
                    m_lost.push_back(l.text);
                out.push_back((now >= l.from ? when : std::string("not begun: ")) + start(l.text));
            }
            m_lines.clear();
            if (m_lost.size() > 32)
                m_lost.erase(m_lost.begin(), m_lost.end() - 32);
            return out;
        }

        // Nothing is being said, or waiting.
        bool idle(double now) const { return m_lines.empty() || m_lines.back().to <= now; }

        // Whether this line was cut off before half of it was said. Asked once: it is forgotten then.
        bool lost(const std::string &text)
        {
            const auto at = std::find(m_lost.begin(), m_lost.end(), text);
            if (at == m_lost.end())
                return false;
            m_lost.erase(at);
            return true;
        }

    private:
        struct Line
        {
            std::string text;
            double from, to;
        };
        std::vector<Line> m_lines;
        std::vector<std::string> m_lost;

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
