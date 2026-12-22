// Whether this PC keeps up with the game, for the log (the user's wish, 2026-12-22): what is said is timed in the game's frames, so on a
// slow PC it all comes later, and a player's report then shows why. The game counts 60 ticks a second at full speed, whatever the frames it draws
// (docs/GAME.md: 2 to a frame in the endings).
#pragma once

#include <cstdint>

namespace sc3a
{
    class Pace
    {
    public:
        enum class News { None, Slow, StillSlow, Recovered };

        // Each frame: how many ticks it is, and this PC's clock. What to write down, the ticks a second then in rate().
        News frame(float ticks, uint64_t ms)
        {
            constexpr uint64_t kWindow = 5000, kPause = 1000, kAgain = 60000; // milliseconds
            constexpr float kFull = 57.0f;                                     // 60, less 5 in a hundred
            if (m_last == 0 || ms < m_last || ms - m_last >= kPause) // paused, a file loading: not measured
                m_from = ms, m_ticks = 0;
            else
                m_ticks += ticks;
            m_last = ms;
            if (ms - m_from < kWindow)
                return News::None;
            m_rate = m_ticks * 1000.0f / static_cast<float>(ms - m_from);
            m_from = ms, m_ticks = 0;
            if (m_rate >= kFull)
            {
                const bool was = m_slow;
                m_slow = false;
                return was ? News::Recovered : News::None;
            }
            if (m_slow && ms - m_said < kAgain)
                return News::None;
            const bool was = m_slow;
            m_slow = true, m_said = ms;
            return was ? News::StillSlow : News::Slow;
        }

        float rate() const { return m_rate; }

    private:
        uint64_t m_last = 0, m_from = 0, m_said = 0;
        float m_ticks = 0, m_rate = 0;
        bool m_slow = false;
    };
}
