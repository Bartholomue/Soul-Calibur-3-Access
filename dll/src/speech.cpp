#include "speech.h"
#include "braille.h"
#include "heard.h"
#include "log.h"
#include "utf.h"

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <mutex>
#include <thread>
#include <vector>

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

namespace sc3a::speech
{
    namespace
    {
        // Prism's C API, the part used here (prism.h; PRISM_CALL is __cdecl on Windows, the default on x64).
        struct PrismContext;
        struct PrismBackend;
        using InitFn = PrismContext *(*)(void *config);
        using ShutdownFn = void (*)(PrismContext *);
        using AcquireBestFn = PrismBackend *(*)(PrismContext *);
        using BackendFn = int (*)(PrismBackend *);
        using NameFn = const char *(*)(PrismBackend *);
        using OutputFn = int (*)(PrismBackend *, const char *, bool);
        using BrailleFn = int (*)(PrismBackend *, const char *);
        using FeaturesFn = unsigned long long (*)(PrismBackend *);
        using FreeFn = void (*)(PrismBackend *);
        constexpr int kPrismOk = 0, kPrismAlreadyInitialized = 15;
        constexpr unsigned long long kSupportsBraille = 1ULL << 4; // PRISM_BACKEND_SUPPORTS_BRAILLE

        struct Prism
        {
            InitFn init = nullptr;
            ShutdownFn shutdown = nullptr;
            AcquireBestFn acquireBest = nullptr;
            BackendFn initialize = nullptr, stopSpeech = nullptr;
            NameFn name = nullptr;
            OutputFn output = nullptr, speak = nullptr;
            BrailleFn braille = nullptr;
            FeaturesFn features = nullptr;
            bool hasBraille = false; // the backend says it can braille: speak and braille are then called one by one
            FreeFn free = nullptr;
            PrismContext *ctx = nullptr;
            PrismBackend *backend = nullptr;
        };

        struct Utterance
        {
            std::string text;
            bool interrupt = false;
            bool silence = false; // no text: stop speaking
            bool note = false;    // for the transcript alone
            double frame = 0;     // when it was said: the game's frame, or the clock's at 60 to a second (braille.h)
        };

        std::mutex g_mutex;
        std::condition_variable g_wake;
        std::deque<Utterance> g_queue;
        std::thread g_thread;
        bool g_running = false;
        std::string g_backend = "none";
        FILE *g_transcript = nullptr;
        Place (*g_place)() = nullptr;
        Heard g_heard;

        double seconds(const Place &place)
        {
            if (g_transcript != nullptr)
                return place.frame / 60.0;
            return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
        }

        // The frame for braille: the game's, or without a game (the bootstrapper) the clock's, 60 to a second.
        double frameOf(const Place &place)
        {
            if (g_place != nullptr)
                return place.frame;
            return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count() * 60.0;
        }

        void logCut(const std::vector<std::string> &lines)
        {
            for (const std::string &l : lines)
                log::line("CUT? %s", l.c_str());
        }

        // What sayOnceInFront() holds, and when it is due.
        struct Held
        {
            std::string text, why;
            std::chrono::steady_clock::time_point due;
        };
        Held g_held;

        // Whether one of this program's windows is the one in front, each time that changes: a screen reader reads a window as it comes
        // to the front, over what we are saying. (Nothing of the other windows is written.) Says what was held for it.
        void noteFocus()
        {
            static bool last = false, been = false;
            const auto now = std::chrono::steady_clock::now();
            DWORD process = 0;
            GetWindowThreadProcessId(GetForegroundWindow(), &process);
            const bool front = process == GetCurrentProcessId();
            if (front != last)
                log::line(front ? "window: in front" : "window: no longer in front");
            last = front;
            Held ready;
            {
                std::lock_guard<std::mutex> lock(g_mutex);
                if (front && !been)
                    g_held.due = now + std::chrono::milliseconds(500); // the title takes longer to say: no time is lost
                been = been || front;
                if (!g_held.text.empty() && now >= g_held.due)
                    std::swap(ready, g_held);
            }
            say(ready.text, false, ready.why);
        }

