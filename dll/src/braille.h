// What a braille display shows: speech::say's lines, sent to it by speech.cpp's thread alongside the speech.
// A braille message replaces the one before it, so a line appended straight after another (a menu item's description,
// the same frame or nearly) joins it: the display then begins with the item. A line that interrupts, or comes later,
// starts it again. Times are in frames: the game's, or (the bootstrapper, which has none) the clock's at 60 to a second.
// Unit tested by tests/braille_test.cpp.
#pragma once

#include <string>

namespace sc3a::speech
{
    class Braille
    {
    public:
        // How long after a display's first line another appended line still joins it.
        static constexpr double kJoinFrames = 30.0;

        // The display's text with this line said.
        const std::string &said(const std::string &text, bool interrupt, double frame)
        {
            if (interrupt || m_text.empty() || frame - m_since > kJoinFrames)
            {
                m_text = text;
                m_since = frame;
            }
            else
                m_text += " " + text;
            return m_text;
        }

    private:
        std::string m_text;
        double m_since = 0.0;
    };
}
