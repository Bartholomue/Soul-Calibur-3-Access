#include "player.h"
#include "log.h"
#include "settings.h"
#include "tones.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <thread>
#include <vector>

#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <initguid.h>
// (after initguid.h: the interfaces' numbers are defined here)
#include <mmdeviceapi.h>
#include <audioclient.h>

namespace sc3a::player
{
    namespace
    {
        constexpr GUID kFloat = {3, 0, 0x10, {0x80, 0, 0, 0xAA, 0, 0x38, 0x9B, 0x71}}; // KSDATAFORMAT_SUBTYPE_IEEE_FLOAT

        struct Order
        {
            int tone;
            tones::Place place;
            int volume;
        };

        std::mutex g_mutex;
        std::condition_variable g_wake;
        std::vector<Order> g_orders;

        using Clock = std::chrono::steady_clock;
        constexpr std::chrono::milliseconds kForgotten{200}; // (in real time: it is for a game that stands still)
        struct Wanted
        {
            tones::Place place;
            float level = 0.0f;
            Clock::time_point told;
        };
        Wanted g_loops[tones::kLoops]; // RingEdge, Wall
        bool g_open = false, g_stop = false; // what the game's thread asks
        std::atomic<HANDLE> g_event{nullptr}; // the device's, also set to stop waiting for it
        std::thread g_thread;

        template <typename T>
        void release(T *&p)
        {
            if (p != nullptr)
                p->Release();
            p = nullptr;
        }

        // One opened device: the player's default one as it was then.
        class Device
        {
        public:
            ~Device() { close(); }

            // As the game starts: the sounds are made for the device as it is now, which isn't opened yet, and kept.
            void prepare()
            {
                IAudioClient *client = nullptr;
                WAVEFORMATEX *f = nullptr;
                if (find() && SUCCEEDED(m_device->Activate(IID_IAudioClient, CLSCTX_ALL, nullptr, reinterpret_cast<void **>(&client))) &&
                    SUCCEEDED(client->GetMixFormat(&f)))
                    makeTones(floats(*f) ? f->nSamplesPerSec : kUsualRate);
                if (f != nullptr)
                    CoTaskMemFree(f);
                release(client);
                release(m_device);
            }

            bool open()
            {
                const bool ready = find() && (quick() || usual());
                if (ready)
                    makeTones(m_rate); // (nothing to do, unless the player changed the device)
                if (!ready || FAILED(m_client->GetBufferSize(&m_size)) ||
                    FAILED(m_client->SetEventHandle(g_event)) ||
                    FAILED(m_client->GetService(IID_IAudioRenderClient, reinterpret_cast<void **>(&m_render))) ||
                    !fill() || FAILED(m_client->Start()))
                {
                    close();
                    return false;
                }
                log::line("our sounds: %u Hz, %u channels, %u frames at a time, %.1f ms", m_rate, m_channels, m_period,
                          m_period * 1000.0 / m_rate);
                return true;
            }

            void close()
            {
                if (m_client != nullptr)
                    m_client->Stop();
                release(m_render);
                release(m_client);
                release(m_device);
                m_voices.clear();
                m_loops.clear();
            }

            void start(const Order &o)
            {
                for (tones::Voice &v : m_voices)
                    if (v.sample)
                        v.end(static_cast<int>(m_rate));
                m_voices.push_back(tones::placed(o.tone, m_tones[m_rate][static_cast<size_t>(o.tone)], o.place, static_cast<int>(m_rate)));
                const float level = static_cast<float>(o.volume) / settings::kVolumeDefault;
                m_voices.back().gain[0] *= level, m_voices.back().gain[1] *= level;
            }

            void aim(const Wanted (&wanted)[tones::kLoops])
            {
                if (m_loops.empty())
                    for (int i = 0; i < tones::kLoops; ++i)
                        m_loops.emplace_back(tones::RingEdge + i, static_cast<int>(m_rate), static_cast<uint32_t>(Clock::now().time_since_epoch().count()) * 2u + 1u); // (never the same match twice)
                const Clock::time_point now = Clock::now();
                for (size_t i = 0; i < m_loops.size(); ++i)
                    m_loops[i].aim(wanted[i].place, now - wanted[i].told > kForgotten ? 0.0f : wanted[i].level);
            }

            // What the device takes at a time is waiting, no more: what is asked for now is heard next. False: the device is gone.
            bool fill()
            {
                UINT32 waiting = 0;
                if (FAILED(m_client->GetCurrentPadding(&waiting)))
                    return false;
                const UINT32 want = std::min(m_size, m_period);
                if (waiting >= want)
                    return true;
                const UINT32 count = want - waiting;
                BYTE *to = nullptr;
                if (FAILED(m_render->GetBuffer(count, &to)))
                    return false;
                mix(reinterpret_cast<float *>(to), count);
                return SUCCEEDED(m_render->ReleaseBuffer(count, 0));
            }

