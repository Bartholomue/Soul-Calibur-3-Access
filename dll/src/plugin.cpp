// SC3Access.dll as a plugin of Soulcalibur III Recomp (0.9.0 and later): the one export, sc3_plugin_start, and the wiring of the
// parts. The recomp's interface is its bozo/port/sc3_plugin.h, explained in its PLUGINS.md; this file alone knows of it and
// tells the parts what host.h describes. The game loads loader/'s small DLL from game\plugins, and that loads this one.
//
// Two threads call in: the game's (what it draws, its frames) and the window's (the pads, the engine's keys, its settings
// window). keys.cpp, engine.cpp, speech.cpp and log.cpp lock what both use. Its environment variables: docs/TESTING.md.
#include "ambience.h"
#include "cues.h"
#include "engine.h"
#include "guest.h"
#include "keys.h"
#include "log.h"
#include "menu.h"
#include "pace.h"
#include "player.h"
#include "probe.h"
#include "screen.h"
#include "settings.h"
#include "sounds.h"
#include "speech.h"
#include "testing.h"
#include "utf.h"
#include "version.h"
#include "where.h"

#include "sc3_plugin.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

// The C runtime's own list of what to do as the program ends: run before the DLLs are let go, unlike a DLL's atexit, so
// that the speech thread can still be waited for.
extern "C" int __cdecl _crt_atexit(void(__cdecl *)(void));

namespace
{
    constexpr const char *kVersion = SC3_ACCESS_VERSION;
    const sc3_host *g_game = nullptr; // valid for the whole run
    bool g_probe = false, g_testing = false;
    std::atomic<bool> g_attached{false};

