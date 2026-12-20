#include "ambience.h"
#include "guest.h"

#include <cmath>

namespace sc3a::ambience
{
    namespace
    {
        constexpr uint32_t kGroup = 0x642438;   // nuSound's record of group 11, which plays nothing but the stages' ambience
        constexpr uint32_t kVolume = kGroup + 4;
        constexpr uint32_t kState = kGroup + 0xC; // a byte: 2 while it fades
        constexpr uint32_t kLeft = kGroup + 0x10; // the fade's frames to go, where it ends, and its step a frame
        constexpr uint32_t kTarget = kGroup + 0x14;
        constexpr uint32_t kStep = kGroup + 0x18;
        constexpr uint8_t kFading = 2;
        constexpr float kLoudest = 0.9f;  // what the game sets, and every fade in goes to
        constexpr float kSilent = 1e-6f;  // not 0, which the game sets too: anything else there is the game's
    }

    void frame(bool audible)
    {
        static float right = 0.0f; // what the volume is without us, for when the option is turned on again
        static bool known = false;
        if (!guest::usaDisc())
            return;
        const float found = guest::f32(kVolume);
        if (guest::u8(kState) == kFading)
        {
            // (where the fade should be by now: the steps are added to the volume, which we have made silent)
            const int left = guest::read<int32_t>(kLeft);
            right = guest::f32(kTarget) - guest::f32(kStep) * static_cast<float>(left);
            known = left >= 0 && left <= 3600;
        }
        else if (found != kSilent)
            right = found, known = true;
        if (!known || !std::isfinite(right))
            return;
        right = right < 0.0f ? 0.0f : right > kLoudest ? kLoudest : right;
        if (audible && found != kSilent)
            return; // the game's own, whatever it is
        const float wanted = audible ? right : kSilent;
        if (std::fabs(found - wanted) > 1e-7f)
            guest::write(kVolume, wanted);
    }
}