            bool opened() const { return m_client != nullptr; }

        private:
            static constexpr UINT32 kUsualRate = 48000;

            // The player's default device, as it is now.
            bool find()
            {
                IMMDeviceEnumerator *all = nullptr;
                HRESULT r = CoCreateInstance(CLSID_MMDeviceEnumerator, nullptr, CLSCTX_ALL, IID_IMMDeviceEnumerator,
                                             reinterpret_cast<void **>(&all));
                if (SUCCEEDED(r))
                    r = all->GetDefaultAudioEndpoint(eRender, eConsole, &m_device);
                release(all);
                return SUCCEEDED(r);
            }

            // All of them before the first is wanted: they take 55 ms to make at 48000 Hz, 260 at 192000, and that sound would be as late.
            // Kept until the game closes, for each rate that was met.
            void makeTones(UINT32 rate)
            {
                std::vector<std::vector<float>> &made = m_tones[rate];
                if (!made.empty())
                    return;
                const Clock::time_point began = Clock::now();
                for (int t = 0; t < tones::Tones; ++t)
                    made.push_back(tones::make(t, static_cast<int>(rate)));
                log::line("our sounds: made for %u Hz, in %d ms", rate,
                          static_cast<int>(std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - began).count()));
            }

            // Windows 10's way, with the shortest period the device allows; it takes the device's own format only.
            bool quick()
            {
                IAudioClient3 *client = nullptr;
                if (FAILED(m_device->Activate(IID_IAudioClient3, CLSCTX_ALL, nullptr, reinterpret_cast<void **>(&client))))
                    return false;
                WAVEFORMATEX *f = nullptr;
                UINT32 normal = 0, unit = 0, least = 0, most = 0;
                bool ok = SUCCEEDED(client->GetMixFormat(&f)) && floats(*f) &&
                          SUCCEEDED(client->GetSharedModeEnginePeriod(f, &normal, &unit, &least, &most)) &&
                          SUCCEEDED(client->InitializeSharedAudioStream(AUDCLNT_STREAMFLAGS_EVENTCALLBACK, least, f, nullptr));
                if (ok)
                    m_rate = f->nSamplesPerSec, m_channels = f->nChannels, m_period = least;
                if (f != nullptr)
                    CoTaskMemFree(f);
                if (!ok)
                {
                    release(client);
                    return false;
                }
                m_client = client;
                return true;
            }

            // Any other: Windows makes the device's format of ours.
            bool usual()
            {
                if (FAILED(m_device->Activate(IID_IAudioClient, CLSCTX_ALL, nullptr, reinterpret_cast<void **>(&m_client))))
                    return false;
                WAVEFORMATEX f{};
                f.wFormatTag = WAVE_FORMAT_IEEE_FLOAT;
                f.nChannels = 2, f.nSamplesPerSec = kUsualRate, f.wBitsPerSample = 32, f.nBlockAlign = 8, f.nAvgBytesPerSec = kUsualRate * 8;
                REFERENCE_TIME period = 0; // in 100 ns
                if (FAILED(m_client->GetDevicePeriod(&period, nullptr)) ||
                    FAILED(m_client->Initialize(AUDCLNT_SHAREMODE_SHARED,
                                                AUDCLNT_STREAMFLAGS_EVENTCALLBACK | AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM |
                                                    AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY,
                                                0, 0, &f, nullptr)))
                {
                    release(m_client);
                    return false;
                }
                m_rate = kUsualRate, m_channels = 2, m_period = static_cast<UINT32>(period * kUsualRate / 10000000);
                return true;
            }

            static bool floats(const WAVEFORMATEX &f)
            {
                if (f.wBitsPerSample != 32 || f.nChannels == 0)
                    return false;
                if (f.wFormatTag == WAVE_FORMAT_IEEE_FLOAT)
                    return true;
                return f.wFormatTag == WAVE_FORMAT_EXTENSIBLE &&
                       std::memcmp(&reinterpret_cast<const WAVEFORMATEXTENSIBLE &>(f).SubFormat, &kFloat, sizeof kFloat) == 0;
            }

