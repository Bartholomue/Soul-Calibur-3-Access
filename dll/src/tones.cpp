#include "tones.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdint>

namespace sc3a::tones
{
    namespace
    {
        constexpr double kPi = 3.14159265358979323846;
        constexpr double kPingTurn = 0.04; // seconds: where a ping's second note begins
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
        if (tone < Grab)
        {
            const int height = tone % 3;
            const double f = kPitch[height];
            // The lower a note, the more it needs above it to be heard at all.
            const double bright = height == Low ? 2.6 : height == Mid ? 1.2 : 0.8;
            if (tone < Vertical)
            {
                s.note(0.0, 0.085, f, f, 1.0, {1.0, 0.9 * bright, 0.009, 1.1});
                s.note(0.0, 0.085, f * 2.0, f * 2.0, 0.3, {1.0, 0.0, 0.012, 1.5});
                s.air(0.0, 0.085, f * 5.0, f * 3.0, 0.35, 0.015, 0.7);
            }
            else if (tone < Kick)
                for (int i = 0; i < 4; ++i)
                {
                    s.note(i * 0.027, 0.026, f, f, 1.0, {2.0, 2.0 * bright, 0.0015, 3.2});
                    s.note(i * 0.027, 0.026, f * 4.0, f * 4.0, 0.22, {1.0, 0.0, 0.0015, 4.5});
                }
            else // one thump: struck, out of tune with itself and falling, where a horizontal comes in softly and stays
            {
                s.note(0.0, 0.09, f * 1.6, f, 1.0, {1.41, 1.5 * bright, 0.0015, 2.6});
                s.air(0.0, 0.012, 1800.0, 900.0, 0.5, 0.001, 1.0);
            }
            return s.done();
        }
        switch (tone)
        {
        case Grab: // a note and its fifth, rising together
            s.note(0.0, 0.11, 330.0, 880.0, 1.0, {2.0, 0.8, 0.006, 0.4});
            s.note(0.0, 0.11, 330.0 * kFifth, 880.0 * kFifth, 0.35, {1.0, 0.3, 0.01, 0.4});
            break;
        case Unblockable: // two notes a half tone apart beat against each other, and a third out of tune with both: it growls
            s.note(0.0, 0.112, 185.0, 165.0, 1.0, {1.7, 2.6, 0.004, 0.5});
            s.note(0.0, 0.112, 196.0, 175.0, 1.0, {1.0, 2.2, 0.004, 0.5});
            s.note(0.0, 0.112, 98.0, 87.0, 0.6, {1.5, 2.5, 0.004, 0.5});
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
        default: // the pings
            for (const double start : {0.0, kPingTurn})
                s.note(start, start > 0.0 ? 0.055 : 0.039, 784.0, 784.0, 1.0, tone == Ping1 ? Timbre{1.0, 0.25, 0.003, 2.2} : Timbre{2.0, 1.6, 0.003, 2.2});
            break;
        }
        return s.done();
    }

    const char *name(int tone)
    {
        static constexpr const char *kNames[Tones] = {
            "low horizontal", "mid horizontal", "high horizontal", "low vertical", "mid vertical", "high vertical",
            "low kick", "mid kick", "high kick", "grab", "unblockable", "health 75", "health 50", "health 25", "health 5", "wind-up", "crouch", "stand", "ping 1", "ping 2",
            "ring edge", "wall"};
        return tone >= 0 && tone < Tones ? kNames[tone] : "?";
    }

    float Voice::ear(int which) const
    {
        const size_t late = delay[which];
        return at >= late && at - late < samples.size() ? samples[at - late] * gain[which] : 0.0f;
    }

    bool Voice::over() const { return at >= samples.size() + std::max(delay[0], delay[1]); }

    void Voice::end(int rate)
    {
        const size_t fade = static_cast<size_t>(rate) / 100;
        if (at >= samples.size() || samples.size() - at <= fade)
            return;
        samples.resize(at + fade);
        for (size_t i = 0; i < fade; ++i)
            samples[at + i] *= 1.0f - static_cast<float>(i) / static_cast<float>(fade);
    }

