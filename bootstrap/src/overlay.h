// What Soulcalibur III Access up to 0.8.3 added to the recomp's source (its "overlay": a file of ours compiled into the game,
// and the lines that called it), to be taken out again: since 0.8.4 Access is a plugin, and the source stays the release's own.
#pragma once

#include <string>

namespace boot::overlay
{
    // The files of the recomp that our lines were in.
    inline constexpr const char *kPatched[] = {"bozo/port/sc3_port.cpp", "bozo/port/sc3_2d.cpp", "bozo/sc3_settings.cpp",
                                               "BozoEngine/runtime/app/panel.cpp", "BozoEngine/runtime/app/settings_tabs.cpp"};

    // Takes it all out of <source>: the release's own files again, byte for byte. Nothing there: nothing is written. changed:
    // something was (a build follows). False and error set when a file could not be written.
    bool remove(const std::string &source, bool &changed, std::string &error);
}
