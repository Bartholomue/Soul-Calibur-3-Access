// The engine's own keys (F2, F3, F5 to F12, Pause, fast forward): what they have done, in words; and its settings window
// (F2), the control with the focus. The recomp tells plugins of both (plugin.cpp), from the window's thread.
// Rules: docs/READING.md, "The engine's keys" and "The engine's settings window".
#pragma once

#include <cstdint>
#include <string>

namespace sc3a::engine
{
    // An event of the recomp's plugin interface (kind and text) as SC3A_WIN_* and its value; 0 for one we say nothing of.
    uint32_t event(const char *kind, const char *text, uint32_t &value);

    // What to say of it, "" for nothing. what: SC3A_WIN_*.
    std::string words(uint32_t what, uint32_t value, const std::string &text);

    // The settings window's control with the focus, as the recomp tells it when anything of it changes. part: "switch",
    // "checkbox", "choice" (a choice's button that isn't the chosen one), "selected", "previous", "next", "key", "button",
    // "slider", "radio", "section".
    struct Focus
    {
        std::string section, heading, label, value, part, description;
    };
    // What to say of it: what has changed since the last. interrupt: false for the first after the window opens, which
    // follows the words that it opened.
    std::string focus(const Focus &focus, bool &interrupt);
}
