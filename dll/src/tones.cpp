#include "tones.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdint>
#include <utility>

namespace sc3a::tones
{
    namespace
    {
        constexpr double kPi = 3.14159265358979323846;
        constexpr size_t kMostDelay = 160;  // samples: more than a head is wide, at any rate a device has
        constexpr double kPitch[] = {130.81, 261.63, 523.25}; // C3, C4, C5: Low, Mid, High
        constexpr double kFifth = 1.498307;

        // How loud a pitch is to the ear against 1000 Hz (the A curve).
        double ear(double f)
        {
            const double q = f * f;
            return 1.2589 * (12194.0 * 12194.0 * q * q) /
                   ((q + 20.6 * 20.6) * std::sqrt((q + 107.7 * 107.7) * (q + 737.9 * 737.9)) * (q + 12194.0 * 12194.0));
        }

        double dice(uint32_t &seed) // -1 to 1
        {
            seed ^= seed << 13, seed ^= seed >> 17, seed ^= seed << 5;
            return seed / 2147483648.0 - 1.0;
        }

        // In place; the size is a power of two.
        void fourier(std::vector<std::complex<double>> &a)
        {
            const size_t n = a.size();
            for (size_t i = 1, j = 0; i < n; ++i)
            {
                size_t bit = n >> 1;
                for (; j & bit; bit >>= 1)
                    j ^= bit;
                j ^= bit;
                if (i < j)
                    std::swap(a[i], a[j]);
            }
            for (size_t length = 2; length <= n; length <<= 1)
            {
                const std::complex<double> turn = std::polar(1.0, -2.0 * kPi / static_cast<double>(length));
                for (size_t i = 0; i < n; i += length)
                {
                    std::complex<double> w = 1.0;
                    for (size_t k = 0; k < length / 2; ++k, w *= turn)
                    {
                        const std::complex<double> u = a[i + k], v = a[i + k + length / 2] * w;
                        a[i + k] = u + v, a[i + k + length / 2] = u - v;
                    }
                }
            }
        }

        // What a note is like: one wave swings the pitch of another (frequency modulation), and swings it less as the note dies away, as a struck or
        // plucked thing loses its brightness first. ratio: the swinging wave's pitch against the note's (whole: in tune; 2: hollow; else like a drum or a bell).
        struct Timbre
        {
            double ratio, index;  // index: how bright as it begins
            double attack, decay; // seconds to come in; how far it has died away at its end (3: to a twentieth)
        };

        class Sound
        {
        public:
            explicit Sound(int rate) : m_rate(rate), m_samples(static_cast<size_t>(tones::kLongest * rate)) {}

            void note(double start, double length, double from, double to, double level, const Timbre &t)
            {
                const size_t first = static_cast<size_t>(start * m_rate), count = static_cast<size_t>(length * m_rate);
                double phase = 0.0;
                for (size_t i = 0; i < count && first + i < m_samples.size(); ++i)
                {
                    const double at = static_cast<double>(i) / m_rate, part = at / length;
                    const double fall = std::exp(-t.decay * part);
                    m_samples[first + i] += level * shape(at, length, t.attack) * fall * std::sin(phase + t.index * fall * std::sin(phase * t.ratio));
                    phase += 2.0 * kPi * from * std::pow(to / from, part) / m_rate;
                }
            }

            // Noise about a pitch that moves: air.
            void air(double start, double length, double from, double to, double level, double attack, double width)
            {
                const size_t first = static_cast<size_t>(start * m_rate), count = static_cast<size_t>(length * m_rate);
                uint32_t seed = 2463534242u;
                double one = 0.0, two = 0.0;
                for (size_t i = 0; i < count && first + i < m_samples.size(); ++i)
                {
                    const double at = static_cast<double>(i) / m_rate, part = at / length;
                    const double g = std::tan(kPi * from * std::pow(to / from, part) / m_rate);
                    const double band = (g * (dice(seed) - two) + one) / (1.0 + g * (g + width));
                    const double low = two + g * band;
                    one = 2.0 * band - one, two = 2.0 * low - two;
                    m_samples[first + i] += level * shape(at, length, attack) * width * band;
                }
            }