    // The folder this DLL is in, with its last slash.
    std::string dllFolder()
    {
        HMODULE self = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           reinterpret_cast<LPCWSTR>(&dllFolder), &self);
        std::wstring path(32768, L'\0');
        path.resize(GetModuleFileNameW(self, path.data(), static_cast<DWORD>(path.size())));
        const size_t slash = path.find_last_of(L"\\/");
        return slash == std::wstring::npos ? std::string() : sc3a::utf8(path.substr(0, slash + 1));
    }

    // The addresses, from the recomp's sc3_addresses.txt (0.9.3; the same since 0.3.0), by the program the disc starts.
    // The interface doesn't tell them.
    bool describeDisc(const sc3_host &host)
    {
        struct Disc
        {
            const char *boot, *title; // the title tells a fan mod from the disc it is made of: its memory may differ
            const char *serial;
            uint32_t text, textState, labels, twoD, frameKick, frameNumber, scene, screenMode, fightPhase;
        };
        static constexpr Disc kDiscs[] = {
            {"SLUS_212.16", "Soulcalibur III (USA)", "SLUS-21216",
             0x11EA80, 0x468540, 0x1388E8, 0x5BEDD0, 0x10F098, 0x46E608, 0x4EE008, 0x469230, 0x4ED6E8},
            {"SLUS_212.16", nullptr, "SLUS-21216-AE",
             0x11EA80, 0x468540, 0x1388E8, 0x5BEDD0, 0x10F098, 0x46E608, 0x4EE008, 0x469230, 0x4ED6E8},
            {"SCES_533.12", "Soulcalibur III (Europe, Australia)", "SCES-53312",
             0x11EA88, 0x46DD40, 0x138808, 0x5BCE50, 0x10F0A0, 0x473E08, 0x4F3808, 0x46EA30, 0x4F2EE8},
            {"SCES_533.12", nullptr, "SCES-53312-RAE",
             0x11EA88, 0x46DD40, 0x138808, 0x5BCE50, 0x10F0A0, 0x473E08, 0x4F3808, 0x46EA30, 0x4F2EE8},
            {"SCKA_200.59", nullptr, "SCKA-20059",
             0x11EA88, 0x46DB40, 0x1389D8, 0x5BCC50, 0x10F0A0, 0x473C08, 0x4F3BC8, 0x46E830, 0x4F32A8},
        };
        for (const Disc &d : kDiscs)
        {
            if (std::strcmp(d.boot, host.boot) != 0 || (d.title != nullptr && std::strcmp(d.title, host.title) != 0))
                continue;
            Sc3aHost &h = sc3a::guest::g_host;
            h.title = host.title, h.boot_elf = host.boot, h.serial = d.serial;
            h.addr_text = d.text, h.addr_text_state = d.textState, h.addr_labels = d.labels, h.addr_two_d = d.twoD;
            h.addr_frame_kick = d.frameKick, h.addr_frame_number = d.frameNumber, h.addr_scene = d.scene;
            h.addr_screen_mode = d.screenMode, h.addr_fight_phase = d.fightPhase;
            return true;
        }
        return false;
    }

    void __cdecl detach()
    {
        if (!g_attached.exchange(false))
            return;
        if (g_probe)
            sc3a::probe::detach();
        sc3a::player::stop();
        sc3a::speech::stop();
        sc3a::log::close();
    }

    // Once, at the first call from the game: its memory is known only then.
    void attach(uint8_t *rdram)
    {
        if (g_attached)
            return;
        sc3a::guest::g_host.rdram = rdram;
        const std::string folder = dllFolder();
        sc3a::log::open(folder, "SC3Access");
        sc3a::log::line("Soulcalibur III Access %s on %s (%s), recomp %s", kVersion, g_game->title, g_game->boot,
                        sc3a::where::recompVersion(g_game->version).c_str());
        if (const char *p = std::getenv("SC3_ACCESS_PROBE"); p != nullptr && *p != '\0')
        {
            g_probe = true;
            sc3a::probe::attach(p);
        }
        g_testing = sc3a::testing::attach();
        sc3a::speech::setPlace([] { return sc3a::speech::Place{sc3a::where::now(), sc3a::where::frameNumber()}; });
        sc3a::speech::start(folder);
        sc3a::settings::load(folder);
        sc3a::player::start();
        // Play SC3 Access.exe has just said the version, and warned of another disc. The keys come after the memory card check (screen.cpp).
        const bool launched = std::getenv("SC3_ACCESS_LAUNCHED") != nullptr;
        std::string words = launched ? std::string() : std::string("Soulcalibur III Access ") + kVersion + " loaded.";
        if (const std::string disc = sc3a::menu::discInWords(); !disc.empty())
            words += (words.empty() ? "" : " ") + disc;
        sc3a::speech::sayOnceInFront(words, "start");
        _crt_atexit(&detach);
        g_attached = true;
    }

    // Whether this PC keeps up with the game, in the log.
    void keepPace(uint32_t frame)
    {
        static sc3a::Pace pace;
        constexpr uint32_t kTicks = 0x46E5F0; // in a frame (docs/GAME.md)
        const float ticks = sc3a::guest::f32(kTicks);
        const auto now = std::chrono::steady_clock::now().time_since_epoch();
        const auto news = pace.frame(ticks >= 1.0f && ticks <= 8.0f ? ticks : 1.0f,
                                     static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(now).count()));
        if (news == sc3a::Pace::News::None)
            return;
        const double percent = static_cast<double>(pace.rate()) / 0.6;
        sc3a::log::line(news == sc3a::Pace::News::Recovered ? "SPEED: full again, %.0f%% (frame %u)"
                        : news == sc3a::Pace::News::Slow    ? "SPEED: this PC doesn't keep up, the game runs at %.0f%%: what is said comes later too (frame %u)"
                                                            : "SPEED: still %.0f%% (frame %u)",
                        percent, frame);
    }

    void tell(const Sc3aEvent &e)
    {
        if (g_probe)
            sc3a::probe::event(e);
        if (e.kind == SC3A_EV_FRAME)
        {
            if (g_testing)
                sc3a::testing::frame();
            sc3a::screen::frameBegins(e.a[0]);
            sc3a::ambience::frame(sc3a::settings::value(sc3a::settings::Ambience));
            sc3a::cues::frame(e.a[1]);
            if (sc3a::guest::usaDisc())
                keepPace(e.a[0]);
        }
        sc3a::screen::event(e);
    }

    Sc3aEvent fromCall(uint32_t kind, const sc3_call *call)
    {
        Sc3aEvent e{};
        e.kind = kind;
        e.ra = g_game->reg(call, 31);
        e.sp = g_game->reg(call, 29);
        return e;
    }

    // ---- The game's thread ----

    void textCalled(sc3_call *call, void *)
    {
        attach(call->rdram);
        Sc3aEvent e = fromCall(SC3A_EV_TEXT, call);
        e.a[0] = g_game->reg(call, 4), e.a[1] = g_game->reg(call, 5), e.a[2] = g_game->reg(call, 6);
        const bool drawn = e.a[0] != 0; // mode 0 only measures
        if (drawn)
            tell(e);
        g_game->call_original(call);
        if (!drawn)
            return;
        e.kind = SC3A_EV_TEXT_DONE;
        e.a[1] = e.sp, e.a[2] = 0;
        tell(e);
    }

    void textPiece(const char *text, size_t length, float x, float y, void *)
    {
        if (!g_attached)
            return;
        Sc3aEvent e{};
        e.kind = SC3A_EV_TEXT_PIECE;
        e.text = text, e.length = static_cast<uint32_t>(length), e.x = x, e.y = y;
        tell(e);
    }

    void labelsCalled(sc3_call *call, void *)
    {
        attach(call->rdram);
        Sc3aEvent e = fromCall(SC3A_EV_LABELS, call);
        e.a[0] = g_game->reg(call, 4), e.a[1] = g_game->reg(call, 5), e.a[2] = g_game->reg(call, 6);
        e.a[3] = sc3a::guest::u32(sc3a::guest::g_host.addr_two_d + 0x4C);
        tell(e);
        g_game->call_original(call);
    }

    // The window's pads come only while the window has the focus: what was held as it lost it would stay held for us.
    constexpr int kPlayers = 2, kPadsGone = 10; // frames
    std::atomic<int> g_sincePad[kPlayers];

    void releasePads()
    {
        for (int player = 0; player < kPlayers; ++player)
            if (g_sincePad[player].fetch_add(1) == kPadsGone)
            {
                Sc3aPad none{};
                none.player = static_cast<uint32_t>(player);
                none.rx = none.ry = none.lx = none.ly = 0x80;
                sc3a::keys::pad(none);
            }
    }

    void frameKicked(sc3_call *call, void *)
    {
        attach(call->rdram);
        releasePads();
        Sc3aEvent e = fromCall(SC3A_EV_FRAME, call);
        e.a[0] = sc3a::guest::u32(sc3a::guest::g_host.addr_frame_number);
        e.a[1] = sc3a::guest::u32(sc3a::guest::g_host.addr_scene);
        tell(e);
        // What we want the game to do (its menu sounds), a few calls at most. The interface puts the registers back, but for
        // the two we set first.
        Sc3aCall wanted{};
        for (int n = 0; n < 4 && sc3a::sounds::next(wanted); ++n)
        {
            const float f12 = g_game->freg(call, 12), f13 = g_game->freg(call, 13);
            g_game->set_freg(call, 12, wanted.f[0]);
            g_game->set_freg(call, 13, wanted.f[1]);
            if (g_game->call_game(call, wanted.address, wanted.a, 4, nullptr) != 0)
                sc3a::log::line("no function of the game at %#x", static_cast<unsigned>(wanted.address));
            g_game->set_freg(call, 12, f12);
            g_game->set_freg(call, 13, f13);
            wanted = {};
        }
        g_game->call_original(call);
    }

    // The game asks for the lines drawn so far many times a frame, once of them between its own setting of the ambience's volume and its sound driver.
    constexpr uint32_t kElapsedLines = 0x148098; // USA, as ambience.cpp
    void linesAsked(sc3_call *call, void *)
    {
        attach(call->rdram);
        if (g_attached)
            sc3a::ambience::again(sc3a::settings::value(sc3a::settings::Ambience));
        g_game->call_original(call);
    }

    // ---- The window's thread ----

    void padRead(int player, sc3_pad *pad, void *)
    {
        if (!g_attached || player < 0 || player >= kPlayers)
            return;
        g_sincePad[player] = 0;
        Sc3aPad p{};
        p.player = static_cast<uint32_t>(player);
        p.buttons = pad->buttons;
        p.rx = pad->rx, p.ry = pad->ry, p.lx = pad->lx, p.ly = pad->ly;
        static_assert(sizeof p.pressure == sizeof pad->pressure);
        std::memcpy(p.pressure, pad->pressure, sizeof p.pressure);
        sc3a::keys::pad(p);
        pad->buttons = static_cast<uint16_t>(p.buttons);
        pad->rx = p.rx, pad->ry = p.ry, pad->lx = p.lx, pad->ly = p.ly;
        std::memcpy(pad->pressure, p.pressure, sizeof p.pressure);
    }

    void engineEvent(const char *kind, const char *text, void *) // (a notice: any thread)
    {
        if (!g_attached)
            return;
        uint32_t value = 0;
        const uint32_t what = sc3a::engine::event(kind, text, value);
        if (what != 0)
            sc3a::speech::say(sc3a::engine::words(what, value, text == nullptr ? "" : text), true, "engine's key");
    }

    void engineFocus(const sc3_focus *f, void *)
    {
        if (!g_attached)
            return;
        bool interrupt = true;
        const std::string words =
            sc3a::engine::focus({f->section, f->heading, f->label, f->value, f->part, f->description}, interrupt);
        sc3a::speech::say(words, interrupt, "engine's settings");
    }
}

SC3_PLUGIN_EXPORT int sc3_plugin_start(const sc3_host *host)
{
    if (host == nullptr || host->abi < SC3_PLUGIN_ABI || host->size < sizeof(sc3_host) || !describeDisc(*host))
        return 1;
    g_game = host;
    for (std::atomic<int> &since : g_sincePad)
        since = kPadsGone + 1; // none yet: nothing to let go
    const Sc3aHost &h = sc3a::guest::g_host;
    if (host->wrap(h.addr_text, &textCalled, nullptr) != 0 || host->wrap(h.addr_labels, &labelsCalled, nullptr) != 0 ||
        host->wrap(h.addr_frame_kick, &frameKicked, nullptr) != 0)
    {
        host->log("Soulcalibur III Access: this game draws its text another way");
        return 2;
    }
    if (sc3a::guest::usaDisc() && host->wrap(kElapsedLines, &linesAsked, nullptr) != 0)
        host->log("Soulcalibur III Access: the ambience is only corrected once a frame");
    host->on_text(&textPiece, nullptr);
    host->on_pad(&padRead, nullptr);
    host->on_event(&engineEvent, nullptr);
    host->on_focus(&engineFocus, nullptr);
    return 0;
}