            void mix(float *to, UINT32 count)
            {
                std::fill(to, to + static_cast<size_t>(count) * m_channels, 0.0f);
                for (tones::Voice &v : m_voices)
                    for (UINT32 i = 0; i < count && !v.over(); ++i, ++v.at)
                    {
                        float *frame = to + static_cast<size_t>(i) * m_channels;
                        const float left = v.ear(0), right = v.ear(1);
                        if (m_channels == 1)
                            frame[0] += (left + right) * 0.5f;
                        else
                            frame[0] += left, frame[1] += right;
                    }
                for (tones::Loop &l : m_loops)
                    for (UINT32 i = 0; i < count && !l.silent(); ++i)
                    {
                        float *frame = to + static_cast<size_t>(i) * m_channels;
                        float left = 0.0f, right = 0.0f;
                        l.next(left, right);
                        if (m_channels == 1)
                            frame[0] += (left + right) * 0.5f;
                        else
                            frame[0] += left, frame[1] += right;
                    }
                for (size_t i = 0; i < static_cast<size_t>(count) * m_channels; ++i)
                    to[i] = std::clamp(to[i], -1.0f, 1.0f);
                m_voices.erase(std::remove_if(m_voices.begin(), m_voices.end(), [](const tones::Voice &v) { return v.over(); }),
                               m_voices.end());
            }

            IMMDevice *m_device = nullptr;
            IAudioClient *m_client = nullptr;
            IAudioRenderClient *m_render = nullptr;
            UINT32 m_rate = 0, m_channels = 0, m_period = 0, m_size = 0;
            std::map<UINT32, std::vector<std::vector<float>>> m_tones; // by their rate
            std::vector<tones::Voice> m_voices;
            std::vector<tones::Loop> m_loops;
        };

        void run()
        {
            const bool com = SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
            {
                Device device;
                device.prepare();
                SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
                bool told = false; // a failure is logged once
                std::vector<Order> orders;
                Wanted loops[tones::kLoops];
                for (;;)
                {
                    bool open = false;
                    {
                        std::unique_lock<std::mutex> lock(g_mutex);
                        if (!device.opened())
                        {
                            // After a failure, or a device that went away, again in a second.
                            g_wake.wait_for(lock, std::chrono::seconds(told ? 1 : 3600), [] { return g_stop || (g_open); });
                            if (told && !g_stop)
                                g_wake.wait_for(lock, std::chrono::seconds(1), [] { return g_stop; });
                        }
                        if (g_stop)
                            break;
                        open = g_open;
                        orders.swap(g_orders);
                        g_orders.clear();
                        std::copy(std::begin(g_loops), std::end(g_loops), std::begin(loops));
                    }
                    if (!open)
                    {
                        device.close();
                        continue;
                    }
                    if (!device.opened())
                    {
                        if (!device.open())
                        {
                            if (!told)
                                log::line("our sounds: no device");
                            told = true;
                            continue;
                        }
                        told = false;
                    }
                    for (const Order &o : orders)
                        device.start(o);
                    orders.clear();
                    device.aim(loops);
                    if (!device.fill())
                    {
                        log::line("our sounds: the device is gone");
                        device.close();
                        continue;
                    }
                    WaitForSingleObject(g_event, 100);
                }
            }
            if (com)
                CoUninitialize();
        }
    }

    void start()
    {
        if (std::getenv("SC3_ACCESS_TRANSCRIPT") != nullptr) // the tests
            return;
        g_event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        g_thread = std::thread(run);
    }

    void want(bool open)
    {
        if (!g_thread.joinable())
            return;
        std::lock_guard<std::mutex> lock(g_mutex);
        if (open == g_open || g_stop)
            return;
        g_open = open;
        g_orders.clear();
        g_wake.notify_one();
    }

    void play(int tone, tones::Place place, int volume)
    {
        if (tone < 0 || tone >= tones::Tones)
            return;
        {
            std::lock_guard<std::mutex> lock(g_mutex);
            if (!g_open || g_orders.size() >= 16)
            {
                if (g_thread.joinable()) // (none in the tests)
                    log::line("our sounds: %s NOT PLAYED: %s", tones::name(tone), g_open ? "too many are waiting" : "the player is closed");
                return;
            }
            g_orders.push_back({tone, place, volume});
        }
        // Not left until the device next asks: it is mixed into what is not yet waiting.
        SetEvent(g_event);
    }

    void loop(int tone, tones::Place place, float level)
    {
        if (!tones::goesOn(tone))
            return;
        std::lock_guard<std::mutex> lock(g_mutex);
        g_loops[tone - tones::RingEdge] = {place, level, Clock::now()};
    }

    void stop()
    {
        {
            std::lock_guard<std::mutex> lock(g_mutex);
            g_stop = true;
        }
        g_wake.notify_one();
        if (g_event != nullptr)
            SetEvent(g_event);
        if (g_thread.joinable())
            g_thread.join();
    }
}