            // As loud to the ear as the others, and to be heard over a fight (docs/READING.md); the highest pitches, which tire the ear, softened.
            std::vector<float> done()
            {
                constexpr double kLoudness = 0.058, kTop = 0.8, kSoft = 5500.0;
                const double keep = 1.0 - std::exp(-2.0 * kPi * kSoft / m_rate);
                double held = 0.0, peak = 0.0;
                for (double &s : m_samples)
                    held += keep * (s - held), s = held, peak = std::max(peak, std::fabs(s));
                size_t size = 1;
                while (size < m_samples.size() * 2)
                    size <<= 1;
                std::vector<std::complex<double>> waves(size);
                std::copy(m_samples.begin(), m_samples.end(), waves.begin());
                fourier(waves);
                double power = 0.0; // as the ear weighs it
                for (size_t k = 1; k < size / 2; ++k)
                {
                    const double weight = ear(static_cast<double>(k) * m_rate / static_cast<double>(size));
                    power += 2.0 * std::norm(waves[k]) * weight * weight;
                }
                power /= static_cast<double>(size) * m_rate;
                if (peak <= 0.0 || power <= 0.0)
                    return {};
                const double gain = std::min(kTop / peak, kLoudness / std::sqrt(power));
                std::vector<float> out;
                out.reserve(m_samples.size());
                for (const double s : m_samples)
                    out.push_back(static_cast<float>(s * gain));
                while (!out.empty() && std::fabs(out.back()) < 1e-6f)
                    out.pop_back();
                return out;
            }

        private:
            // In and out along a curve, so that neither end clicks.
            static double shape(double at, double length, double attack)
            {
                const double release = std::min(0.02, length * 0.35);
                const auto curve = [](double x) { return x >= 1.0 ? 1.0 : x <= 0.0 ? 0.0 : 0.5 - 0.5 * std::cos(kPi * x); };
                return curve(at / attack) * curve((length - at) / release);
            }

            int m_rate;
            std::vector<double> m_samples;
        };
    }

