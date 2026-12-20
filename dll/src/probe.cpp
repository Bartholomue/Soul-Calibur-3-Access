// The probe: logs what the game draws, as a diff of the screen. Each frame's text and label items, "+" when one appears,
// "-" when it goes, so the log reads as a story of the screens; also each scene change. tools/logview.py reads it.
//
// Output: the file SC3_ACCESS_PROBE names. One line per change:
//   <frame> SCENE <old> -> <new>
//   <frame> + T ra=<caller> font=<f> col=<c> x=<x> y=<y> arg=<a> "<string>" [w0..w5] fmt="<formatted tail>"
//     a call of the text renderer, as the game makes it.
//     w0..w5 (strings with "%i" only): the argument's first words, with the string a word points to. "#X#Y%i" puts
//     x and y as doubles in w0..w3 and the line's own text (its "$Q2/" button icons still in) at w4.
//   <frame> + P font=<f> rgba=<c> x=<x> y=<y> "<text>"
//     a piece of text as it is drawn, its codes worked out, in pixels
//   <frame> + G file=#<hash> ra=<caller> x=<x> y=<y> : <glyph> <glyph> _ <glyph>...
//     a batch of labels as the outlined font's glyphs (character - 32), "_" at a gap
//   <frame> + L file=<addr>#<hash> pass=<p> st=<s0>,<t0>,<s1>,<t1> x=<x> y=<y> w=<w> h=<h> rgba=<c> ra=<caller>
//     with SC3_ACCESS_PROBE_ITEMS=1, in place of G: each label on its own
//   <frame> - <same item>
//   <frame> W <address> <old> -> <new> (<as floats>)
//     with SC3_ACCESS_PROBE_WATCH=<address>:<bytes>,... (hexadecimal): each 32-bit word there that changed this frame
#include "probe.h"

#include "guest.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <string>
#include <vector>

namespace sc3a::probe
{
    using guest::f32;
    using guest::ptr;
    using guest::u32;
    using guest::u8;

    namespace
    {
        FILE *g_log = nullptr;
        uint32_t g_frame = 0, g_scene = ~0u;
        std::set<std::string> g_shown, g_drawing; // the items of the last frame kicked, of the frame being drawn
        std::string g_pendingText;                // the text event waiting for its TEXT_DONE
        bool g_glyphsOnly = true;                 // labels as glyph runs (SC3_ACCESS_PROBE_ITEMS=1: every item)

        // A string of the game's, printable ASCII as is, anything else written out as \xNN.
        std::string printable(const std::string &text)
        {
            std::string out;
            for (const char ch : text)
            {
                const uint8_t c = static_cast<uint8_t>(ch);
                if (c >= 0x20 && c < 0x7F && c != '\\' && c != '"')
                    out += static_cast<char>(c);
                else
                {
                    char b[8];
                    std::snprintf(b, sizeof(b), "\\x%02X", c);
                    out += b;
                }
            }
            return out;
        }

        std::string guestString(uint32_t address, size_t max = 512) { return printable(guest::text(address, max)); }

        uint32_t fnv(uint32_t address, uint32_t size)
        {
            uint32_t h = 2166136261u;
            if (const uint8_t *p = ptr(address, size))
                for (uint32_t i = 0; i < size; ++i)
                    h = (h ^ p[i]) * 16777619u;
            return h;
        }

        void logLine(const char *sign, const std::string &item)
        {
            if (g_log)
                std::fprintf(g_log, "%u %s %s\n", g_frame, sign, item.c_str());
        }

