#include "sounds.h"
#include "guest.h"
#include "settings.h"
#include "speech.h"

#include <deque>
#include <string>

namespace sc3a::sounds
{
    namespace
    {
        constexpr uint32_t kPlaySystemSound = 0x2AB540; // a0 the sound's number, f12 left to right (-1 to 1)

        std::deque<Sound> g_waiting; // the game's thread only
    }

    void play(Sound sound)
    {
        if (!guest::usaDisc() || !settings::on(settings::UiSounds))
            return;
        g_waiting.push_back(sound);
        speech::note("sound " + std::to_string(static_cast<int>(sound)));
    }

    bool next(Sc3aCall &call)
    {
        if (g_waiting.empty())
            return false;
        call.address = kPlaySystemSound;
        call.a[0] = static_cast<uint32_t>(g_waiting.front());
        g_waiting.pop_front();
        return true;
    }
}