    std::vector<float> make(int tone, int rate)
    {
        if (tone < 0 || tone >= Tones || goesOn(tone) || rate < 8000)
            return {};
        Sound s(rate);
        constexpr Timbre kBell = {3.0, 1.1, 0.002, 3.0};
        const auto bell = [&](double start, double length, double f) {
            s.note(start, length, f, f, 1.0, kBell);
            s.note(start, length, f * 2.0, f * 2.0, 0.25, {1.0, 0.0, 0.002, 4.0});
        };
        if (tone < Grab || unblockable(tone))
        {
            // One that can't be guarded is the same sound in three voices, a diminished chord on its height's note: nothing else here is one.
            constexpr double kChord[] = {1.0, 1.189207, 1.414214};
            const int attack = unblockable(tone) ? tone - Unblockable : tone, voices = unblockable(tone) ? 3 : 1, height = attack % 3;
            // The lower a note, the more it needs above it to be heard at all.
            const double bright = height == Low ? 2.6 : height == Mid ? 1.2 : 0.8;
            for (int voice = 0; voice < voices; ++voice)
            {
                const double f = kPitch[height] * kChord[voice];
                if (attack < Vertical)
                {
                    s.note(0.0, 0.085, f, f, 1.0, {1.0, 0.9 * bright, 0.009, 1.1});
                    s.note(0.0, 0.085, f * 2.0, f * 2.0, 0.3, {1.0, 0.0, 0.012, 1.5});
                }
                else if (attack < Kick)
                {
                    // One hard, solid note: hollow and full from its first moment, where a horizontal is soft and breathes. In a chord it is less bright, or the voices blur.
                    s.note(0.0, 0.105, f, f, 1.0, {2.0, 2.3 * (voices > 1 ? 0.6 : 1.0) * bright, 0.001, 0.7});
                    s.note(0.0, 0.05, f * 4.0, f * 4.0, 0.2 / voices, {1.0, 0.0, 0.001, 4.0});
                }
                else // one thump: struck, out of tune with itself and falling, where a horizontal comes in softly and stays
                    s.note(0.0, 0.09, f * 1.6, f, 1.0, {1.41, 1.5 * bright, 0.0015, 2.6});
            }
            if (attack < Vertical)
                s.air(0.0, 0.085, kPitch[height] * 5.0, kPitch[height] * 3.0, 0.35, 0.015, 0.7);
            else if (attack < Kick) // the blow it begins with
                s.air(0.0, 0.006, 2400.0, 1600.0, 0.6, 0.0008, 1.0);
            else
                s.air(0.0, 0.012, 1800.0, 900.0, 0.5, 0.001, 1.0);
            return s.done();
        }
        switch (tone)
        {
        case Grab: // a note and its fifth, rising together
            s.note(0.0, 0.107, 330.0, 880.0, 1.0, {2.0, 0.8, 0.006, 0.4});
            s.note(0.0, 0.107, 330.0 * kFifth, 880.0 * kFifth, 0.35, {1.0, 0.3, 0.01, 0.4});
            break;
        case Health75: bell(0.0, 0.12, 1046.5); break;
        case Health50:
            bell(0.0, 0.06, 1046.5);
            bell(0.055, 0.07, 784.0);
            break;
        case Health25:
            bell(0.0, 0.045, 1046.5);
            bell(0.04, 0.045, 784.0);
            bell(0.08, 0.045, 587.3);
            break;
        case Health5:
            for (int i = 0; i < 6; ++i)
                bell(i * 0.02, 0.022, i % 2 == 0 ? 1396.9 : 988.0);
            break;
        case WindUp: s.air(0.0, 0.09, 500.0, 2200.0, 1.0, 0.03, 0.9); break;
        case Crouch: // pure and high: a grab's rise is longer, low and hollow
            s.note(0.0, 0.055, 1500.0, 800.0, 1.0, {1.0, 0.2, 0.005, 0.8});
            break;
        case Stand: s.note(0.0, 0.055, 800.0, 1500.0, 1.0, {1.0, 0.2, 0.005, 0.8}); break;
        case TickLying:
        case TickCrouching:
        case TickStanding:
        case TickInAir: // struck wood: over at once, with a click before it. The lower, the more above it, to be heard at all.
        {
            const int up = tone - TickLying;
            const double f = kPitch[Low] / 2.0 * std::pow(2.0, up);
            s.note(0.0, 0.045, f, f, 1.0, {1.0, 4.0 - up, 0.001, 3.5});
            s.air(0.0, 0.005, 2600.0, 1800.0, 0.35, 0.001, 1.0);
            break;
        }
        case OutLying:
        case OutCrouching:
        case OutStanding:
        case OutInAir:
        {
            std::vector<float> tick = make(tone - OutLying + TickLying, rate);
            std::reverse(tick.begin(), tick.end());
            return tick;
        }
        case Fuse:
        case Fuse + 1:
        case Fuse + 2:
        case Fuse + 3: // as of a clock: a single dry click, all noise (the user, 2026-12-25). No note, which could pass for an attack's; brighter the less is left
        {
            const double f = 1300.0 * std::pow(2.0, (tone - Fuse) * 0.5);
            s.air(0.0, 0.014, f * 1.3, f * 0.8, 1.0, 0.0006, 1.4);
            break;
        }
        case Contact:
        case Siege:
        case Assault: // blades that meet, twice: out of tune with themselves, and most of it over 1700 Hz, where speech has little (docs/READING.md)
        {
            constexpr double kFirst = 1760.0; // of all three: the second strike tells them apart
            const double second = tone == Siege ? kFirst / 2.0 : tone == Assault ? kFirst * 2.0 : 2349.3;
            for (const auto &[start, length, f] : {std::array<double, 3>{0.0, 0.055, kFirst}, {0.055, 0.07, second}})
            {
                s.note(start, length, f, f, 1.0, {1.41, 2.2, 0.001, 2.2});
                s.note(start, length, f * 2.76, f * 2.76, 0.35, {1.0, 0.0, 0.001, 3.0});
                s.air(start, 0.006, 4500.0, 3000.0, 0.8, 0.0005, 1.0);
            }
            break;
        }
        case Arrival: // a bar of a marimba: its note and the one two octaves up that such a bar has, which is over at once
        {
            constexpr double kBar = 392.0;
            s.note(0.0, 0.07, kBar, kBar, 1.0, {1.0, 0.0, 0.003, 3.2});
            s.note(0.0, 0.025, kBar * 4.0, kBar * 4.0, 0.3, {1.0, 0.0, 0.002, 4.0});
            std::vector<float> tap = s.done();
            for (float &x : tap)
                x *= 0.5f;
            return tap;
        }
        case Ping: // a major chord: full. One strike to the ear, but not quite at once, or they peak together and come out softer than the others
            for (const auto &[start, f] : {std::pair{0.0, 1046.5}, {0.004, 1318.5}, {0.008, 1568.0}})
                bell(start, 0.12 - start, f);
            break;
        default: return make(tone - Ping75 + Health75, rate);
        }
        return s.done();
    }