        void onText(const Sc3aEvent &e)
        {
            const uint32_t t = guest::g_host.addr_text_state;
            char head[192];
            std::snprintf(head, sizeof(head), "T ra=%06X font=%u col=%u x=%.0f y=%.0f arg=%08X ", e.ra, u8(t), u8(t + 1),
                          f32(t + 0x30), f32(t + 0x34), e.a[2]);
            g_pendingText = std::string(head) + "\"" + guestString(e.a[1]) + "\"";
            // %i: the argument words, and the strings they point to (a message line, its icon codes still in).
            if (guestString(e.a[1]).find("%i") != std::string::npos)
                for (uint32_t k = 0; k < 6; ++k)
                {
                    const uint32_t w = u32(e.a[2] + k * 4);
                    char wb[32];
                    std::snprintf(wb, sizeof(wb), " w%u=%08X", k, w);
                    g_pendingText += wb;
                    if (guest::isPointer(w))
                        g_pendingText += "\"" + guestString(w, 80) + "\"";
                }
        }

        void onTextDone(const Sc3aEvent &e)
        {
            // The renderer's frame is sp - 0x4D0; its buffer (+0x10) holds the last piece it formatted and drew.
            std::string item = g_pendingText;
            if (item.find('#') != std::string::npos || item.find('$') != std::string::npos || item.find('%') != std::string::npos)
                item += " fmt=\"" + guestString(e.a[1] - 0x4D0u + 0x10u, 256) + "\"";
            g_pendingText.clear();
            g_drawing.insert(item);
        }

        // A formatted piece (the textDraw hook): what is drawn, where.
        void onTextPiece(const Sc3aEvent &e)
        {
            const uint32_t t = guest::g_host.addr_text_state;
            char head[160];
            std::snprintf(head, sizeof(head), "P font=%u rgba=%08X x=%.0f y=%.0f ", u8(t), u32(t + 0x58),
                          e.x, e.y);
            g_drawing.insert(std::string(head) + "\"" + printable(std::string(e.text, std::min<size_t>(e.length, 512))) + "\"");
        }

        // A labels batch as glyph numbers, in item order, "_" where the gap to the next is wider than a glyph: the outlined
        // font's text before decoding.
        std::string glyphRun(uint32_t items, int32_t count, float &x0, float &y0)
        {
            std::string out;
            float lastRight = 0;
            for (int32_t i = 0; i < count && i < 256; ++i)
            {
                const guest::Label l = guest::label(items, i);
                if (i == 0)
                    x0 = l.x, y0 = l.y;
                else if (l.x - lastRight > 6.0f)
                    out += "_ ";
                lastRight = l.x + l.width;
                out += std::to_string(l.glyph) + " ";
            }
            return out;
        }

        void onLabels(const Sc3aEvent &e)
        {
            const uint32_t items = e.a[0], file = e.a[3];
            const int32_t count = static_cast<int32_t>(e.a[1]);
            const uint32_t fileHash = fnv(file, 256);
            if (g_glyphsOnly)
            {
                float x0 = 0, y0 = 0;
                const std::string run = glyphRun(items, count, x0, y0);
                char b[96];
                std::snprintf(b, sizeof(b), "G file=#%08X ra=%06X x=%.0f y=%.0f : ", fileHash, e.ra, x0, y0);
                g_drawing.insert(b + run);
                return;
            }
            for (int32_t i = 0; i < count && i < 256; ++i)
            {
                const uint32_t it = items + static_cast<uint32_t>(i) * 0x28u;
                char b[320];
                std::snprintf(b, sizeof(b), "L file=%06X#%08X pass=%d st=%.4f,%.4f,%.4f,%.4f x=%.0f y=%.0f w=%.0f h=%.0f rgba=%08X ra=%06X",
                              file, fileHash, static_cast<int8_t>(u8(it + 0x24)), f32(it + 8), f32(it + 0xC), f32(it + 0x10),
                              f32(it + 0x14), f32(it), f32(it + 4), f32(it + 0x1C), f32(it + 0x20), u32(it + 0x18), e.ra);
                g_drawing.insert(b);
            }
        }

        // SC3_ACCESS_PROBE_DUMP=<frame>,<frame>,...: guest RAM (32 MiB) written beside the log as <log>.<frame>.ram at the
        // end of those frames, to find a menu's state by comparing dumps (the Command List's cursor, for one).
        std::set<uint32_t> g_dumpFrames;
        std::string g_logPath;