        // What is waiting to be said is stale. An order to stop and a note stay, so that a transcript always has them, however quick the thread is.
        void dropWaiting()
        {
            g_queue.erase(std::remove_if(g_queue.begin(), g_queue.end(), [](const Utterance &u) { return !u.silence && !u.note; }), g_queue.end());
        }

        bool loadPrism(Prism &p, const std::string &folder)
        {
            const std::string path = folder + "prism.dll";
            HMODULE m = LoadLibraryExW(wide(path).c_str(), nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
            if (m == nullptr)
            {
                log::line("speech: %s not loaded (error %lu)", path.c_str(), GetLastError());
                return false;
            }
            auto get = [&](const char *name) { return reinterpret_cast<void *>(GetProcAddress(m, name)); };
            p.init = reinterpret_cast<InitFn>(get("prism_init"));
            p.shutdown = reinterpret_cast<ShutdownFn>(get("prism_shutdown"));
            p.acquireBest = reinterpret_cast<AcquireBestFn>(get("prism_registry_acquire_best"));
            p.initialize = reinterpret_cast<BackendFn>(get("prism_backend_initialize"));
            p.stopSpeech = reinterpret_cast<BackendFn>(get("prism_backend_stop"));
            p.name = reinterpret_cast<NameFn>(get("prism_backend_name"));
            p.output = reinterpret_cast<OutputFn>(get("prism_backend_output"));
            p.speak = reinterpret_cast<OutputFn>(get("prism_backend_speak"));
            p.free = reinterpret_cast<FreeFn>(get("prism_backend_free"));
            p.braille = reinterpret_cast<BrailleFn>(get("prism_backend_braille"));
            p.features = reinterpret_cast<FeaturesFn>(get("prism_backend_get_features"));
            if (!p.init || !p.acquireBest || !p.output || !p.speak)
            {
                log::line("speech: prism.dll lacks the functions used");
                return false;
            }
            p.ctx = p.init(nullptr); // the global registry, default settings
            if (p.ctx == nullptr)
            {
                log::line("speech: prism_init failed");
                return false;
            }
            p.backend = p.acquireBest(p.ctx);
            if (p.backend == nullptr)
            {
                log::line("speech: no Prism backend works");
                return false;
            }
            if (p.initialize)
            {
                const int r = p.initialize(p.backend);
                if (r != kPrismOk && r != kPrismAlreadyInitialized)
                    log::line("speech: backend initialize returned %d; trying anyway", r);
            }
            p.hasBraille = p.braille && p.features && (p.features(p.backend) & kSupportsBraille) != 0;
            return true;
        }

        void run(std::string folder)
        {
            Prism prism;
            const bool ok = g_transcript == nullptr && loadPrism(prism, folder);
            {
                std::lock_guard<std::mutex> lock(g_mutex);
                g_backend = g_transcript ? "transcript" : ok ? (prism.name ? prism.name(prism.backend) : "Prism") : "none";
            }
            log::line("speech: %s%s", g_backend.c_str(), ok && prism.hasBraille ? ", and braille" : "");
            Braille display;
            bool brailleFailed = false;
            for (;;)
            {
                Utterance u;
                {
                    std::unique_lock<std::mutex> lock(g_mutex);
                    if (!g_wake.wait_for(lock, std::chrono::milliseconds(50), [] { return !g_queue.empty() || !g_running; }))
                    {
                        lock.unlock();
                        noteFocus();
                        continue;
                    }
                    if (!g_running && g_queue.empty())
                        break;
                    u = std::move(g_queue.front());
                    g_queue.pop_front();
                }
                if (u.silence)
                {
                    if (g_transcript)
                        std::fputs("-- silence\n", g_transcript), std::fflush(g_transcript);
                    else if (ok && prism.stopSpeech)
                        prism.stopSpeech(prism.backend);
                    continue;
                }
                if (g_transcript)
                {
                    std::fprintf(g_transcript, "%s%s\n", u.note ? "-- " : u.interrupt ? "! " : "  ", u.text.c_str());
                    std::fflush(g_transcript);
                    continue;
                }
                if (!ok)
                    continue;
                // Speech first, then braille, one call each: Prism's output fails when either half does, and speaking again
                // after it would say the line twice. A display that is missing or fails is logged once and doesn't stop speech.
                if (prism.hasBraille)
                {
                    const int r = prism.speak(prism.backend, u.text.c_str(), u.interrupt);
                    if (r != kPrismOk)
                        log::line("speech: error %d saying \"%s\"", r, u.text.c_str());
                    const int b = prism.braille(prism.backend, display.said(u.text, u.interrupt, u.frame).c_str());
                    if (b != kPrismOk && !brailleFailed)
                        log::line("speech: braille error %d (no display?); said once", b);
                    brailleFailed = brailleFailed || b != kPrismOk;
                    continue;
                }
                // Speech alone (SAPI, OneCore...): output where the backend has it, speak where it hasn't or it failed.
                int r = prism.output(prism.backend, u.text.c_str(), u.interrupt);
                if (r != kPrismOk)
                    r = prism.speak(prism.backend, u.text.c_str(), u.interrupt);
                if (r != kPrismOk)
                    log::line("speech: error %d saying \"%s\"", r, u.text.c_str());
            }
            if (ok)
            {
                if (prism.stopSpeech)
                    prism.stopSpeech(prism.backend);
                if (prism.free)
                    prism.free(prism.backend);
                if (prism.shutdown)
                    prism.shutdown(prism.ctx);
            }
        }
    }