    const char *name(int tone)
    {
        static constexpr const char *kNames[Tones] = {
            "low horizontal", "mid horizontal", "high horizontal", "low vertical", "mid vertical", "high vertical",
            "low kick", "mid kick", "high kick", "grab", "unblockable low horizontal", "unblockable mid horizontal", "unblockable high horizontal",
            "unblockable low vertical", "unblockable mid vertical", "unblockable high vertical", "unblockable low kick", "unblockable mid kick", "unblockable high kick", "health 75", "health 50", "health 25", "health 5", "wind-up", "crouch", "stand", "ping, over 75", "ping, 75", "ping, 50", "ping, 25", "ping, 5", "grab range, lying", "grab range, crouching", "grab range, standing", "grab range, in the air",
            "out of grab range, lying", "out of grab range, crouching", "out of grab range, standing", "out of grab range, in the air",
            "fuse 100", "fuse 75", "fuse 50", "fuse 25", "contact", "stronghold attacked", "attacking a stronghold", "arrival",
            "ring edge", "wall"};
        return tone >= 0 && tone < Tones ? kNames[tone] : "?";
    }

    void Voice::grow(size_t count)
    {
        const double in = static_cast<double>(whole) / kLoopSample / 8.0, out = in * 2.0; // an eighth of a second, and a quarter
        for (count = std::min(count, whole); samples.size() < count;)
        {
            const double i = static_cast<double>(samples.size());
            samples.push_back(static_cast<float>(going->raw() * std::min({1.0, i / in, (static_cast<double>(whole) - i) / out})));
        }
    }

    float Voice::ear(int which)
    {
        if (going)
            grow(at + 1);
        const size_t late = delay[which];
        return at >= late && at - late < samples.size() ? samples[at - late] * gain[which] : 0.0f;
    }

    bool Voice::over() const { return at >= (going ? whole : samples.size()) + std::max(delay[0], delay[1]); }

    void Voice::end(int rate)
    {
        const size_t fade = static_cast<size_t>(rate) / 100;
        if (going)
            grow(at + fade + 1), going.reset();
        if (at >= samples.size() || samples.size() - at <= fade)
            return;
        samples.resize(at + fade);
        for (size_t i = 0; i < fade; ++i)
            samples[at + i] *= 1.0f - static_cast<float>(i) / static_cast<float>(fade);
    }

