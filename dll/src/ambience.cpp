#include "ambience.h"
#include "guest.h"
#include "settings.h"

#include <algorithm>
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
        constexpr uint32_t kTask = 0x616A34;      // the stage previews' own fade of this group: its task (0: none), and in it
        constexpr uint32_t kDone = 0x40, kTo = 0x50, kBy = 0x54, kFrames = 0x58; // the frames gone, where it ends (1: kLoudest), its step, all its frames
        constexpr float kLoudest = 0.9f;  // what the game sets, and every fade in goes to
        constexpr int kSure = 120; // frames
        constexpr float kSilent = 1e-6f;  // not 0, which the game sets too

        float at(float right, int volume) { return volume == 0 ? kSilent : right * static_cast<float>(volume) / settings::kVolumeDefault; }

        // A volume that only we set, at rest: ours of before, or of another session, in a save state. The game itself rests at 0 or kLoudest.
        bool ours(float found)
        {
            for (int v = 0; v <= settings::kVolumeMost; ++v)
                if (v != settings::kVolumeDefault && std::fabs(found - at(kLoudest, v)) < (v == 0 ? 1e-8f : 1e-5f))
                    return true;
            return false;
        }

        void correct(int volume, bool newFrame)
        {
            static float right = 0.0f, last = -1.0f; // what the volume is without us; what we wrote (below 0: nothing)
            static bool known = false;
            static int still = 0; // frames that a volume only we set has been there, which we didn't
            if (!guest::usaDisc())
                return;
            const float found = guest::f32(kVolume);
            const uint32_t task = guest::u32(kTask);
            // The game fades it by its own hand too, as the stage select closes, and passes 0.225, ours at 3: a small step from where it was is the game's.
            const bool fading = task != 0 || guest::u8(kState) == kFading, step = right > 0.06f && right < kLoudest - 0.01f && std::fabs(found - right) < 0.05f,
                       strange = !fading && found != last && !step && ours(found);
            still = strange ? still + (newFrame ? 1 : 0) : 0;
            if (!fading && volume == settings::kVolumeDefault && last < 0.0f && still < kSure)
                return; // the game's own, whatever it is
            // Where a fade should be by now is worked out: each adds its steps to the volume it finds, which we have changed.
            if (task != 0)
            {
                const int frames = guest::read<int32_t>(task + kFrames), left = std::max(0, frames - guest::read<int32_t>(task + kDone));
                right = kLoudest * (guest::f32(task + kTo) - guest::f32(task + kBy) * static_cast<float>(left));
                known = frames >= 0 && frames <= 3600 && left <= frames;
            }
            else if (fading)
            {
                const int left = guest::read<int32_t>(kLeft);
                right = guest::f32(kTarget) - guest::f32(kStep) * static_cast<float>(left);
                known = left >= 0 && left <= 3600;
            }
            else if (strange)
            {
                if (still < kSure) // (a fade that was broken off can leave one too)
                    return;
                right = kLoudest, known = true;
            }
            else if (found != last)
                right = found, known = true;
            if (!known || !std::isfinite(right) || (fading && volume == settings::kVolumeDefault && last < 0.0f))
                return;
            right = std::clamp(right, 0.0f, kLoudest);
            const float wanted = at(right, volume);
            if (std::fabs(found - wanted) > 1e-7f)
                guest::write(kVolume, wanted);
            last = volume == settings::kVolumeDefault ? -1.0f : guest::f32(kVolume); // (the game's own again: left alone from now on)
        }
    }

    void frame(int volume) { correct(volume, true); }
    void again(int volume) { correct(volume, false); }
}