    void start(const std::string &folder)
    {
        if (const char *t = std::getenv("SC3_ACCESS_TRANSCRIPT"); t != nullptr && *t != '\0')
            g_transcript = std::fopen(t, "w");
        {
            std::lock_guard<std::mutex> lock(g_mutex);
            if (g_running)
                return;
            g_running = true;
        }
        g_thread = std::thread(run, folder);
    }

    void stop()
    {
        {
            std::lock_guard<std::mutex> lock(g_mutex);
            g_running = false;
        }
        g_wake.notify_all();
        if (g_thread.joinable())
            g_thread.join();
        if (g_transcript)
        {
            std::fclose(g_transcript);
            g_transcript = nullptr;
        }
    }

    void setPlace(Place (*place)()) { g_place = place; }

    void say(const std::string &text, bool interrupt, const std::string &why)
    {
        if (text.empty())
            return;
        const Place place = g_place != nullptr ? g_place() : Place{};
        std::vector<std::string> cut;
        {
            std::lock_guard<std::mutex> lock(g_mutex);
            if (interrupt)
                dropWaiting();
            g_queue.push_back({text, interrupt, false, false, frameOf(place)});
            const double now = seconds(place);
            if (interrupt)
                cut = g_heard.cut(now);
            g_heard.said(text, now);
        }
        g_wake.notify_one();
        logCut(cut);
        const std::string from = (why.empty() ? "" : " <- " + why) + (place.words.empty() ? "" : " (" + place.words + ")");
        log::line("SAY%s %s%s", interrupt ? "!" : "+", text.c_str(), from.c_str());
    }

    bool idle()
    {
        const Place place = g_place != nullptr ? g_place() : Place{};
        std::lock_guard<std::mutex> lock(g_mutex);
        return g_heard.idle(seconds(place));
    }

    bool unheard(const std::string &text)
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        return g_heard.lost(text);
    }

    void sayOnceInFront(const std::string &text, const std::string &why)
    {
        if (g_transcript != nullptr)
            return say(text, false, why);
        std::lock_guard<std::mutex> lock(g_mutex);
        g_held = {text, why, std::chrono::steady_clock::now() + std::chrono::seconds(5)};
    }

    void silence()
    {
        const Place place = g_place != nullptr ? g_place() : Place{};
        std::vector<std::string> cut;
        {
            std::lock_guard<std::mutex> lock(g_mutex);
            dropWaiting();
            g_queue.push_back({{}, false, true, false});
            cut = g_heard.cut(seconds(place));
        }
        g_wake.notify_one();
        logCut(cut);
    }

    void note(const std::string &text)
    {
        if (g_transcript == nullptr)
            return;
        {
            std::lock_guard<std::mutex> lock(g_mutex);
            g_queue.push_back({text, false, false, true});
        }
        g_wake.notify_one();
    }

    std::string backendName()
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        return g_backend;
    }
}