    Voice placed(int tone, const std::vector<float> &samples, Place place, int rate)
    {
        constexpr double kPingSteps = 7.0, kBendSteps = 5.0; // half tones, at the most (3 passed for no bend at all: the user, 2026-12-22)
        const double side = std::clamp(place.side, -1.0f, 1.0f), depth = std::clamp(place.depth, -1.0f, 1.0f);
        const bool ping = tone >= Ping && tone <= Ping5, flat = (tone >= Health75 && tone < Ping) || (tone >= Fuse && tone < RingEdge);
        Voice v;
        if (goesOn(tone))
        {
            v.going.emplace(tone, rate);
            v.going->aim(place, 1.0f);
            v.whole = static_cast<size_t>(kLoopSample * rate);
            v.samples.reserve(v.whole);
            v.sample = true;
        }
        // The samples read faster to sound higher, slower to sound lower.
        for (double from = 0.0; !v.sample && from + 1.0 < static_cast<double>(samples.size());)
        {
            const size_t i = static_cast<size_t>(from);
            const double part = from - static_cast<double>(i);
            v.samples.push_back(static_cast<float>(samples[i] * (1.0 - part) + samples[i + 1] * part));
            const double steps = flat ? 0.0 : (ping ? kPingSteps : kBendSteps) * from / static_cast<double>(samples.size());
            from += std::pow(2.0, steps * depth / 12.0);
        }
        if (const size_t most = static_cast<size_t>(kLongest * rate); ping && v.samples.size() > most) // bent down it lasts longer: the last of it, which has died away, is left out
        {
            const size_t fade = static_cast<size_t>(0.01 * rate);
            v.samples.resize(most);
            for (size_t i = 0; i < fade; ++i)
                v.samples[most - 1 - i] *= static_cast<float>(i) / static_cast<float>(fade);
        }
        // As loud in the middle as at either side; and the further ear hears it later, by up to 0.6 ms.
        const double angle = (side + 1.0) * kPi / 4.0;
        v.gain[0] = static_cast<float>(std::cos(angle)), v.gain[1] = static_cast<float>(std::sin(angle));
        v.delay[side > 0.0 ? 0 : 1] = std::min(kMostDelay, static_cast<size_t>(std::fabs(side) * 0.0006 * rate));
        return v;
    }

    namespace
    {
        constexpr int kEvery = 32; // samples: how often what changes slowly is calculated

        // The wind. Its loudness tells the distance and its pitch the depth, so both keep within narrow limits, and what varies is the texture: the
        // loudness of each is calculated and evened out before a gust may add to it. The user chose it (2026-12-20).
        constexpr double kWind = 520.0, kTop = 2300.0; // no layer is put over kTop: the highest pitches tire the ear
        constexpr double kNarrow = 0.22, kWide = 0.36, kUpperWidth = 0.3;

        // The power of noise about a pitch as the ear weighs it, with what lies far from its pitch, which counts for much: the ear hears the high part better.
        double weighed(double f, double width, double rate)
        {
            constexpr int kSteps = 40;
            constexpr double kStep = 7.0 / kSteps; // octaves: from three below to four above
            double power = 0.0, at = f * std::pow(2.0, -3.0 + 0.5 * kStep);
            for (const double up = std::pow(2.0, kStep); at < rate * 0.5 && at < f * 16.0; at *= up)
            {
                const double x = at / f, across = width * x, along = 1.0 - x * x, weight = ear(at);
                power += across * across / (along * along + across * across) * weight * weight * at * kStep * std::log(2.0);
            }
            return power;
        }

        // The wall: two strings a little out of tune with each other, the second softer, so that they never cancel each other out.
        constexpr double kBass = 73.42, kSecond = 0.6, kBright = 0.9, kBrighter = 1.3;

        double string(double phase, double bright)
        {
            const double swing = bright * std::sin(phase);
            return std::sin(phase + swing) + 0.3 * std::sin(2.0 * phase + 0.73 * swing);
        }

        // The power of a string's overtones as the ear weighs them, from the softest to the brightest it gets.
        struct Overtones
        {
            static constexpr int kBrights = 5, kCount = 8;
            double power[kBrights][kCount];