        void dumpRam()
        {
            if (!g_dumpFrames.count(g_frame))
                return;
            g_dumpFrames.erase(g_frame);
            const uint32_t size = 32u << 20;
            if (const uint8_t *p = ptr(0, size))
                if (FILE *f = std::fopen((g_logPath + "." + std::to_string(g_frame) + ".ram").c_str(), "wb"))
                {
                    std::fwrite(p, 1, size, f);
                    std::fclose(f);
                }
        }

        // SC3_ACCESS_PROBE_WATCH=<address>:<bytes>,...: how the game's state moves, word by word, without a dump a frame.
        double asFloat(uint32_t word)
        {
            float f = 0;
            std::memcpy(&f, &word, sizeof(f));
            return f;
        }
        struct Watched
        {
            uint32_t address;
            std::vector<uint32_t> words;
        };
        std::vector<Watched> g_watched;

        void watch()
        {
            for (Watched &w : g_watched)
                for (size_t i = 0; i < w.words.size(); ++i)
                {
                    const uint32_t a = w.address + static_cast<uint32_t>(i) * 4, now = u32(a), was = w.words[i];
                    if (now == was)
                        continue;
                    w.words[i] = now;
                    if (g_log)
                        std::fprintf(g_log, "%u W %06X %X -> %X (%.2f -> %.2f)\n", g_frame, a, was, now, asFloat(was), asFloat(now));
                }
        }

        void onFrame(const Sc3aEvent &e)
        {
            g_frame = e.a[0];
            dumpRam();
            watch();
            if (e.a[1] != g_scene)
            {
                if (g_log)
                    std::fprintf(g_log, "%u SCENE %u -> %u\n", g_frame, g_scene, e.a[1]);
                g_scene = e.a[1];
            }
            for (const std::string &s : g_shown)
                if (!g_drawing.count(s))
                    logLine("-", s);
            for (const std::string &s : g_drawing)
                if (!g_shown.count(s))
                    logLine("+", s);
            g_shown.swap(g_drawing);
            g_drawing.clear();
            if (g_log)
                std::fflush(g_log);
        }
    }

    void attach(const std::string &path)
    {
        if (const char *v = std::getenv("SC3_ACCESS_PROBE_ITEMS"); v && *v == '1')
            g_glyphsOnly = false;
        g_log = std::fopen(path.c_str(), "w");
        g_logPath = path;
        if (const char *v = std::getenv("SC3_ACCESS_PROBE_DUMP"))
            for (const char *c = v; *c;)
            {
                char *end = nullptr;
                const unsigned long n = std::strtoul(c, &end, 10);
                if (end == c)
                    break;
                g_dumpFrames.insert(static_cast<uint32_t>(n));
                c = *end == ',' ? end + 1 : end;
            }
        if (const char *v = std::getenv("SC3_ACCESS_PROBE_WATCH"))
            for (const char *c = v; *c;)
            {
                char *end = nullptr;
                const unsigned long address = std::strtoul(c, &end, 16);
                if (*end != ':')
                    break;
                const unsigned long bytes = std::strtoul(end + 1, &end, 16);
                g_watched.push_back({static_cast<uint32_t>(address), std::vector<uint32_t>(bytes / 4)});
                c = *end == ',' ? end + 1 : end;
            }
        if (g_log)
            std::fprintf(g_log, "# SC3Access probe: %s (%s, %s)\n", guest::g_host.title, guest::g_host.boot_elf,
                         guest::g_host.serial);
    }

    void event(const Sc3aEvent &e)
    {
        switch (e.kind)
        {
        case SC3A_EV_TEXT: onText(e); break;
        case SC3A_EV_TEXT_DONE: onTextDone(e); break;
        case SC3A_EV_LABELS: onLabels(e); break;
        case SC3A_EV_FRAME: onFrame(e); break;
        case SC3A_EV_TEXT_PIECE: onTextPiece(e); break;
        default: break;
        }
    }

    void detach()
    {
        if (g_log)
        {
            std::fclose(g_log);
            g_log = nullptr;
        }
    }
}