    Voice placed(int tone, const std::vector<float> &samples, Place place, int rate)
    {
        constexpr double kPingSteps = 7.0, kBendSteps = 3.0; // half tones, at the most
        const double side = std::clamp(place.side, -1.0f, 1.0f), depth = std::clamp(place.depth, -1.0f, 1.0f);
        const bool ping = tone == Ping1 || tone == Ping2, flat = tone >= Health75 && tone < Ping1;
        Voice v;
        if (goesOn(tone))
        {
            Loop loop(tone, rate);
            loop.aim(place, 1.0f);
            const size_t count = static_cast<size_t>(kLoopSample * rate), in = static_cast<size_t>(rate) / 8, out = static_cast<size_t>(rate) / 4;
            for (size_t i = 0; i < count; ++i)
                v.samples.push_back(loop.raw() * std::min({1.0f, static_cast<float>(i) / static_cast<float>(in), static_cast<float>(count - i) / static_cast<float>(out)}));
            v.sample = true;
        }
        // The samples read faster to sound higher, slower to sound lower.
        const double turn = kPingTurn * rate;
        for (double from = 0.0; !v.sample && from + 1.0 < static_cast<double>(samples.size());)
        {
            const size_t i = static_cast<size_t>(from);
            const double part = from - static_cast<double>(i);
            v.samples.push_back(static_cast<float>(samples[i] * (1.0 - part) + samples[i + 1] * part));
            const double steps = flat ? 0.0 : ping ? (from >= turn ? kPingSteps : 0.0) : kBendSteps * from / static_cast<double>(samples.size());
            from += std::pow(2.0, steps * depth / 12.0);
        }
        // As loud in the middle as at either side; and the further ear hears it later, by up to 0.6 ms.
        const double angle = (side + 1.0) * kPi / 4.0;
        v.gain[0] = static_cast<float>(std::cos(angle)), v.gain[1] = static_cast<float>(std::sin(angle));
        v.delay[side > 0.0 ? 0 : 1] = std::min(kMostDelay, static_cast<size_t>(std::fabs(side) * 0.0006 * rate));
        return v;
    }

    Loop::Loop(int tone, int rate) : m_tone(tone), m_rate(std::max(rate, 8000)), m_dice(tone == Wall ? 88172645u : 2463534242u) {}

    void Loop::aim(Place place, float level)
    {
        m_wantedSide = std::clamp(place.side, -1.0f, 1.0f), m_wantedDepth = std::clamp(place.depth, -1.0f, 1.0f), m_wanted = std::max(0.0f, level);
        if (m_level < 1e-4f) // not heard yet: from there at once
            m_side = m_wantedSide, m_depth = m_wantedDepth, m_until = 0;
    }

    // Every few samples: what changes slowly.
    void Loop::tune()
    {
        constexpr int kEvery = 32;
        m_until = kEvery;
        m_time += static_cast<double>(kEvery) / m_rate;
        if (m_tone == RingEdge)
        {
            // Gusts: slow waves that never meet in the same way twice.
            const double gust = 0.6 * std::sin(2.0 * kPi * 0.37 * m_time) + 0.4 * std::sin(2.0 * kPi * 0.91 * m_time + 1.0);
            const double f = 520.0 * std::pow(2.0, m_depth + 0.12 * gust);
            m_g[0] = std::tan(kPi * f / m_rate), m_g[1] = std::tan(kPi * std::min(f * kFifth * 2.0, m_rate * 0.4) / m_rate);
            m_loud = (1.0 + 0.22 * gust) * std::sqrt(static_cast<double>(m_rate) / 48000.0) * std::sqrt(520.0 / f) * ear(520.0) / ear(f);
        }
        else
        {
            const double f = 73.42 * std::pow(2.0, m_depth * 7.0 / 12.0);
            m_step[0] = 2.0 * kPi * f / m_rate, m_step[1] = 2.0 * kPi * f * 1.009 / m_rate, m_step[2] = 2.0 * kPi * 5.0 / m_rate;
            m_loud = std::sqrt(73.42 / f);
        }
    }

    float Loop::raw()
    {
        if (m_until-- <= 0)
            tune();
        if (m_tone == RingEdge)
        {
            constexpr double kWidth = 0.28, kLevel[2] = {3.4, 0.5};
            const double in = dice(m_dice);
            double out = 0.0;
            for (int i = 0; i < 2; ++i)
            {
                const double g = m_g[i], band = (g * (in - m_two[i]) + m_one[i]) / (1.0 + g * (g + kWidth)), low = m_two[i] + g * band;
                m_one[i] = 2.0 * band - m_one[i], m_two[i] = 2.0 * low - m_two[i];
                out += kLevel[i] * kWidth * band;
            }
            return static_cast<float>(0.42 * std::tanh(out * m_loud)); // under the attacks, as it goes on
        }
        double out = 0.0;
        for (int i = 0; i < 2; ++i) // two strings a little out of tune with each other
        {
            out += std::sin(m_phase[i] + 1.1 * std::sin(m_phase[i])) + 0.3 * std::sin(2.0 * m_phase[i] + 0.8 * std::sin(m_phase[i]));
            m_phase[i] = std::fmod(m_phase[i] + m_step[i], 2.0 * kPi);
        }
        const double throb = 0.62 + 0.38 * std::sin(m_phase[2]);
        m_phase[2] = std::fmod(m_phase[2] + m_step[2], 2.0 * kPi);
        return static_cast<float>(0.3 * out * throb * m_loud);
    }

    void Loop::next(float &left, float &right)
    {
        const float quick = 1.0f / (0.03f * static_cast<float>(m_rate)), slow = quick * 0.5f;
        m_level += (m_wanted - m_level) * quick, m_side += (m_wantedSide - m_side) * quick, m_depth += (m_wantedDepth - m_depth) * slow;
        const float s = raw() * m_level, angle = (m_side + 1.0f) * static_cast<float>(kPi / 4.0);
        left = s * std::cos(angle), right = s * std::sin(angle);
    }
}