            Overtones()
            {
                constexpr int kSteps = 64;
                for (int b = 0; b < kBrights; ++b)
                    for (int k = 1; k <= kCount; ++k)
                    {
                        double c = 0.0, s = 0.0;
                        for (int i = 0; i < kSteps; ++i)
                        {
                            const double phase = 2.0 * kPi * i / kSteps, v = string(phase, kBright + (kBrighter - kBright) * b / (kBrights - 1));
                            c += v * std::cos(k * phase) * 2.0 / kSteps, s += v * std::sin(k * phase) * 2.0 / kSteps;
                        }
                        power[b][k - 1] = 0.5 * (c * c + s * s) * ear(kBass * k) * ear(kBass * k);
                    }
            }

            // Of both strings: they help or weaken each other as they come apart. That is evened out for the most part only: the beat is to be heard, but not
            // to pass for a step towards the wall.
            double both(double bright, double apart) const
            {
                const double at = std::clamp((bright - kBright) / (kBrighter - kBright), 0.0, 1.0) * (kBrights - 1);
                const int b = std::min(static_cast<int>(at), kBrights - 2);
                double sum = 0.0;
                for (int k = 1; k <= kCount; ++k)
                    sum += (power[b][k - 1] + (power[b + 1][k - 1] - power[b][k - 1]) * (at - b)) * (1.0 + kSecond * kSecond + 1.6 * kSecond * std::cos(k * apart));
                return sum;
            }
        };

        // The notes over the bass, like a bowl that is struck softly. Never like a cue of the fight, which begins at once and is over in an eighth of a second:
        // these come in softly and ring on, are lower than the bells, the pings and the stances, much softer than all, and keep off C, which every attack is on.
        constexpr double kNotes[] = {146.83, 174.61, 196.00, 220.00, 293.66, 329.63, 349.23, 392.00}; // D F G A D E F G, over the bass's D
        constexpr double kNoteIn = 0.09, kNoteLength = 3.0, kNoteOut = 0.8, kNoteLoud = 0.054;
        constexpr double kNoteSoonest = 1.3, kNoteLatest = 3.6; // seconds from one to the next: no more than three ring at once
        struct Part
        {
            double ratio, level, decay; // decay: seconds to die away to a third
        };
        constexpr Part kBowl[] = {{1.0, 1.0, 0.9}, {1.007, 0.6, 0.9}, {2.71, 0.22, 0.45}, {5.1, 0.04, 0.2}};

        double ease(double x) { return x >= 1.0 ? 1.0 : x <= 0.0 ? 0.0 : 0.5 - 0.5 * std::cos(kPi * x); }
    }

    Loop::Loop(int tone, int rate, uint32_t seed)
        : m_tone(tone), m_rate(std::max(rate, 8000)), m_chance(seed != 0 ? seed : tone == Wall ? 88172645u : 2463534242u), m_noise((m_chance ^ 0x5bd1e995u) | 1u),
          m_drifts{{2.2}, {1.6}, {3.0}, {2.0}, {0.11}}
    {
        if (tone == Wall)
            m_drifts[0].seconds = 1.8, m_drifts[1].seconds = 3.0, m_drifts[2].seconds = 2.4;
    }

    void Loop::aim(Place place, float level)
    {
        if (silent())
            m_here = false;
        m_wantedSide = std::clamp(place.side, -1.0f, 1.0f), m_wantedDepth = std::clamp(place.depth, -1.0f, 1.0f), m_wanted = std::max(0.0f, level);
        if (m_level < 1e-4f) // not heard yet: from there at once
            m_side = m_wantedSide, m_depth = m_wantedDepth, m_until = 0;
        if (m_wanted > 0.0f && !m_here)
            m_here = true, arrive();
    }

    double Loop::between(double low, double high) { return low + (high - low) * (dice(m_chance) * 0.5 + 0.5); }

    // Another edge or wall, or the same one again: the first gust or note comes soon, as a fighter may not stay.
    void Loop::arrive()
    {
        m_wait = m_tone == Wall ? between(0.4, 1.0) : between(0.5, 1.2);
        m_gustHeight = 0.0, m_weigh = 0, m_nextOwn = 0;
        for (Note &n : m_notes)
            n.at = -1.0;
        if (m_tone == Wall)
            for (double &f : m_own)
                f = otherNote();
    }

    double Loop::otherNote() // one that isn't among this wall's
    {
        for (;;)
        {
            const double f = kNotes[std::min(static_cast<int>(between(0.0, 8.0)), 7)];
            if (std::find(std::begin(m_own), std::end(m_own), f) == std::end(m_own))
                return f;
        }
    }

    // To a new place each time, taking from half to one and a half times as long as it is told.
    double Loop::wander(Drift &d, double passed)
    {
        d.at += passed;
        if (d.at >= d.length)
            d.from = d.to, d.to = dice(m_chance), d.at = 0.0, d.length = d.seconds * between(0.5, 1.5);
        return d.from + (d.to - d.from) * ease(d.at / d.length);
    }

    // 0 to 1: each comes at its own time, and has its own length, height and shape.
    double Loop::gust(double passed)
    {
        if (m_wait > 0.0)
        {
            m_wait -= passed;
            if (m_wait > 0.0)
                return 0.0;
            m_gustAt = 0.0, m_gustLength = between(1.2, 3.0), m_gustHeight = between(0.4, 1.0), m_gustTop = between(0.25, 0.6);
        }
        m_gustAt += passed;
        const double part = m_gustAt / m_gustLength;
        if (part >= 1.0)
        {
            m_wait = between(2.5, 6.0);
            return 0.0;
        }
        return m_gustHeight * ease(part < m_gustTop ? part / m_gustTop : (1.0 - part) / (1.0 - m_gustTop));
    }

    void Loop::tune()
    {
        m_until = kEvery - 1;
        const double passed = static_cast<double>(kEvery) / m_rate;
        if (m_tone == RingEdge)
            tuneWind(passed);
        else
            tuneWall(passed);
    }

    void Loop::tuneWind(double passed)
    {
        const double g = gust(passed), blown = m_wait > 0.0 ? 0.0 : m_gustAt / m_gustLength;
        const double f = kWind * std::pow(2.0, m_depth + 0.8 / 12.0 * std::clamp(0.7 * wander(m_drifts[1], passed) + 0.5 * g, -1.0, 1.0)); // under a half tone either way
        const double width = kNarrow * std::pow(kWide / kNarrow, 0.5 + 0.5 * wander(m_drifts[2], passed)); // whistling, breathy
        // A gust's whoosh: the upper layer alone sweeps up and down again, so that the main pitch goes on telling the depth.
        const double above = std::min(kTop, f * (2.2 + 1.6 * std::sin(kPi * blown)));
        m_upper = 0.15 + 0.05 * wander(m_drifts[3], passed) + 0.25 * g;
        m_bands[0].g = std::tan(kPi * f / m_rate), m_bands[0].width = width;
        m_bands[1].g = std::tan(kPi * above / m_rate), m_bands[1].width = kUpperWidth;
        if (--m_weigh <= 0)
            m_weigh = 8, m_power = weighed(f, width, m_rate) + m_upper * m_upper * weighed(above, kUpperWidth, m_rate);
        const double loud = 1.0 + 0.12 * wander(m_drifts[0], passed) + 0.22 * g + 0.05 * (0.4 + 0.6 * g) * wander(m_drifts[4], passed);
        m_loud = 21.0 * loud * std::sqrt(m_rate / 48000.0 / m_power);
    }

    void Loop::tuneWall(double passed)
    {
        static const Overtones kOvertones;
        const double shift = std::pow(2.0, m_depth * 7.0 / 12.0), turn = 2.0 * kPi / m_rate;
        m_step[0] = turn * kBass * shift, m_step[1] = m_step[0] * (1.009 + 0.003 * wander(m_drifts[1], passed)), m_step[2] = turn * (5.0 + 0.5 * wander(m_drifts[0], passed));
        m_bright = 1.1 + 0.2 * wander(m_drifts[2], passed);
        m_loud = 0.0665 / std::sqrt(kOvertones.both(m_bright, m_phase[1] - m_phase[0]) * shift);
        m_wait -= passed;
        if (m_wait <= 0.0)
        {
            Note &n = m_notes[m_nextNote];
            m_nextNote = (m_nextNote + 1) % kRinging;
            n = {}, n.at = 0.0, n.f = m_own[m_nextOwn];
            double power = 0.0;
            for (int k = 0; k < kParts; ++k)
                n.x[k] = 1.0, power += 0.5 * std::pow(kBowl[k].level * ear(n.f * kBowl[k].ratio), 2.0);
            n.loud = between(0.7, 1.0) * kNoteLoud / std::sqrt(power);
            m_wait = between(kNoteSoonest, kNoteLatest);
            // Once round, one of the four gives way to another, so that a long stay doesn't repeat either.
            if (++m_nextOwn == kOwn)
                m_nextOwn = 0, m_own[std::min(static_cast<int>(between(0.0, kOwn)), kOwn - 1)] = otherNote();
        }
        for (Note &n : m_notes)
            if (n.at >= 0.0)
                tuneNote(n, passed, shift);
    }

    // As the bass it keeps in tune with, it is higher further into the screen.
    void Loop::tuneNote(Note &n, double passed, double shift)
    {
        n.at += passed;
        const double shape = n.loud * ease(n.at / kNoteIn) * ease((kNoteLength - n.at) / kNoteOut) / std::sqrt(shift);
        for (int k = 0; k < kParts; ++k)
        {
            const double turn = 2.0 * kPi * n.f * kBowl[k].ratio * shift / m_rate;
            n.turnX[k] = std::cos(turn), n.turnY[k] = std::sin(turn);
            n.slope[k] = (shape * kBowl[k].level * std::exp(-n.at / kBowl[k].decay) - n.gain[k]) / kEvery;
        }
        if (n.at >= kNoteLength + passed) // (silent since the last time)
            n.at = -1.0;
    }

    float Loop::raw()
    {
        if (m_until-- <= 0)
            tune();
        if (m_tone == RingEdge)
        {
            const double in = dice(m_noise);
            double out = 0.0;
            for (Band &b : m_bands)
            {
                const double band = (b.g * (in - b.two) + b.one) / (1.0 + b.g * (b.g + b.width)), low = b.two + b.g * band;
                b.one = 2.0 * band - b.one, b.two = 2.0 * low - b.two;
                out += (&b == m_bands ? 1.0 : m_upper) * b.width * band;
            }
            return static_cast<float>(0.8 * std::tanh(out * m_loud));
        }
        const double throb = 0.62 + 0.38 * std::sin(m_phase[2]);
        double out = 0.8 * std::tanh(m_loud * throb * (string(m_phase[0], m_bright) + kSecond * string(m_phase[1], m_bright)));
        for (int i = 0; i < 3; ++i)
            m_phase[i] += m_step[i], m_phase[i] -= m_phase[i] >= 2.0 * kPi ? 2.0 * kPi : 0.0;
        for (Note &n : m_notes)
            for (int k = 0; n.at >= 0.0 && k < kParts; ++k)
            {
                const double x = n.x[k], y = n.y[k];
                out += n.gain[k] * y, n.gain[k] += n.slope[k];
                n.x[k] = x * n.turnX[k] - y * n.turnY[k], n.y[k] = x * n.turnY[k] + y * n.turnX[k];
            }
        return static_cast<float>(out);
    }

    void Loop::next(float &left, float &right)
    {
        const float quick = 1.0f / (0.03f * static_cast<float>(m_rate)), slow = quick * 0.5f;
        m_level += (m_wanted - m_level) * quick, m_side += (m_wantedSide - m_side) * quick, m_depth += (m_wantedDepth - m_depth) * slow;
        const float s = raw() * m_level, angle = (m_side + 1.0f) * static_cast<float>(kPi / 4.0);
        left = s * std::cos(angle), right = s * std::sin(angle);
    }
}
