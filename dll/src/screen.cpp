#include "screen.h"
#include "buttons.h"
#include "chronicles.h"
#include "colors.h"
#include "competition.h"
#include "creator.h"
#include "cues.h"
#include "effects.h"
#include "fight.h"
#include "glossary.h"
#include "guest.h"
#include "keys.h"
#include "log.h"
#include "looks.h"
#include "menu.h"
#include "missions.h"
#include "movelist.h"
#include "museum.h"
#include "quicktime.h"
#include "rows.h"
#include "select.h"
#include "settings.h"
#include "shop.h"
#include "sounds.h"
#include "speech.h"
#include "textbox.h"
#include "where.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace sc3a::screen
{
    using guest::f32;
    using guest::u32;
    using guest::u8;

    namespace
    {
        // SC3_ACCESS_DEBUG=1: the log shows the DLL's view of the screen.
        bool debugging()
        {
            static const bool on = [] {
                const char *v = std::getenv("SC3_ACCESS_DEBUG");
                return v != nullptr && *v == '1';
            }();
            return on;
        }

        // ---- what was drawn

        enum class Kind
        {
            Text,  // the text renderer (fonts 0-5): menu items, titles, messages
            Label, // the outlined font drawn as label sprites: help lines, descriptions, the button bar
        };

        struct Item
        {
            Kind kind = Kind::Text;
            int font = 0;
            uint32_t rgba = 0;
            float x = 0, y = 0;
            std::string text;
            bool hint = false; // a button hint of the bar ("Confirm", "Back"): its label starts with the button's icon
            bool icon = false;   // a picture of a button (font 1's characters 05-08, A8-B2): "A", "hold A", "right"
            bool prompt = false; // pictures alone: a button prompt to answer now (a quick-time event), said at once
            std::vector<std::string> help;    // a hint's: "L1 or R1: Change Costume" (buttons.h)
            std::vector<std::string> buttons; // the move buttons its "$Q" icons put in its words ("A"): drawn again as font 1's pictures
            size_t pictured = 0;              // letters of its text that are the names of such icons
        };

        // Alpha is the top byte (0x80 opaque). Screens left behind a submenu are still drawn, at alpha 0: Mode Select
        // under Options keeps its yellow "Options". What is not visible is not on the screen.
        bool visible(uint32_t rgba) { return (rgba >> 24) >= 0x10; }

        uint32_t g_frame = 0, g_scene = ~0u;
        constexpr uint32_t kShopScene = shop::kScene; // the Shop's three counters and its dialogs
        shop::State g_shop;                           // this frame's
        constexpr uint32_t kFightScene = guest::kFightScene; // and the Museum's character viewer
        constexpr uint32_t kGalleryScene = 31; // the Museum's Art Gallery
        constexpr uint32_t kMenuScene = 7;  // Mode Select and the menus under it
        constexpr uint32_t kCreditsScene = 46;
        constexpr uint32_t kCardScene = 35, kNamcoScene = 49; // as the game starts: the memory card's check, and "Produced by NAMCO" some 7 seconds later
        constexpr uint32_t kSelectScene = 11; // the character, weapon and stage selects
        const char *const kBanner = "SELECT CHARACTER"; // fades in and out over the character select when it opens
        const char *const kWeaponBanner = "SELECT WEAPON"; // the same over the weapon select
        select::State g_select; // the character select, while it is on the screen
        missions::State g_missions; // Soul Arena's Mission Select
        museum::State g_museum;     // the Museum's gallery and events
        uint32_t g_arrivals = 0; // how often our menu has closed: what a part remembers having said is forgotten then (arrive())

        bool speaker(const Item &i); // who speaks in Chronicles' stories (below)
        bool silence(const Item &i); // a page of theirs without a word: "...", "!!"

        // The game's bytes as UTF-8 text: printable ASCII kept, the font's own signs mapped, anything else dropped for
        // now. Runs of spaces become one.
        std::string clean(const std::string &raw)
        {
            std::string out;
            for (size_t i = 0; i < raw.size(); ++i)
            {
                const unsigned char c = static_cast<unsigned char>(raw[i]);
                if (raw.compare(i, 3, "$&\\") == 0) // the font's copyright sign (USA disc)
                {
                    out += "\xC2\xA9";
                    i += 2;
                }
                else if (c == '\\') // the same by itself, in the credits
                    out += "\xC2\xA9";
                else if (c == '{' || c == '}') // round a mode's name ("available in {Museum}")
                    continue;
                else if (c >= 0xC0) // Latin-1 letters (USA disc: "DOPPELG\xC4NGER"), as UTF-8
                {
                    out += static_cast<char>(0xC0 | (c >> 6));
                    out += static_cast<char>(0x80 | (c & 0x3F));
                }
                else if (c == 0xA5 && !out.empty() && std::isalpha(static_cast<unsigned char>(out.back())) && i + 1 < raw.size() &&
                         std::isalpha(static_cast<unsigned char>(raw[i + 1]))) // the dot in "HEAL\xA5" "DO", whom the speeches call Heal-do
                    out += '-';
                else if (c == 0x02) // the Roman numeral of "SOULCALIBUR III" (USA disc), drawn tight on the VS screen
                    out += (!out.empty() && std::isalpha(static_cast<unsigned char>(out.back())) ? " III" : "III");
                else if (c >= 0x20 && c < 0x7F && !(c == ' ' && !out.empty() && out.back() == ' '))
                {
                    // No space before a full stop or comma (left by an icon's name at the end of a sentence: "perhaps
                    // back hold back A .").
                    if ((c == '.' || c == ',' || c == '!' || c == '?') && out.size() >= 2 && out.back() == ' ' &&
                        std::isalnum(static_cast<unsigned char>(out[out.size() - 2])))
                        out.pop_back();
                    out += static_cast<char>(c);
                }
            }
            size_t b = out.find_first_not_of(' '), e = out.find_last_not_of(' ');
            out = b == std::string::npos ? std::string() : out.substr(b, e - b + 1);
            // "---": nothing set (a Controller Settings button with no move assigned).
            if (out.size() >= 2 && out.find_first_not_of('-') == std::string::npos)
                return "none";
            // Nothing to say in an item of symbols alone (a lone "$" the title screen draws).
            bool word = false;
            for (unsigned char c : out)
                word = word || std::isalnum(c);
            return word ? out : std::string();
        }

        // ---- button icons

        // "$Q<n>/" in a line draws a picture of a pad button (or of A, B, K, G in move lists) between the pieces of
        // text: the pieces alone read "Press  to create new". Seen drawn with every n on the USA disc.
        std::string iconName(int n)
        {
            static const char *const pad[] = {"START", "SELECT", "Square", "Triangle", "Cross", "Circle", "R1",
                                              "R2", "L1", "L2", "R3", "L3", "right stick"};
            if (n >= 0 && n < 13)
                return pad[n];
            if (n >= 18 && n <= 21) // the button bar's (USA: "$Q18$Q20/ Confirm", "$Q19$Q21/ Back")
                return n == 18 ? "Cross" : n == 19 ? "Triangle" : n == 20 ? "Circle" : "Square";
            if (n == 51) // (the D-pad's arrows on the bar, USA: "$Q51/ Select", "$Q53/ Change setting")
                return "Up or Down";
            if (n == 53)
                return "Left or Right";
            if (n == 55)
                return "D-pad"; // the Museum's Camera (USA)
            if (n >= 24 && n <= 49) // a move's command, as the move list draws it (the Tutorial's "{c100}")
                return movelist::iconWords(n);
            return "button";
        }


        // The address of the line a text call draws through "%i" (a message line: "#X#Y%i" with x and y as doubles,
        // then the line's address), or 0 when the codes before it are not ones whose arguments are known.
        uint32_t lineSource(const std::string &raw, uint32_t arg)
        {
            uint32_t off = 0;
            for (size_t i = 0; i + 1 < raw.size(); ++i)
            {
                const char c = raw[i + 1];
                if (raw[i] == '#')
                {
                    if (c == 'X' || c == 'Y')
                        off = ((off + 7u) & ~7u) + 8u;
                    else if (c != 'C' && c != 'Z')
                        return 0;
                    ++i;
                }
                else if (raw[i] == '%')
                    return c == 'i' ? u32(arg + ((off + 3u) & ~3u)) : 0;
                else if (raw[i] == '$')
                    return 0;
            }
            return 0;
        }

        // The current text call's line cut at its icons: the text between them and the icons, in order. The pieces
        // drawn are matched to the parts to know where the icons were.
        constexpr size_t kLineBytes = 256; // as much of a line as is looked at for icons
        std::vector<std::string> g_parts;
        std::vector<int> g_icons;
        std::vector<bool> g_slides; // whether icon k is small: a slide from that button into the next, in one motion
        size_t g_part = 0, g_partAt = 0;

        // A part without the codes round a small picture ("$z0.75/0.75$D3/", "$U3$z1.0/1.0/"): their full stops aren't the sentence's.
        std::string withoutSizes(const std::string &part)
        {
            std::string out;
            for (size_t i = 0; i < part.size(); ++i)
            {
                const char code = part[i] == '$' && i + 1 < part.size() ? part[i + 1] : '\0';
                if (code != 'z' && code != 'D' && code != 'U')
                {
                    out += part[i];
                    continue;
                }
                size_t j = i + 2;
                const auto number = [&] {
                    const size_t from = j;
                    while (j < part.size() && (std::isdigit(static_cast<unsigned char>(part[j])) || (part[j] == '.' && j > from && j + 1 < part.size() && std::isdigit(static_cast<unsigned char>(part[j + 1])))))
                        ++j;
                };
                number();
                if (code == 'z' && j < part.size() && part[j] == '/')
                    ++j, number();
                if (j < part.size() && part[j] == '/')
                    ++j;
                i = j - 1;
            }
            return out;
        }

        void readIcons(uint32_t source)
        {
            g_parts.clear();
            g_icons.clear();
            g_part = g_partAt = 0;
            if (!guest::isPointer(source))
                return;
            const std::string line = guest::text(source, kLineBytes);
            if (line.find("$Q") == std::string::npos)
                return;
            buttons::Line cut = buttons::split(line);
            // "$z0.75/0.75$D3/$Q34$U3$z1.0/1.0/$Q33/", which the Tutorial makes of the disc's "<s$Q34/s>$Q33/": from B to A in one motion.
            g_slides.clear();
            for (std::string &part : cut.parts)
                g_slides.push_back(part.find("$z0.75/0.75") != std::string::npos), part = withoutSizes(part);
            g_parts.swap(cut.parts);
            g_icons.swap(cut.icons);
        }

        // Before icon k of the line: pad buttons side by side are alternatives ("$Q18$Q20/": Cross or Circle); a move's
        // command is a sequence ("$Q27/$Q40/$Q33/": back hold back A).
        std::string iconJoin(bool first, size_t k)
        {
            if (first)
                return " ";
            return g_icons[k] < 24 && g_icons[k - 1] < 24 ? "or " : "";
        }

        Item g_textItem; // the text call being drawn

        // Icon k's words, and a move button's kept with the item: the game draws those again over the text, as font 1's
        // pictures (Mission 06's "Use Soul Charge ($Q33/+$Q34/+$Q35/)": "A", "B" and "K" at y 207). joinIcons() drops them.
        std::string iconWords(size_t k)
        {
            std::string words = iconName(g_icons[k]);
            const std::string button = words.compare(0, 5, "hold ") == 0 ? words.substr(5) : words; // (the dark picture: the Tutorial's Hold Input Moves)
            if (button == "A" || button == "B" || button == "K" || button == "G")
                g_textItem.buttons.push_back(words);
            if (g_slides[k]) // as in the Command List (movelist::spokenCommand())
                words = "slide " + words;
            return words;
        }

        // The icons before a piece: those of the parts the piece is not in.
        std::string iconsBefore(const std::string &piece)
        {
            std::string out;
            while (g_part + 1 < g_parts.size())
            {
                const size_t at = g_parts[g_part].find(piece, g_partAt);
                if (at != std::string::npos && !piece.empty())
                {
                    g_partAt = at + piece.size();
                    break;
                }
                out += iconJoin(out.empty(), g_part) + iconWords(g_part) + " ";
                ++g_part;
                g_partAt = 0;
            }
            return out;
        }

        // The icons at the end of the line, after the last piece.
        std::string iconsAfter()
        {
            std::string out;
            while (g_part < g_icons.size())
            {
                out += iconJoin(out.empty(), g_part) + iconWords(g_part) + " ";
                ++g_part;
            }
            g_parts.clear();
            g_icons.clear();
            return out;
        }

        // Font 1 has pictures of the move buttons as characters, drawn alone ("#F$P0#X#Y#Z#C%c"): 05 G, 06 A, 07 B,
        // 08 K, and with 0x80 the dark one, hold (the Command List's HELP page, checked against its words).
        //
        // Its other pictures (drawn on Mode Select in place of the items, USA): A8-AF a D-pad with up, up and down, down,
        // left and right, left, all four, right, none lit; B0-B2 Circle, Cross, Triangle. Tales of Souls' quick-time
        // prompts are these at the top right ("\xAE" "\x05": right, G).
        std::string fontIcon(const std::string &text)
        {
            if (text.size() != 1)
                return text;
            const unsigned char c = static_cast<unsigned char>(text[0]), b = c & 0x7F;
            if (c >= 0xA8 && c <= 0xAF)
            {
                const char *const pad[] = {"up", "up and down", "down", "left and right", "left", "all directions", "right",
                                           "directional buttons"};
                return pad[c - 0xA8];
            }
            if (c >= 0xB0 && c <= 0xB2)
            {
                const char *const buttons[] = {"Circle", "Cross", "Triangle"};
                return buttons[c - 0xB0];
            }
            if (b < 5 || b > 8)
                return text;
            const char *const names[] = {"G", "A", "B", "K"};
            return std::string(c & 0x80 ? "hold " : "") + names[b - 5];
        }

        // ---- the frame being drawn

        std::vector<Item> g_drawing;
        // The left arrows (font 1's 0x94) drawn this frame, and those of the frame being built: the game draws the pair
        // around the selected setting's value (Controller Settings), whatever its colour.
        std::vector<std::pair<float, float>> g_arrowsDrawing, g_arrows;
        std::string g_coinsDrawing, g_coins; // the count beside a coin's picture in a battle under COIN COLLECTOR ("54"), the same way: coins()
        bool g_inText = false;    // between a text call and its end: its pieces join into one item (g_textItem)
        bool g_textHasPiece = false;

        // An item of this frame, when there is something to see and to say. (Its place must be a number: everything
        // below sorts and compares places.)
        void draw(const Item &i)
        {
            if (!i.text.empty() && visible(i.rgba) && std::isfinite(i.x) && std::isfinite(i.y))
                g_drawing.push_back(i);
        }

        void addIcons(const std::string &words)
        {
            g_textItem.text += words;
            g_textItem.pictured += words.size();
        }

        void beginText()
        {
            g_inText = true;
            g_textHasPiece = false;
            g_textItem = Item{};
        }

        void endText()
        {
            // A line of buttons ("$Q8$Q6Turn data OFF $Q19$Q21Back") is none of the screen's text: tellButtons().
            if (buttons::Help help = buttons::read({g_parts, g_icons}, &iconName); g_inText && g_textHasPiece && help.help)
                g_textItem.hint = true, g_textItem.help = std::move(help.phrases);
            if (g_inText && g_textHasPiece && !g_icons.empty())
                addIcons(iconsAfter());
            g_parts.clear();
            g_icons.clear();
            if (g_inText && g_textHasPiece)
            {
                if (g_textItem.font == 1 && g_textItem.text == "\x94" && visible(g_textItem.rgba))
                    g_arrowsDrawing.emplace_back(g_textItem.x, g_textItem.y);
                // "\x03" is the "x" of "x54". It changes with every hit, coin by coin: none of the screen's text.
                if (g_scene == guest::kFightScene && g_textItem.font == 1 && g_textItem.text.size() > 1 && g_textItem.text[0] == '\x03' &&
                    g_textItem.text.find_first_not_of("0123456789", 1) == std::string::npos)
                {
                    if (visible(g_textItem.rgba))
                        g_coinsDrawing = g_textItem.text.substr(1);
                    g_inText = false;
                    return;
                }
                if (g_textItem.font == 1)
                {
                    // The D-pad and pad button pictures are read as prompts, at the top of the screen: lower down they
                    // are the button bar's ("Mode Select" has a D-pad before it).
                    const bool bar = g_textItem.text.size() == 1 && static_cast<unsigned char>(g_textItem.text[0]) >= 0xA8 &&
                                     g_textItem.y >= 80.0f;
                    const std::string named = bar ? g_textItem.text : fontIcon(g_textItem.text);
                    g_textItem.icon = named != g_textItem.text;
                    g_textItem.text = named;
                }
                // Someone the story doesn't name yet: "????" on the speaker's plate (chronicle 8).
                if (g_textItem.text.size() >= 2 && g_textItem.text.find_first_not_of('?') == std::string::npos && speaker(g_textItem))
                    g_textItem.text = "Unknown";
                if (!silence(g_textItem))
                    g_textItem.text = clean(g_textItem.text);
                draw(g_textItem);
            }
            g_inText = false;
        }

        // The call's item, at this place of the game's, in the text renderer's font and colour of the moment.
        void startItem(float x, float y)
        {
            const uint32_t t = guest::g_host.addr_text_state;
            g_textItem.kind = Kind::Text;
            g_textItem.font = u8(t);
            g_textItem.rgba = u32(t + 0x58);
            g_textItem.x = x;
            g_textItem.y = y;
            g_textHasPiece = true;
        }

        void onPiece(const Sc3aEvent &e)
        {
            const std::string piece(e.text, std::min<size_t>(e.length, 512));
            if (!g_inText) // a piece outside a call we saw: keep it on its own
                beginText();
            if (!g_textHasPiece)
                startItem(e.x, e.y);
            else if (g_scene == kCreditsScene && e.x > g_textItem.x && !g_textItem.text.empty()) // "Production Manager", and further right its name
                g_textItem.text += ": ";
            if (!g_icons.empty())
                addIcons(iconsBefore(piece));
            g_textItem.text += piece;
        }

        // The line a button's label is drawn from, with the pictures' codes (USA): "$Q8/$Q6/ Change Costume". The label itself has no trace of
        // them. From the stack of what draws it (docs/GAME.md, "The button bar").
        std::string hintLine(const Sc3aEvent &e)
        {
            constexpr uint32_t kFrame = 0x8740, kCaller = 0x10, kLineSlot = 0x20, kDraws = 0x18CC80, kDrawsEnd = 0x18CE40;
            constexpr uint32_t kOtherSlot = 0x28, kOther = 0x18D090, kOtherEnd = 0x18D290; // another that draws such lines (Color Edit's): it has the line itself
            const uint32_t caller = u32(e.sp + kFrame + kCaller), slot = u32(e.sp + kFrame - kLineSlot);
            if (const uint32_t line = u32(e.sp + kFrame - kOtherSlot); guest::usaDisc() && caller >= kOther && caller < kOtherEnd && guest::isPointer(line))
                return guest::text(line, kLineBytes);
            if (!guest::usaDisc() || caller < kDraws || caller >= kDrawsEnd || !guest::isPointer(slot) || !guest::isPointer(u32(slot)))
                return {};
            return guest::text(u32(slot), kLineBytes);
        }

        // A labels batch of the outlined font is a line of text. A gap wider than a glyph is a space.
        void onLabels(const Sc3aEvent &e)
        {
            const uint32_t items = e.a[0];
            const int32_t count = static_cast<int32_t>(e.a[1]);
            if (count <= 0 || count > 512)
                return;
            Item it;
            it.kind = Kind::Label;
            float lastRight = 0;
            for (int32_t i = 0; i < count; ++i)
            {
                const guest::Label l = guest::label(items, i);
                if (i == 0)
                {
                    it.x = l.x;
                    it.y = l.y;
                    it.rgba = l.rgba;
                    it.hint = l.glyph == 0; // the button icon's cell (drawn as a space)
                }
                else if (l.x - lastRight > 6.0f)
                    it.text += ' ';
                lastRight = l.x + l.width;
                if (l.glyph >= 0 && l.glyph < 95)
                    it.text += static_cast<char>(l.glyph + 32);
            }
            it.text = clean(it.text);
            // (World Competition's have no cell for the icon: "$Q18$Q20/Match Start".)
            if (const std::string line = hintLine(e); it.hint || line.compare(0, 2, "$Q") == 0)
            {
                it.help = buttons::read(buttons::split(line), &iconName).phrases;
                it.hint = it.hint || !it.help.empty();
            }
            draw(it);
        }

        // ---- stable screens

        bool black(uint32_t rgba) { return (rgba & 0x00FFFFFFu) == 0; }
        bool red(uint32_t rgba) { return (rgba & 0x00FFFFFFu) == 0x00007Fu; } // (a timer's last five seconds)

        // The frame's items without shadows and outlines: the same text within 4 pixels is one item, the copy that is
        // not black kept. A shadow can be a stack of copies 2 pixels apart ("FREE TRAINING" on the VS screen: 4 copies
        // over 6 pixels): each copy is compared with the last one merged.
        std::vector<Item> deduped(std::vector<Item> items)
        {
            std::vector<Item> out;
            std::vector<std::pair<float, float>> last; // the last copy merged into each item, where it was
            for (Item &i : items)
            {
                bool merged = false;
                for (size_t k = 0; k < out.size(); ++k)
                {
                    Item &o = out[k];
                    if (o.kind == i.kind && o.text == i.text && std::fabs(last[k].first - i.x) <= 4.0f &&
                        std::fabs(last[k].second - i.y) <= 4.0f)
                    {
                        last[k] = {i.x, i.y};
                        if (black(o.rgba) && !black(i.rgba))
                            o = i;
                        merged = true;
                        break;
                    }
                }
                if (!merged)
                {
                    last.emplace_back(i.x, i.y);
                    out.push_back(std::move(i));
                }
            }
            return out;
        }

        // Identity over frames: kind and text and roughly where (menus slide in: the place is not part of it).
        std::string key(const Item &i) { return std::string(i.kind == Kind::Label ? "L" : "T") + std::to_string(i.font) + ":" + i.text; }

        // A label run's lines joined into paragraphs: lines of the outlined font one under the other (about 20 pixels
        // apart, the same left edge, the same colour) are one text ("Play through each" / "character's unique" /
        // "story."). A dialog's choices are stacked the same way ("Yes" over "No"), but the selected one is drawn in
        // another colour: they stay apart.
        std::vector<Item> paragraphs(std::vector<Item> labels)
        {
            std::sort(labels.begin(), labels.end(), [](const Item &a, const Item &b) { return a.y != b.y ? a.y < b.y : a.x < b.x; });
            std::vector<Item> out;
            for (const Item &l : labels)
            {
                if (!out.empty())
                {
                    Item &p = out.back();
                    const float lastY = p.y + 20.0f * static_cast<float>(std::count(p.text.begin(), p.text.end(), '\n'));
                    // A wrapped line goes on in small letters ("character's unique"); a menu drawn in this font (the
                    // Tutorial's lessons: Movement, Attack, Throws) has a capital on each line and stays apart.
                    if (std::fabs(l.x - p.x) <= 8.0f && l.y - lastY > 10.0f && l.y - lastY < 30.0f &&
                        (l.rgba & 0x00FFFFFFu) == (p.rgba & 0x00FFFFFFu) && !l.text.empty() &&
                        !std::isupper(static_cast<unsigned char>(l.text[0])))
                    {
                        p.text += "\n" + l.text;
                        continue;
                    }
                }
                out.push_back(l);
            }
            for (Item &p : out)
                std::replace(p.text.begin(), p.text.end(), '\n', ' ');
            return out;
        }

        struct Screen
        {
            std::string startMenu;        // the heading of the menu START opens at the character select, while it is open
            std::string title;            // the largest font's text (font 2): "MODE SELECT"
            std::vector<std::string> titles; // every font 2 text (two while screens cross-fade)
            std::string names[2];         // the character select: each player's character, or the panel they are on
            std::string weapons[2];       // and each player's weapon, once they choose one
            std::string rows[2];          // or the one selected in the list of bonus characters, while it is open
            std::string handicaps[2];     // and each player's handicap in versus ("90%"), while they set it
            std::string handicapOf[2];    // the character it is for
            bool list = false;            // two or more items of one menu font: a focus is to be expected
            std::string focus;            // the menu item drawn in the odd colour out
            bool known = false;           // it is from the game's own list (rows.h), not from the colours
            int place = -1;               // which row it is, where rows have the same words (rows.h)
            bool stale = false;           // their list has just scrolled, and its words are still the old ones
            bool blinks = false;          // and its blinking needn't be waited out (not the briefing's units: a menu that opens over them does the same)
            bool scrolling = false;       // that list is drawn, but not yet the row selected in it
            bool weapon = false;          // the focus is a weapon (the weapon select)
            bool stage = false;           // the stage select: the focus is a stage, or empty on an empty panel
            std::string focusValue;       // its setting on the same line ("12", "STEREO"), when it has one
            std::vector<Item> items;      // everything, in reading order
            std::string scrolled;         // the line the player just scrolled into view in a box of story text
            bool scrolledDown = true;     // it came in at the bottom
            bool scrolledBlank = false;   // the box moved, and only an empty row came in
            bool paged = false;           // Cross or Circle took the box on: the lines are in `scrolled`
            bool boxed = false;           // such a box is on the screen
            std::string mission;          // Mission Select: the mission selected, when it is drawn
            std::string museum;           // the Museum: what the gallery's cursor is on, the event, or the voice line
            std::string voice;            // the voice line's number ("2/152"), said after it
            std::string prompt;           // the buttons of a quick-time event ("right G"), not among the items
            int wins[2] = {};             // Battle Theater: the matches each side has won in a row, 0 when not shown
            int shopItem = -1;            // the Shop: the game's number of the item selected
            int shopAt = -1;              // and its row in the list
            std::string shopTab;          // and the Armor Shop's tab, a picture
            std::string about;            // all we can say of the item selected in the Shop (in its menu, of the keeper) or on EQUIP, for the context key
            bool aboutWait = false;       // it isn't all known yet
            std::set<std::string> keys;
            chronicles::Page chronicle;   // Chronicles of the Sword's panel and windows
        };

        // Colours each text item had over the last frames (pulse detection), by its key.
        std::map<std::string, std::vector<uint32_t>> g_colours;
        constexpr size_t kColourFrames = 6; // the selection blinks every 4 frames: a change within any 6

        bool yellow(uint32_t rgba)
        {
            const int r = rgba & 0xFF, g = (rgba >> 8) & 0xFF, b = (rgba >> 16) & 0xFF;
            return b < 0x30 && r > 0x50 && g > 0x50 && std::abs(r - g) < 0x18;
        }

        // The colour history's key: the text on its line (three volume rows all read "12").
        // Two players' lists of bonus characters have the same names side by side: player 2's are marked, or the two passed for one that flickers.
        std::string colourKey(const Item &i)
        {
            const bool second = g_select.on && i.kind == Kind::Text && i.font == 1 && i.x >= 320.0f && i.y > 110.0f;
            return key(i) + "@" + std::to_string(static_cast<int>(std::lround(i.y / 4.0f))) + (second ? ">" : "");
        }

        bool pulsing(const std::string &k)
        {
            auto it = g_colours.find(k);
            if (it == g_colours.end())
                return false;
            std::set<uint32_t> distinct(it->second.begin(), it->second.end());
            return distinct.size() >= 2;
        }

        // Whether the item was yellow in any of the last frames (a selection blinking yellow and white).
        bool wasYellow(const std::string &k)
        {
            auto it = g_colours.find(k);
            return it != g_colours.end() && std::any_of(it->second.begin(), it->second.end(), yellow);
        }

        uint32_t usualColour(const std::vector<Item> &items, int font, float except = -1000.0f);

        // A dialog's choices ("Yes" over "No", Return to Title's) are labels of the outlined font stacked in a column:
        // the seed and every label linked to it by a neighbour less than 30 pixels above or below, near the same x
        // (the choices are centred). Help lines and the button bar stand alone.
        std::vector<const Item *> choices(const std::vector<Item> &items, const Item &seed)
        {
            // A created character's disciplines are centred too, and "Kunai" begins 45 pixels right of "Chinese Sword".
            const bool disciplines = std::any_of(items.begin(), items.end(), [](const Item &i) { return i.text == "SELECT DISCIPLINE"; });
            const float apart = disciplines ? 90.0f : 40.0f;
            std::vector<const Item *> group{&seed};
            for (size_t n = 0; n < group.size(); ++n)
                for (const Item &o : items)
                    if (o.kind == Kind::Label && !o.hint && !black(o.rgba) &&
                        std::find(group.begin(), group.end(), &o) == group.end() &&
                        std::fabs(o.x - group[n]->x) <= apart && std::fabs(o.y - group[n]->y) > 10.0f &&
                        std::fabs(o.y - group[n]->y) <= 30.0f)
                        group.push_back(&o);
            return group;
        }

        // A dialog's choices drawn by the text renderer side by side ("Yes   No" under a memory card question): the
        // focus shares its line with another item of its font, and no item of that font is above or below it at the
        // same x (a menu's rows are; a settings row's name is the leftmost of a column of names). The other items on
        // the line, or none when it is not such a row.
        std::vector<const Item *> choiceRow(const std::vector<Item> &items, const Item &f)
        {
            std::vector<const Item *> row;
            // The Shop with its item display on (R3) draws the selected row alone, over the item: the price beside it is no choice.
            if (g_shop.item >= 0 && std::any_of(items.begin(), items.end(), [&](const Item &o) {
                    return o.kind == Kind::Text && std::fabs(o.x - 48.0f) <= 4.0f && std::fabs(o.y - f.y) <= 4.0f;
                }))
                return row;
            for (const Item &o : items)
            {
                if (&o == &f || o.kind != Kind::Text || o.font != f.font || black(o.rgba))
                    continue;
                if (std::fabs(o.y - f.y) <= 4.0f)
                    row.push_back(&o);
                else if (std::fabs(o.x - f.x) <= 8.0f)
                    return {}; // in a column: a menu
            }
            return row;
        }

        // A story's branch (Tales of Souls): the choices are lines of the message font (0) in a column, 34 pixels apart,
        // the selected one yellow, over "Make your choice and press Cross or Circle to continue." at another left
        // edge. All the choices in order, the focus included; empty when it is not such a list.
        std::vector<const Item *> branchChoices(const std::vector<Item> &items, const Item &f)
        {
            std::vector<const Item *> all;
            if (f.kind != Kind::Text || f.font != 0)
                return all;
            for (const Item &o : items)
                if (o.kind == Kind::Text && o.font == 0 && !black(o.rgba) && std::fabs(o.x - f.x) <= 4.0f)
                    all.push_back(&o);
            // Rows with something beside them (a settings list, "Yes   No") are not choices of a story.
            for (const Item &o : items)
                for (const Item *c : all)
                    if (&o != c && !o.hint && o.kind == Kind::Text && o.font == 0 && !black(o.rgba) && std::fabs(o.y - c->y) <= 4.0f)
                        return {};
            std::sort(all.begin(), all.end(), [](const Item *a, const Item *b) { return a->y < b->y; });
            if (all.size() < 2 || all.size() > 4)
                return {};
            return all;
        }

        // The item the focus names: a menu item of the text renderer, else a dialog's choice.
        bool shopRest(const Item &i); // (below)

        const Item *focusItem(const std::vector<Item> &items, const std::string &focus)
        {
            if (focus.empty())
                return nullptr;
            // The Shop's rows with the same words ("Custom Character +1", several of them): the one that isn't at rest.
            if (g_shop.item >= 0)
                for (const Item &i : items)
                    if (i.kind == Kind::Text && i.font == 0 && i.text == focus && !shopRest(i))
                        return &i;
            // Not the title of the same words while there is a row: back from the Shop's menu to Mode Select the title "Shop" still fades out
            // beside "MODE SELECT", passed for the row, and the two for a dialog's choices, so every row was read.
            const Item *title = nullptr;
            for (int pass = 0; pass < 2; ++pass)
                for (const Item &i : items)
                    if (i.kind == (pass == 0 ? Kind::Text : Kind::Label) && i.text == focus)
                    {
                        if (i.kind == Kind::Label || i.font != 2)
                            return &i;
                        if (title == nullptr)
                            title = &i;
                    }
            return title;
        }

        // A row of the Shop's list in one of the two greys of a row at rest: the one the cursor has just left still counts as
        // pulsing for six frames. The selected one never has them.
        bool shopRest(const Item &i)
        {
            return g_shop.item >= 0 && ((i.rgba & 0xFFFFFFu) == 0x707070u || (i.rgba & 0xFFFFFFu) == 0x202020u);
        }

        // "Yes" over "No", drawn as labels.
        bool yesNo(const std::vector<Item> &items, const Item &i)
        {
            if (i.kind != Kind::Label || i.hint || black(i.rgba) || (i.text != "Yes" && i.text != "No"))
                return false;
            const std::vector<const Item *> group = choices(items, i);
            return std::any_of(group.begin(), group.end(), [&](const Item *o) { return o->text == (i.text == "Yes" ? "No" : "Yes"); });
        }

        // The menu item with focus, among the text items of one font (not the title's font, not black shadows): SC3
        // draws it yellow (Single Player Modes' list) or pulses it between yellow, white and grey (Mode Select), while
        // the other items keep one grey. A heading in another steady colour (the memory card's orange "MEMORY CARD
        // slot 1") is not a focus.
        std::string findFocus(const std::vector<Item> &items, const std::set<std::string> &old)
        {
            // A question over a menu whose row goes on blinking behind it (leaving the Art Gallery): its answers come first.
            if (std::any_of(items.begin(), items.end(), [&](const Item &i) { return yesNo(items, i); }))
            {
                std::vector<const Item *> bright, blinking;
                for (const Item &i : items)
                    if (yesNo(items, i))
                    {
                        if (yellow(i.rgba))
                            bright.push_back(&i);
                        if (pulsing(colourKey(i)))
                            blinking.push_back(&i);
                    }
                const std::vector<const Item *> &found = bright.empty() ? blinking : bright;
                return found.size() == 1 ? found.front()->text : std::string();
            }
            std::map<int, std::vector<const Item *>> byFont;
            for (const Item &i : items)
                if (i.kind == Kind::Text && i.font != 2 && !black(i.rgba))
                    byFont[i.font].push_back(&i);
            for (const auto &[font, list] : byFont)
            {
                if (list.size() < 2)
                    continue;
                // A dialog's choices side by side ("Yes   No") over a menu whose selected row stays a steady yellow behind
                // them (the Shop's "Leave the shop", "Save"): the choice blinks through yellow, and is the focus even on
                // the frames it is white. Else the focus flipped between the two every frame and nothing was said.
                {
                    std::vector<const Item *> blinking;
                    bool rowBehind = false;
                    for (const Item *i : list)
                    {
                        const bool row = choiceRow(items, *i).empty();
                        if (!row && pulsing(colourKey(*i)) && wasYellow(colourKey(*i)))
                            blinking.push_back(i);
                        rowBehind = rowBehind || (row && yellow(i->rgba));
                    }
                    if (blinking.size() == 1 && rowBehind)
                        return blinking.front()->text;
                    if (blinking.size() > 1 && rowBehind)
                        return {}; // the selection moving from one choice to the other: the last focus holds meanwhile
                }
                // Yellow first, then the one pulsing item. While screens cross-fade the old screen's focus still pulses
                // beside the new one's: of two candidates, the one the last stable screen did not have.
                for (bool byPulse : {false, true})
                {
                    std::vector<const Item *> found;
                    for (const Item *i : list)
                        if (byPulse ? pulsing(colourKey(*i)) && !shopRest(*i) : yellow(i->rgba))
                            found.push_back(i);
                    if (found.size() > 1)
                    {
                        std::vector<const Item *> fresh;
                        for (const Item *i : found)
                            if (old.count(key(*i)) == 0)
                                fresh.push_back(i);
                        if (!fresh.empty()) // never all of them: a row's name and value are both on the last screen
                            found = fresh;
                    }
                    // A settings row pulses its name and its value together: the name, leftmost on its line.
                    if (found.size() > 1)
                        found.erase(std::remove_if(found.begin(), found.end(),
                                                   [&](const Item *i) {
                                                       for (const Item *o : found)
                                                           if (o != i && std::fabs(o->y - i->y) <= 4.0f && o->x < i->x)
                                                               return true;
                                                       return false;
                                                   }),
                                    found.end());
                    if (found.size() == 1)
                        return found.front()->text;
                    if (!found.empty())
                        break; // still ambiguous
                }
                // Steady and apart: a row whose setting was just changed stops blinking and stays white until the cursor
                // moves (Controller Settings). Among row names aligned in a column (the leftmost item of each line, at
                // the x of two others: not a heading such as "1P"), the one not in the others' steady colour.
                const uint32_t usual = usualColour(items, font);
                std::vector<const Item *> names;
                for (const Item *i : list)
                {
                    if (i->y < 60.0f)
                        continue;
                    bool leftmost = true;
                    for (const Item *o : list)
                        leftmost = leftmost && !(o != i && std::fabs(o->y - i->y) <= 4.0f && o->x < i->x);
                    if (leftmost)
                        names.push_back(i);
                }
                std::vector<const Item *> apart;
                for (const Item *i : names)
                {
                    int aligned = 0;
                    for (const Item *o : names)
                        aligned += o != i && std::fabs(o->x - i->x) <= 8.0f;
                    if (aligned >= 2 && (i->rgba & 0x00FFFFFFu) != usual)
                        apart.push_back(i);
                }
                if (apart.size() == 1)
                    return apart.front()->text;
            }
            // A dialog's choices: the selected one blinks yellow and white, the others are a steady white.
            for (bool byPulse : {false, true})
            {
                std::vector<const Item *> found;
                for (const Item &i : items)
                    if (i.kind == Kind::Label && !i.hint && !black(i.rgba) && choices(items, i).size() >= 2 &&
                        (byPulse ? pulsing(colourKey(i)) : yellow(i.rgba)))
                        found.push_back(&i);
                if (found.size() == 1)
                    return found.front()->text;
                if (!found.empty())
                    break;
            }
            return {};
        }

        // How many text items changed colour since the last frame: more than one is a fade (the screen is not
        // settled: its focus cannot be told yet).
        int g_changing = 0;

        // Whether any item's alpha changed since the last frame: a fade or cross-fade is under way (both screens are
        // part-visible then, titles and all). Pulsing changes colour, never alpha.
        bool g_fading = false;
        std::map<std::string, uint32_t> g_alphas;
        bool g_wholeBox = false; // this frame has a box read as its whole text (readStoryBoxes())

        void noteAlphas(const std::vector<Item> &items)
        {
            g_fading = false;
            std::map<std::string, uint32_t> now;
            for (const Item &i : items)
            {
                // The names change under these meanwhile, and waited 0.5 to 1 s for them.
                if (i.text == kBanner || (i.text == kWeaponBanner && g_scene == kSelectScene))
                    continue;
                // It pulses under a story's page, whole meanwhile, for as long as the fight behind it takes to load: up to 5 s.
                if (i.text == "NOW LOADING" && g_scene == kFightScene && g_wholeBox)
                    continue;
                const std::string k = colourKey(i);
                const uint32_t a = i.rgba >> 24;
                now[k] = a;
                auto it = g_alphas.find(k);
                if (it != g_alphas.end() && it->second != a)
                    g_fading = true;
            }
            g_alphas = std::move(now);
        }

        void noteColours(const std::vector<Item> &items)
        {
            noteAlphas(items);
            g_changing = 0;
            std::vector<float> changedLines; // a row's name and value blinking together are one change
            std::set<std::string> seen;
            for (const Item &i : items)
            {
                if (black(i.rgba))
                    continue;
                const std::string k = colourKey(i);
                seen.insert(k);
                auto &v = g_colours[k];
                // Labels' colours are kept for a dialog's blinking choice, but do not count as a fade.
                if (i.kind == Kind::Text && !v.empty() && v.back() != (i.rgba & 0x00FFFFFFu) &&
                    std::none_of(changedLines.begin(), changedLines.end(), [&](float y) { return std::fabs(y - i.y) <= 4.0f; }))
                {
                    changedLines.push_back(i.y);
                    ++g_changing;
                }
                v.push_back(i.rgba & 0x00FFFFFFu);
                if (v.size() > kColourFrames)
                    v.erase(v.begin());
            }
            for (auto it = g_colours.begin(); it != g_colours.end();)
                it = seen.count(it->first) ? std::next(it) : g_colours.erase(it);
        }

        Screen g_shown; // the last stable screen

        // The colour most text items of a font have: the unselected items' grey.
        // Only steady items count, and not the heading: with two rows (System Settings: SUBTITLES, EXIT) the blinking
        // row's white matched the white heading's and passed for the usual colour. ~0u: none (no item matches it).
        // Leaving out the line at `except` (the focus's, for its value): there, just as the cursor came to SUBTITLES, the
        // other row still pulsed, and the value "OFF" alone set the usual colour, so it was no value for 3 frames.
        uint32_t usualColour(const std::vector<Item> &items, int font, float except)
        {
            std::map<uint32_t, int> colours;
            for (const Item &i : items)
                if (i.kind == Kind::Text && i.font == font && !black(i.rgba) && i.y >= 60.0f && !pulsing(colourKey(i)) &&
                    std::fabs(i.y - except) > 4.0f)
                    ++colours[i.rgba & 0x00FFFFFFu];
            uint32_t usual = ~0u;
            int most = 0;
            for (const auto &[c, n] : colours)
                if (n > most)
                    usual = c, most = n;
            return usual;
        }

        // The value on the focus's line: items to its right whose colour is not the list's usual one (settings are
        // drawn green, "BGM VOLUME ... 12"; in a row of choices, "YES NO", the other choice is the usual grey).
        std::string valueOf(const std::vector<Item> &items, const std::string &focus)
        {
            const Item *f = nullptr;
            for (const Item &i : items)
                if (i.kind == Kind::Text && i.text == focus && (f == nullptr || g_shop.item < 0 || !shopRest(i)))
                    f = &i;
            if (f == nullptr || !choiceRow(items, *f).empty())
                return {}; // a dialog's "Yes   No": the other choice is no value (the Shop's memory card said "Yes: No")
            const bool shop = g_shop.item >= 0; // (its selected row can be the only one: its colour is then the usual one)
            const uint32_t usual = usualColour(items, f->font, f->y);
            std::string value;
            for (const Item &i : items)
                if (&i != f && i.kind == Kind::Text && !black(i.rgba) && std::fabs(i.y - f->y) <= 4.0f && i.x > f->x &&
                    (shop || (i.rgba & 0x00FFFFFFu) != usual))
                    value += (value.empty() ? "" : " ") + i.text;
            return value;
        }

        // ---- screens with rows named by pictures

        // Controller Settings names its button rows with pictures of the PS2's buttons (drawn by neither the text
        // renderer nor the labels), so only their values are text: K, G, B, A, K, A+B+K, G, A+B. The screen's layout is
        // fixed: under the TYPE row, eight rows in this order (USA disc; seen on a screenshot). Found by that layout, not
        // by the heading's words: eight text items in a column, none with a name to its left, evenly stacked, with a
        // named row just above. They get the button names as their rows' names, drawn in the colour of the item, so the
        // blinking value makes its name blink too and the usual focus and value reading work.
        const char *const kPadButtons[8] = {"Circle", "Cross", "Triangle", "Square", "R1", "R2", "L1", "L2"};

        void nameButtonRows(std::vector<Item> &texts)
        {
            auto named = [&](const Item &v) {
                for (const Item &o : texts)
                    if (&o != &v && o.kind == Kind::Text && std::fabs(o.y - v.y) <= 4.0f && o.x < v.x)
                        return true;
                return false;
            };
            std::vector<const Item *> bare;
            for (const Item &i : texts)
                // (Their values are the game's four buttons, "A+B+K", or "none": the credits' names stand in such a column too.)
                if (i.kind == Kind::Text && !black(i.rgba) && i.y >= 60.0f && (i.text == "none" || i.text.find_first_not_of("ABGK+ ") == std::string::npos) && !named(i))
                    bare.push_back(&i);
            std::sort(bare.begin(), bare.end(), [](const Item *a, const Item *b) { return a->y < b->y; });
            for (size_t start = 0; start + 8 <= bare.size(); ++start)
            {
                bool column = true;
                for (size_t k = 1; k < 8 && column; ++k)
                {
                    const Item *a = bare[start + k - 1], *b = bare[start + k];
                    const float step = b->y - a->y;
                    column = a->font == b->font && step >= 12.0f && step <= 28.0f && std::fabs(a->x - b->x) <= 40.0f;
                }
                if (!column)
                    continue;
                // The run is exactly eight (not part of a longer list), and a named row sits just above it (TYPE).
                if (start + 8 < bare.size() && bare[start + 8]->y - bare[start + 7]->y <= 28.0f &&
                    std::fabs(bare[start + 8]->x - bare[start + 7]->x) <= 40.0f)
                    continue;
                const Item *above = nullptr;
                for (const Item &o : texts)
                    if (o.kind == Kind::Text && o.x < bare[start]->x - 60.0f && bare[start]->y - o.y > 4.0f &&
                        bare[start]->y - o.y <= 28.0f)
                        above = &o;
                if (above == nullptr)
                    continue;
                std::vector<Item> names;
                for (size_t k = 0; k < 8; ++k)
                {
                    Item n = *bare[start + k];
                    n.text = kPadButtons[k];
                    n.x = above->x;
                    names.push_back(n);
                }
                // The names' colour: the selected row's yellow (the game's focus colour), the others the unselected
                // rows' grey (7C7C7C, as NEUTRAL GUARD and the others are drawn). The selected row is the one with the
                // game's arrows around its value. Not its colour: a value changed from the default is drawn white
                // (7F7F7F) for good, a default one green, and a value just changed stops blinking.
                for (size_t k = 0; k < 8; ++k)
                {
                    bool arrows = false;
                    for (const auto &[ax, ay] : g_arrows)
                        arrows = arrows || (std::fabs(ay - bare[start + k]->y) <= 6.0f && ax < bare[start + k]->x &&
                                            bare[start + k]->x - ax < 60.0f);
                    names[k].rgba = (names[k].rgba & 0xFF000000u) | (arrows ? 0x00007F7Fu : 0x007C7C7Cu);
                }
                texts.insert(texts.end(), names.begin(), names.end());
                return;
            }
        }

        // ---- items that flash on and off

        // The pause menu's "1P PAUSE" heading (and "PRESS START BUTTON") is drawn 16 frames, then not 16 frames. Read as
        // it is drawn, the heading comes and goes and is announced again each time it is back. An item seen to come
        // back twice after short absences counts as flashing, and while it flashes it stays on the screen when not
        // drawn. Twice: once is also a submenu left and entered again quickly (its parent's items hidden meanwhile).
        constexpr uint32_t kFlashGap = 40; // frames: longer than any blink's off time, shorter than a screen's life
        struct Seen
        {
            uint32_t at = 0; // the tick it was last drawn
            Item copy;       // as it was drawn then
            int returns = 0; // times it came back after a short absence
        };
        std::map<std::string, Seen> g_seen; // by colour key (text and line)
        uint32_t g_tick = 0;               // frames seen (the game's frame number can skip)

        // The character select: which player's side of the screen something is on.
        size_t side(const Item &i) { return i.x < 320.0f ? 0 : 1; }

        // A fighter's name on the versus screen, as a fight loads.
        bool versusName(const Item &i) { return i.kind == Kind::Text && i.font == 2 && std::fabs(i.y - 364.0f) <= 6.0f; }

        // The Museum's Character Profiles show the character in the fights' scene, in a phase of its own (USA).
        bool viewer() { return g_scene == kFightScene && guest::usaDisc() && u32(0x4ED6E8) == 0x15; }

        // Who speaks in a story of Chronicles: the name over the box at the bottom, under the one at the top.
        bool speaker(const Item &i)
        {
            const auto at = [&](float x, float y) { return std::fabs(i.x - x) <= 2.0f && std::fabs(i.y - y) <= 2.0f; };
            return g_scene == chronicles::kScene && i.kind == Kind::Text && i.font == 1 && (at(98.0f, 310.0f) || at(299.0f, 94.0f));
        }

        // A line of what they say, in the box at the top or the bottom.
        bool spokenLine(const Item &i)
        {
            return g_scene == chronicles::kScene && i.kind == Kind::Text && i.font == 0 && ((std::fabs(i.x - 24.0f) <= 2.0f && i.y < 60.0f) || (std::fabs(i.x - 120.0f) <= 2.0f && i.y > 330.0f));
        }

        // A page of such a story without a word, "...": the game waits there for Cross, so it is sent as it is drawn (chronicle 8; the user, 2026-12-26).
        // "!!" too (Hyle, chronicle 10): only the name was said.
        bool silence(const Item &i) { return spokenLine(i) && !i.text.empty() && i.text.find_first_not_of(".!?") == std::string::npos; }

        // A line of the narrator's page before a chronicle: another line than the same words elsewhere on the page before, and said again
        // (chronicle 10 ends with its first sentence: "once." alone was said of it).
        bool narrated(const Item &i)
        {
            return g_scene == chronicles::kScene && i.kind == Kind::Text && i.font == 1 && std::fabs(i.x - 60.0f) <= 2.0f && i.y >= 98.0f;
        }

        // A line of the page about a fighter before a battle of Chronicles: "DALKIA", "LUPI", "LEVEL: 40", "JOB: KNIGHT", "Discipline: Lance", "Weapon: ...".
        bool fighterLine(const Item &i) { return i.kind == Kind::Text && i.font == 1 && i.y > 240.0f && i.y < 376.0f; }
        std::string fighterPage(const Screen &s)
        {
            std::string out;
            bool level = false;
            for (const Item &i : s.items)
                if (g_scene == kFightScene && fighterLine(i))
                    out += i.text + "|", level = level || i.text.compare(0, 7, "LEVEL: ") == 0;
            return level ? out : std::string();
        }

        // What the Shop's keeper says.
        bool keeperLine(const Item &i) { return i.kind == Kind::Text && i.font == 0 && std::fabs(i.x - 24.0f) <= 4.0f && i.y >= 285.0f; }

        // The name of a character at the character select, big under their picture.
        bool characterName(const Item &i) { return i.kind == Kind::Text && i.font == 2 && i.y > 225.0f && i.y < 250.0f; }

        // steady: nothing flashes here (Chronicles: the briefing's list behind the Unit Menu, opened and closed twice, passed for it).
        void keepFlashing(std::vector<Item> &texts, bool steady)
        {
            ++g_tick;
            std::set<std::string> here;
            for (const Item &i : texts)
            {
                if (speaker(i)) // (a unit's name on Chronicles' map stands there too, and comes before the panel each time the cursor is nudged on it)
                    continue;
                const std::string k = colourKey(i);
                here.insert(k);
                Seen &s = g_seen[k];
                if (s.at != 0 && g_tick - s.at > 1 && g_tick - s.at <= kFlashGap)
                    ++s.returns; // back after a short absence
                s.at = g_tick;
                s.copy = i;
            }
            for (auto it = g_seen.begin(); it != g_seen.end();)
            {
                Seen &s = it->second;
                if (here.count(it->first) == 0 && g_tick - s.at > kFlashGap)
                    it = g_seen.erase(it); // gone for good
                else
                {
                    // (Gone back and forth in a list: a name at the character select, the Shop's keeper on two things in turn, whose words were read together.)
                    if (here.count(it->first) == 0 && s.returns >= 2 && !steady && !(g_select.on && characterName(s.copy)) && !(g_scene == kShopScene && keeperLine(s.copy)))
                        texts.push_back(s.copy); // off for now: still there
                    ++it;
                }
            }
        }

        // A button's picture beside its words (the Command List's HELP page: the picture, then "Horizontal Attack
        // Button" on its line) is read with them, "A: Horizontal Attack Button".
        bool g_lesson = false; // in this frame (fight::lesson)

        // The pictures a text has named already, which the game draws over its gaps: one for each name.
        void dropNamedIcons(std::vector<Item> &texts)
        {
            std::vector<std::string> named;
            for (const Item &t : texts)
                named.insert(named.end(), t.buttons.begin(), t.buttons.end());
            const bool prompts = fight::prompts(g_scene);
            for (size_t i = texts.size(); i-- > 0 && !named.empty();)
                if (texts[i].icon && (texts[i].y >= 80.0f || !prompts)) // (above, a quick-time prompt)
                    if (const auto n = std::find(named.begin(), named.end(), texts[i].text); n != named.end())
                    {
                        named.erase(n);
                        texts.erase(texts.begin() + static_cast<std::ptrdiff_t>(i));
                    }
        }

        void joinIcons(std::vector<Item> &texts)
        {
            for (size_t i = 0; i < texts.size();)
            {
                Item *words = nullptr;
                if (texts[i].icon)
                    for (Item &t : texts)
                        if (!t.icon && t.kind == Kind::Text && std::fabs(t.y - texts[i].y) <= 4.0f && t.x > texts[i].x &&
                            t.x - texts[i].x < 100.0f && (words == nullptr || t.x < words->x))
                            words = &t;
                if (words == nullptr)
                {
                    ++i;
                    continue;
                }
                words->text = texts[i].text + ": " + words->text;
                texts.erase(texts.begin() + static_cast<std::ptrdiff_t>(i));
            }
            // Pictures with no words: a button prompt (Tales of Souls' quick-time events, "\xAE" "\x05" at the top
            // right for half a second). The pictures side by side are one prompt, said at once (announce()).
            std::sort(texts.begin(), texts.end(), [](const Item &a, const Item &b) { return a.icon != b.icon ? a.icon : a.x < b.x; });
            for (size_t i = 0; i < texts.size() && texts[i].icon; ++i)
            {
                if (texts[i].y >= 80.0f || !fight::prompts(g_scene))
                    continue; // prompts are at the top, in a story (the Tutorial's trainer has pictures in their words there); others stay as they are
                texts[i].prompt = true;
                float lastX = texts[i].x; // the pictures are 32 pixels apart
                for (size_t j = i + 1; j < texts.size() && texts[j].icon;)
                    if (std::fabs(texts[j].y - texts[i].y) <= 4.0f && texts[j].x > lastX && texts[j].x - lastX < 48.0f)
                    {
                        lastX = texts[j].x;
                        texts[i].text += " " + texts[j].text; // "right G": half a second to react, so no more words
                        texts.erase(texts.begin() + static_cast<std::ptrdiff_t>(j));
                    }
                    else
                        ++j;
            }
        }

        // ---- text typed out a letter at a time

        // The Tutorial's trainer speaks in a bubble whose lines are typed a letter every 2 frames, with longer stops at
        // spaces: read as drawn, each word was a stable screen and the line was said again with every word. A text
        // item that grows (its last frame's text at the same place is the start of it) is being typed. Its message
        // (the items of its font at its left edge, from a few lines above it to the line below) is held back until
        // nothing in it has grown for kTypingHold frames, then read whole. A line that grows by a word or more at once was
        // completed by the player's press, and the rest of its message with it: nothing is left to wait for.
        constexpr uint32_t kTypingHold = 20;
        constexpr size_t kCompleted = 5; // letters
        struct Typing
        {
            int font;
            float x, top, bottom;
            uint32_t tick;
        };
        std::vector<Typing> g_typing;
        std::vector<Item> g_lastTexts;
        std::map<std::string, uint32_t> g_letterSince; // a lone letter just drawn: where, since when

        void holdTyping(std::vector<Item> &texts)
        {
            const auto of = [](const Typing &t, const Item &i) {
                // A line that begins with a button ("A, B, and K.") has its picture at the left edge, and its letters to the right of that.
                const bool picture = i.icon || (!i.buttons.empty() && i.text.compare(0, i.buttons.front().size(), i.buttons.front()) == 0);
                // (A lesson's lines are all one message.)
                return (t.font == i.font || i.icon) && (g_lesson || std::fabs(t.x - i.x) <= (picture ? 32.0f : 8.0f)) && i.y >= t.top - 70.0f && i.y <= t.bottom + 30.0f;
            };
            for (const Item &i : texts)
                for (const Item &p : g_lastTexts)
                    if (p.font == i.font && std::fabs(p.x - i.x) <= 2.0f && std::fabs(p.y - i.y) <= 2.0f &&
                        i.text.size() > p.text.size() && i.text.compare(0, p.text.size(), p.text) == 0)
                    {
                        // (The name of a picture in the line comes whole: "G + down".)
                        if (i.text.size() >= p.text.size() + (i.pictured > p.pictured ? i.pictured - p.pictured : 0) + kCompleted)
                        {
                            g_typing.erase(std::remove_if(g_typing.begin(), g_typing.end(), [&](const Typing &t) { return of(t, i); }), g_typing.end());
                            break;
                        }
                        bool known = false;
                        for (Typing &t : g_typing)
                            if (of(t, i))
                            {
                                t.top = std::min(t.top, i.y), t.bottom = std::max(t.bottom, i.y), t.tick = g_tick;
                                known = true;
                            }
                        if (!known)
                            g_typing.push_back({i.font, i.x, i.y, i.y, g_tick});
                        break;
                    }
            // A typed line starts as its first letter alone, drawn a few frames before the second ("W", then "We"): a
            // lone letter is held its first frames, in case it grows. So is one behind dots ("...T"), which are left out by themselves, or in a
            // story of Chronicles behind any sign ("*G", then "*Gasp*", chronicle 10).
            const auto lone = [](const Item &i) {
                const auto letter = [](char c) { return std::isalnum(static_cast<unsigned char>(c)) != 0; };
                return !i.icon && !i.text.empty() && std::isalpha(static_cast<unsigned char>(i.text.back())) && std::count_if(i.text.begin(), i.text.end(), letter) == 1 &&
                       (i.text.size() == 1 || i.text[0] == '.' || (spokenLine(i) && !letter(i.text[0])));
            };
            const auto where = [](const Item &i) {
                return std::to_string(i.font) + "@" + std::to_string(std::lround(i.x)) + "," + std::to_string(std::lround(i.y));
            };
            std::map<std::string, uint32_t> letters;
            for (const Item &i : texts)
                if (lone(i))
                {
                    const auto it = g_letterSince.find(where(i));
                    letters[where(i)] = it != g_letterSince.end() ? it->second : g_tick;
                }
            g_letterSince = std::move(letters);
            g_lastTexts = texts;
            // Its last letter is drawn: nothing more to wait for. But Cross completes a box a frame before the rest of it is drawn: half a line was read
            // as a heading ("There's something stran", chronicle 8), so the frame it changes in doesn't count.
            static bool typed = false;
            const bool typedBefore = typed;
            typed = textbox::state() == textbox::State::Typed;
            const uint32_t hold = typed && typedBefore ? 0 : kTypingHold;
            g_typing.erase(std::remove_if(g_typing.begin(), g_typing.end(), [&](const Typing &t) { return g_tick - t.tick > hold; }),
                           g_typing.end());
            // Chronicles' story boxes hold three lines, and completing them draws the last two at once, under the one that was
            // being typed: all of them belong to it.
            std::vector<Typing> held = g_typing;
            if (g_scene == chronicles::kScene)
                for (Typing &t : held)
                    for (bool more = true; more;)
                    {
                        more = false;
                        for (const Item &i : texts)
                            if (of(t, i) && i.y > t.bottom)
                                t.bottom = i.y, more = true;
                    }
            texts.erase(std::remove_if(texts.begin(), texts.end(),
                                       [&](const Item &i) {
                                           if (lone(i) && g_tick - g_letterSince[where(i)] < 8)
                                               return true;
                                           if (silence(i) && hold != 0) // it may be the start of a speech, "...Tell me"
                                               return true;
                                           for (const Typing &t : held)
                                               if (of(t, i))
                                                   return true;
                                           return false;
                                       }),
                        texts.end());
        }

        // A message's line that runs on into the next (no full stop at its end, a small letter starting the next one,
        // the same font, colour and left edge, a line below) is one text with it: "You can move around freely by
        // pressing the" / "directional buttons." Menu items start with capitals and stay apart. In a lesson of the Tutorial the left edge
        // doesn't count, as a line that begins with a button's picture is further right and the task's lines are centred, nor does the capital ("have Guard" / "Impact properties").
        void joinWrappedLines(std::vector<Item> &texts)
        {
            std::sort(texts.begin(), texts.end(), [](const Item &a, const Item &b) { return a.y < b.y; });
            for (size_t a = 0; a < texts.size(); ++a)
                for (size_t b = a + 1; b < texts.size(); ++b)
                {
                    Item &top = texts[a];
                    const Item &next = texts[b];
                    const float dy = next.y - top.y;
                    if (dy > 30.0f)
                        break;
                    if (top.kind != Kind::Text || next.kind != Kind::Text || top.font != 0 || next.font != 0 ||
                        dy < 10.0f || (!g_lesson && std::fabs(next.x - top.x) > 4.0f) || (top.rgba & 0xFFFFFF) != (next.rgba & 0xFFFFFF) ||
                        top.text.empty() || next.text.empty() || std::strchr(g_lesson ? ".!?" : ".!?:", top.text.back()) != nullptr ||
                        !(g_lesson || std::islower(static_cast<unsigned char>(next.text[0]))))
                        continue;
                    top.text += " " + next.text;
                    top.buttons.insert(top.buttons.end(), next.buttons.begin(), next.buttons.end());
                    top.y = next.y; // the next line can run on again
                    texts.erase(texts.begin() + static_cast<std::ptrdiff_t>(b));
                    --b;
                }
        }

        // A story's branch whose choices are long: the lines of one choice are 22 pixels apart, two choices 34. Told by
        // that alone, as a choice can wrap before a capital ("Place priority on searching for Soul" / "Edge."): the
        // line on its own passed for a choice, and two yellow lines for no selection.
        void joinChoiceLines(std::vector<Item> &texts)
        {
            std::sort(texts.begin(), texts.end(), [](const Item &a, const Item &b) { return a.y < b.y; });
            const auto near = [](float d, float step) { return std::fabs(d - step) <= 3.0f; };
            std::vector<size_t> gone;
            std::vector<bool> used(texts.size(), false);
            for (size_t a = 0; a < texts.size(); ++a)
            {
                if (used[a] || texts[a].kind != Kind::Text || texts[a].font != 0 || black(texts[a].rgba))
                    continue;
                std::vector<size_t> column{a};
                bool choices = false;
                for (size_t b = a + 1; b < texts.size(); ++b)
                {
                    const Item &next = texts[b];
                    if (next.kind != Kind::Text || next.font != 0 || black(next.rgba) || std::fabs(next.x - texts[a].x) > 2.0f)
                        continue;
                    const float dy = next.y - texts[column.back()].y;
                    if (!near(dy, 22.0f) && !near(dy, 34.0f))
                        break;
                    choices = choices || near(dy, 34.0f);
                    column.push_back(b);
                }
                for (size_t k : column)
                    used[k] = true;
                if (!choices)
                    continue;
                size_t top = column[0];
                for (size_t k = 1; k < column.size(); ++k)
                {
                    const Item &line = texts[column[k]];
                    if (near(line.y - texts[column[k - 1]].y, 22.0f) && (line.rgba & 0xFFFFFF) == (texts[top].rgba & 0xFFFFFF))
                    {
                        texts[top].text += " " + line.text;
                        texts[top].buttons.insert(texts[top].buttons.end(), line.buttons.begin(), line.buttons.end());
                        gone.push_back(column[k]);
                    }
                    else
                        top = column[k];
                }
            }
            std::sort(gone.begin(), gone.end());
            for (size_t k = gone.size(); k-- > 0;)
                texts.erase(texts.begin() + static_cast<std::ptrdiff_t>(gone[k]));
        }

        // Whether the words are a finished sentence, or end with one in quotes: a line of a story, never a heading, and no full stop is wanted after it.
        bool ended(const std::string &t, const char *signs = ".!?")
        {
            const size_t last = t.find_last_not_of('"');
            return last != std::string::npos && std::strchr(signs, t[last]) != nullptr;
        }

        // Only digits: a counter (the Tutorial's lesson timer).
        bool number(const std::string &t)
        {
            return !t.empty() && std::all_of(t.begin(), t.end(), [](char c) { return std::isdigit(static_cast<unsigned char>(c)); });
        }

        // A word with its amount drawn under it (the Shop's "Gold", and "63750" in another font a line below and to its
        // right) is one text, "Gold: 63750": the number alone said nothing of what it counts. Nothing else is on the
        // word's line near it (the keeper's "Is this OK?" is, far to the left); the number is the first one under it, 10
        // to 30 pixels down, starting within its width or a little right, and nothing of its font is to its left.
        void joinAmounts(std::vector<Item> &texts)
        {
            for (size_t a = 0; a < texts.size(); ++a)
            {
                Item &word = texts[a];
                if (word.kind != Kind::Text || word.icon || black(word.rgba) || number(word.text) || word.text.empty() ||
                    word.text.size() > 16 || !std::isalpha(static_cast<unsigned char>(word.text.back())))
                    continue;
                const bool alone = std::none_of(texts.begin(), texts.end(), [&](const Item &o) {
                    return &o != &word && !black(o.rgba) && std::fabs(o.y - word.y) <= 4.0f && std::fabs(o.x - word.x) < 150.0f;
                });
                if (!alone)
                    continue;
                for (size_t b = 0; b < texts.size(); ++b)
                {
                    const Item &n = texts[b];
                    const float dy = n.y - word.y;
                    if (b == a || n.kind != Kind::Text || black(n.rgba) || !number(n.text) || dy <= 10.0f || dy > 30.0f ||
                        n.x < word.x - 8.0f || n.x > word.x + 8.0f * static_cast<float>(word.text.size()) + 40.0f)
                        continue;
                    // Not a row's value: Sound Settings' "12" has its row's name to its left in its font, and passed
                    // for the amount of "STEREO" (the value of the row above, alone at the right).
                    if (std::any_of(texts.begin(), texts.end(), [&](const Item &o) {
                            return &o != &n && &o != &word && o.kind == Kind::Text && o.font == n.font && !black(o.rgba) &&
                                   std::fabs(o.y - n.y) <= 4.0f && o.x < n.x;
                        }))
                        continue;
                    word.text += ": " + n.text;
                    texts.erase(texts.begin() + static_cast<std::ptrdiff_t>(b));
                    if (b < a)
                        --a;
                    break;
                }
            }
        }

        // ---- big text that flies in

        // The title font's letters drawn one by one ("GAME OVER": each letter flies in and lands on the line) are one
        // text: the letters of a line in order, a space where the step between two is wider than usual.
        void joinTitleLetters(std::vector<Item> &texts)
        {
            std::vector<size_t> letters;
            for (size_t i = 0; i < texts.size(); ++i)
                if (texts[i].kind == Kind::Text && texts[i].font == 2 && texts[i].text.size() == 1 && !black(texts[i].rgba))
                    letters.push_back(i);
            std::vector<bool> used(texts.size(), false);
            std::vector<Item> words;
            for (size_t a : letters)
            {
                if (used[a])
                    continue;
                std::vector<size_t> line;
                for (size_t b : letters)
                    if (!used[b] && std::fabs(texts[b].y - texts[a].y) <= 10.0f)
                        line.push_back(b);
                if (line.size() < 2)
                {
                    words.push_back(texts[a]); // the first letter of a line still to come
                    used[a] = true;
                    continue;
                }
                std::sort(line.begin(), line.end(), [&](size_t x, size_t y) { return texts[x].x < texts[y].x; });
                std::vector<float> steps;
                for (size_t k = 1; k < line.size(); ++k)
                    steps.push_back(texts[line[k]].x - texts[line[k - 1]].x);
                std::vector<float> sorted = steps;
                std::sort(sorted.begin(), sorted.end());
                const float usual = sorted[sorted.size() / 2];
                Item word = texts[line[0]];
                for (size_t k = 1; k < line.size(); ++k)
                    word.text += (steps[k - 1] > usual * 1.6f ? " " : "") + texts[line[k]].text;
                for (size_t k : line)
                    used[k] = true;
                if (word.text == "GAMEOVER") // set so tight that its space can't be told from the width of an M
                    word.text = "GAME OVER";
                words.push_back(word);
            }
            for (size_t i = texts.size(); i-- > 0;)
                if (used[i])
                    texts.erase(texts.begin() + static_cast<std::ptrdiff_t>(i));
            // Not read while letters are still arriving (one every 5 frames).
            static std::string lastWords;
            static uint32_t since = 0;
            std::string all;
            for (const Item &w : words)
                all += w.text + "\n";
            if (all != lastWords)
                lastWords = all, since = g_tick;
            if (g_tick - since >= 15)
                texts.insert(texts.end(), words.begin(), words.end());
        }

        // The title screen's demo fight: "DEMONSTRATION" and "PRESS START BUTTON" take turns all through it, over the game's name, which pulses as
        // a selected row does. Each is said once, the name not at all (text that repeats by itself: docs/GUIDELINES.md).
        std::set<std::string> g_demoSaid;
        void demoOnce(std::vector<Item> &texts)
        {
            if (!fight::demonstration(g_scene))
            {
                g_demoSaid.clear();
                return;
            }
            std::set<std::string> here; // (drawn twice at times)
            texts.erase(std::remove_if(texts.begin(), texts.end(),
                                       [&](const Item &i) {
                                           return i.text == "SOULCALIBUR III" || ((i.text == "DEMONSTRATION" || i.text == "PRESS START BUTTON") &&
                                                                                  (g_demoSaid.count(i.text) != 0 || !here.insert(i.text).second));
                                       }),
                        texts.end());
        }

        // Title text flying in ("PREPARE TO" comes from far off the top left corner in 14 frames): left out until it has
        // nearly landed, or its place on the way sorts it before the lines already there.
        void dropFlying(std::vector<Item> &texts)
        {
            static std::vector<Item> last;
            std::vector<Item> titles;
            for (const Item &i : texts)
                if (i.kind == Kind::Text && i.font == 2 && i.text.size() > 1)
                    titles.push_back(i);
            texts.erase(std::remove_if(texts.begin(), texts.end(),
                                       [&](const Item &i) {
                                           if (i.kind != Kind::Text || i.font != 2 || i.text.size() <= 1)
                                               return false;
                                           if (i.y < -20.0f || i.x < -100.0f)
                                               return true;
                                           bool seen = false;
                                           for (const Item &o : last)
                                               if (o.text == i.text)
                                               {
                                                   seen = true;
                                                   if (std::fabs(o.x - i.x) <= 8.0f && std::fabs(o.y - i.y) <= 8.0f)
                                                       return false; // at rest
                                               }
                                           return seen;
                                       }),
                        texts.end());
            last.swap(titles);
        }

        // A banner in the title font in lines one under the other ("PREPARE TO" / "DEFEND" / "YOURSELF!!", Tales of
        // Souls' ambushes; each line flies in after the last) is one title.
        void joinTitleLines(std::vector<Item> &texts)
        {
            std::sort(texts.begin(), texts.end(), [](const Item &a, const Item &b) { return a.y < b.y; });
            for (size_t a = 0; a < texts.size(); ++a)
            {
                Item &top = texts[a];
                if (top.kind != Kind::Text || top.font != 2 || black(top.rgba))
                    continue;
                float lastY = top.y;
                for (size_t b = a + 1; b < texts.size();)
                {
                    const Item &next = texts[b];
                    if (next.kind == Kind::Text && next.font == 2 && !black(next.rgba) &&
                        (next.rgba & 0xFFFFFF) == (top.rgba & 0xFFFFFF) && next.y - lastY >= 30.0f && next.y - lastY <= 70.0f &&
                        std::fabs(next.x - top.x) <= 120.0f && !number(next.text) && !number(top.text))
                    {
                        lastY = next.y;
                        top.text += " " + next.text;
                        texts.erase(texts.begin() + static_cast<std::ptrdiff_t>(b));
                    }
                    else
                        ++b;
                }
            }
        }

        // ---- a box of story text that scrolls

        // Tales of Souls' episode pages show five lines of a longer text in a box, scrolled or paged by the player:
        // read as drawn, the lines the player skipped were never said. The whole text is in RAM as one string, its lines
        // apart by "\n". Lines of the message font stacked at one left edge (3 or more, about 22 pixels apart) are
        // looked up there (once per set of lines), and the box is read as its whole text: lines scrolled into view
        // later are part of what was said (scrolledIn() says each as the player gets to it). Only plain text (a message
        // with button codes is drawn whole anyway).
        std::map<std::string, std::string> g_fullTexts;

        // ownOnly: only what the game says is in the box (textbox::scrolling()), nothing searched for.
        std::string fullTextOf(const std::vector<const Item *> &lines, bool ownOnly = false)
        {
            std::string key = ownOnly ? "own\n" : "", needle; // what to look for: the longest line, of those that are the game's own bytes (ASCII)
            size_t shown = 0;
            for (const Item *l : lines)
            {
                key += l->text + "\n";
                shown += l->text.size() + 1;
                const bool ascii = std::all_of(l->text.begin(), l->text.end(), [](char c) { return static_cast<signed char>(c) > 0; });
                if (ascii && l->text.size() > needle.size())
                    needle = l->text;
            }
            // The box's own text, where the game tells it: a story has several versions of a page, by the branch taken, that begin with the same lines.
            const std::vector<uint32_t> boxes = textbox::scrolling();
            for (const uint32_t box : boxes)
                key += std::to_string(box) + "\n";
            auto cached = g_fullTexts.find(key);
            if (cached != g_fullTexts.end())
                return cached->second;
            const auto holdsAll = [&](const std::string &text) {
                return std::all_of(lines.begin(), lines.end(),
                                   [&](const Item *l) { return text.find(l->text) != std::string::npos; });
            };
            std::string found;
            const uint8_t *bytes = guest::ptr(0, SC3A_RAM_SIZE);
            const std::string_view ram(reinterpret_cast<const char *>(bytes), bytes == nullptr ? 0 : SC3A_RAM_SIZE);
            // The string around a place in RAM, as it is read; "" for one with codes, or of a single line.
            const auto textAt = [&](size_t at) {
                size_t b = at, e = at;
                while (b > 0 && ram[b - 1] != '\0' && ram[b - 1] != '\xFF' && at - b < 4096) // (FF: filling before a message)
                    --b;
                while (e < ram.size() && ram[e] != '\0' && e - at < 8192)
                    ++e;
                std::string raw(ram.substr(b, e - b));
                if (raw.find_first_of("$@%#") != std::string::npos || raw.find('\n') == std::string::npos)
                    return std::string();
                // A heading is a whole line in braces or brackets: a full stop, or it runs on into the text.
                for (size_t from = 0; from < raw.size();)
                {
                    size_t to = std::min(raw.find('\n', from), raw.size());
                    if (to - from > 2 && ((raw[from] == '{' && raw[to - 1] == '}') || (raw[from] == '[' && raw[to - 1] == ']')) &&
                        raw.find(raw[to - 1], from) == to - 1)
                        raw.insert(to++, ".");
                    from = to + 1;
                }
                std::replace(raw.begin(), raw.end(), '\n', ' ');
                return clean(raw);
            };
            bool told = false;
            for (const uint32_t box : boxes)
                if (const std::string text = box < ram.size() ? textAt(box) : std::string(); !told && !text.empty() && holdsAll(text))
                {
                    told = true;
                    if (text.size() > shown + 10) // more than the box shows
                        found = text;
                }
            // The box scrolled: the text already found, without another search of RAM.
            if (!told && !ownOnly)
                for (const auto &[k, text] : g_fullTexts)
                    if (!text.empty() && holdsAll(text))
                    {
                        found = text;
                        break;
                    }
            if (!told && !ownOnly && found.empty() && needle.size() >= 12)
            {
                int tries = 0; // 3 ms to search
                for (size_t at = ram.find(needle); at != std::string_view::npos && tries < 16 && found.empty();
                     at = ram.find(needle, at + 1), ++tries)
                {
                    const std::string text = textAt(at);
                    if (holdsAll(text) && text.size() > shown + 10) // more than the box shows
                        found = text;
                }
            }
            if (debugging())
                log::line("story box \"%s...\": %s", lines.front()->text.c_str(), found.empty() ? "as drawn" : "whole text");
            return g_fullTexts[key] = found;
        }

        // Cross or Circle held on either controller (USA), as the game reads them.
        bool confirming() { return guest::usaDisc() && (guest::held() & 0x60u) != 0; }

        // Up and Down scroll the box a line: the line that came into view, to be said. (Cross and Circle jump to the end
        // of the text, which can be one line on: not said, or the reading of the page would be cut short. The story's
        // introduction rolls up the screen by itself, a pixel at a time: a line is never where another was the frame
        // before.)
        struct BoxLine
        {
            std::string text;
            float x, y;
        };

        // Paragraphs are a blank row apart (Chronicles' tutorials), so the lines are compared by their places: all of them one
        // row up or down, but for those that came in and went out. `down`: which way.
        std::string scrolledIn(const std::vector<BoxLine> &was, const std::vector<BoxLine> &now, bool &down, bool &blank)
        {
            blank = false;
            if (std::min(was.size(), now.size()) < 2 || std::max(was.size(), now.size()) < 3)
                return {};
            float row = 30.0f;
            for (const std::vector<BoxLine> *lines : {&was, &now}) // (with blank rows, one of the two may have no lines a row apart)
                for (size_t k = 1; k < lines->size(); ++k)
                    row = std::min(row, (*lines)[k].y - (*lines)[k - 1].y);
            const auto at = [](const std::vector<BoxLine> &lines, float x, float y) -> const BoxLine * {
                for (const BoxLine &l : lines)
                    if (std::fabs(l.x - x) <= 0.5f && std::fabs(l.y - y) <= 0.5f)
                        return &l;
                return nullptr;
            };
            const float top = std::min(was.front().y, now.front().y), bottom = std::max(was.back().y, now.back().y);
            for (const float by : {row, -row}) // how far up the lines went
            {
                bool all = true;
                std::string in;
                for (const BoxLine &l : now)
                {
                    const BoxLine *from = at(was, l.x, l.y + by);
                    if (from != nullptr)
                        all = all && from->text == l.text;
                    else if (l.y + by > bottom + 0.5f || l.y + by < top - 0.5f)
                        in += (in.empty() ? "" : " ") + l.text;
                    else
                        all = false;
                }
                for (const BoxLine &l : was)
                    if (l.y - by >= top - 0.5f && l.y - by <= bottom + 0.5f)
                        all = all && at(now, l.x, l.y - by) != nullptr;
                if (all)
                {
                    down = by > 0;
                    blank = in.empty();
                    return in;
                }
            }
            return {};
        }

        void readStoryBoxes(std::vector<Item> &texts, Screen &s)
        {
            static std::vector<BoxLine> shown; // the box of the last frame
            static std::string lastWhole;      // the last whole text a box was read as, its left edge, and when it was last there
            static float lastX = 0;
            static uint32_t lastTick = 0;
            std::vector<BoxLine> showing;
            g_wholeBox = false;
            std::sort(texts.begin(), texts.end(), [](const Item &a, const Item &b) { return a.y < b.y; });
            std::vector<std::pair<float, float>> done; // the lines of a box read as drawn: not the start of a smaller one
            for (size_t a = 0; a < texts.size(); ++a)
            {
                if (texts[a].kind != Kind::Text || texts[a].font != 0 || black(texts[a].rgba) ||
                    std::find(done.begin(), done.end(), std::make_pair(texts[a].x, texts[a].y)) != done.end())
                    continue;
                std::vector<size_t> box{a};
                for (size_t b = a + 1; b < texts.size(); ++b)
                {
                    const Item &last = texts[box.back()], &next = texts[b];
                    const float dy = next.y - last.y;
                    if (dy > 30.0f)
                        break;
                    if (next.kind == Kind::Text && next.font == 0 && std::fabs(next.x - texts[a].x) <= 2.0f && dy >= 16.0f &&
                        (next.rgba & 0xFFFFFF) == (texts[a].rgba & 0xFFFFFF))
                        box.push_back(b);
                }
                // The box of the last frame, scrolled to where blank rows leave no three lines together (the Museum's profiles).
                const bool goesOn = box.size() < 3 && g_scene == kFightScene && !lastWhole.empty() && g_tick - lastTick <= 2 &&
                                    std::fabs(texts[a].x - lastX) <= 2.0f && lastWhole.find(texts[a].text) != std::string::npos &&
                                    std::count_if(texts.begin(), texts.end(), [&](const Item &i) {
                                        return i.kind == Kind::Text && i.font == 0 && std::fabs(i.x - lastX) <= 2.0f && lastWhole.find(i.text) != std::string::npos;
                                    }) >= 2;
                std::vector<const Item *> lines;
                for (size_t k : box)
                    lines.push_back(&texts[k]);
                // Or a story's page that begins so (Kilik's episode 3): all the lines at its left edge, when the game's box has them.
                bool parted = false;
                if (box.size() < 3 && !goesOn && g_scene == kFightScene && !textbox::scrolling().empty())
                {
                    std::vector<const Item *> all;
                    for (const Item &i : texts)
                        if (i.kind == Kind::Text && i.font == 0 && !black(i.rgba) && std::fabs(i.x - texts[a].x) <= 2.0f)
                            all.push_back(&i);
                    if (parted = all.size() >= 2 && !fullTextOf(all, true).empty(); parted)
                        lines = all;
                }
                if (box.size() < 3 && !goesOn && !parted)
                    continue;
                // Chronicles' characters speak at the top or the bottom (y 336), a page at a time: in RAM their pages are one text, and all
                // of them were read with the first, then nothing as the player turned them, or the last sentence again. The tutorials' boxes are between.
                const bool spoken = g_scene == chronicles::kScene && (texts[a].y < 60.0f || texts[a].y > 330.0f);
                const std::string whole = spoken ? std::string() : goesOn ? lastWhole : fullTextOf(lines, parted);
                if (whole.empty())
                {
                    for (size_t k : box)
                        done.emplace_back(texts[k].x, texts[k].y);
                    continue;
                }
                // All the lines of that text: a blank row parts its paragraphs, and each was read as the whole text.
                const float x = texts[a].x;
                showing.clear();
                size_t first = texts.size();
                for (size_t k = 0; k < texts.size();)
                {
                    const Item &i = texts[k];
                    if (i.kind != Kind::Text || i.font != 0 || std::fabs(i.x - x) > 2.0f || whole.find(i.text) == std::string::npos)
                    {
                        ++k;
                        continue;
                    }
                    showing.push_back({i.text, i.x, i.y});
                    if (first == texts.size())
                        first = k++;
                    else
                    {
                        texts[first].buttons.insert(texts[first].buttons.end(), i.buttons.begin(), i.buttons.end());
                        texts.erase(texts.begin() + static_cast<std::ptrdiff_t>(k));
                    }
                }
                texts[first].text = whole;
                lastWhole = whole, lastX = x, lastTick = g_tick, g_wholeBox = true;
                a = first;
            }
            // Chronicles' tutorial boxes: the page turned leaves a line or two of the text already said ("are as follows.").
            // (Not the heading "Unit Menu" of the menu opened after the box about it.)
            if (g_scene == chronicles::kScene && !lastWhole.empty() && g_tick - lastTick <= 40)
            {
                bool there = std::any_of(texts.begin(), texts.end(), [&](const Item &i) { return i.text == lastWhole; });
                for (size_t k = 0; k < texts.size();)
                {
                    const Item &i = texts[k];
                    if (i.kind != Kind::Text || i.font != 0 || i.text.size() < 6 || i.text == lastWhole || std::fabs(i.x - lastX) > 2.0f || i.text.find(' ') == std::string::npos ||
                        lastWhole.find(i.text) == std::string::npos)
                        ++k;
                    else if (there)
                        texts.erase(texts.begin() + static_cast<std::ptrdiff_t>(k));
                    else
                        texts[k++].text = lastWhole, there = true, lastTick = g_tick;
                }
            }
            if (!confirming())
                s.scrolled = scrolledIn(shown, showing, s.scrolledDown, s.scrolledBlank);
            else if (!shown.empty())
            {
                // The lines after those that were there already: the end of the last page is the start of this one.
                size_t same = std::min(shown.size(), showing.size());
                while (same > 0 && !std::equal(showing.begin(), showing.begin() + static_cast<std::ptrdiff_t>(same), shown.end() - static_cast<std::ptrdiff_t>(same),
                                               [](const BoxLine &a, const BoxLine &b) { return a.text == b.text; }))
                    --same;
                for (size_t k = same; k < showing.size(); ++k)
                    s.scrolled += (s.scrolled.empty() ? "" : " ") + showing[k].text;
                s.paged = !s.scrolled.empty();
            }
            s.boxed = !showing.empty();
            shown.swap(showing);
        }

        // Soul Arena's Mission Select is a grid of pictures, and a box names the one selected ("MISSION 01" over "SOUL
        // SMASH (EASY)"); a slot with no mission yet has no box. The difficulty ("EASY", gold, its "R1 Difficulty"
        // always fading in and out) looked like the selection. The box is the selection. R1 blanks its name for 8 frames, and
        // the box left stays for up to 40 beside the new one: of two, the one that came last. frameEnd() says it (`mission`)
        // without waiting for the fades, which never end while the player goes on pressing.
        void missionSelect(Screen &s, std::vector<Item> &texts)
        {
            static std::string last; // the mission selected
            s.focus.clear(), s.focusValue.clear();
            s.list = false;
            std::vector<Item> numbers;
            for (const Item &i : texts)
                if (i.text.size() <= 12 && i.text.compare(0, 8, "MISSION ") == 0 && std::isdigit(static_cast<unsigned char>(i.text[8])))
                    numbers.push_back(i);
            // A box left stays up to 40 frames beside the new one: the one for the mission under the cursor counts.
            const std::string difficulty = "(" + g_missions.difficulty + ")";
            std::string name;
            for (size_t k = texts.size(); k-- > 0;)
            {
                const Item &i = texts[k];
                bool box = i.text == "EASY" || i.text == "NORMAL" || i.text == "HARD";
                for (const Item &n : numbers)
                {
                    const bool named = i.y > n.y + 8.0f && i.y < n.y + 30.0f && std::fabs(i.x - n.x) <= 8.0f;
                    const std::string words = n.text + ": " + i.text;
                    if (named && (!g_missions.on || (words.compare(0, g_missions.begins.size(), g_missions.begins) == 0 &&
                                                     words.size() > difficulty.size() &&
                                                     words.compare(words.size() - difficulty.size(), difficulty.size(), difficulty) == 0)))
                        name = words;
                    box = box || named || i.text == n.text;
                }
                if (box)
                    texts.erase(texts.begin() + static_cast<std::ptrdiff_t>(k));
            }
            if (!g_missions.name.empty()) // known before it is drawn
                name = g_missions.name;
            else if (g_missions.empty)
                name = "No mission here, " + g_missions.difficulty;
            if (!name.empty())
                last = name;
            s.mission = name;
            s.focus = last;
        }

        // Our description of the Art Gallery's picture the cursor is on, or that is open: "" for none (locked, a movie).
        std::string galleryWords()
        {
            if (g_scene != kGalleryScene || !(g_museum.grid || g_museum.viewing) || g_museum.locked || g_museum.number == 0)
                return {};
            return looks::galleryPicture(g_museum.category, g_museum.number);
        }

        // "Picture", and on Automatic what it shows.
        std::string pictureWords(const char *what)
        {
            const std::string words = settings::on(settings::Gallery) ? galleryWords() : std::string();
            return words.empty() ? what : std::string(what) + ". " + words;
        }

        // The Museum, whose words frameEnd() says itself, as the cursor moves: they can be the same from one thing to the next, and two
        // that take turns were each said once. Taken out of the items here.
        void museumTexts(Screen &s, std::vector<Item> &texts)
        {
            static std::string movie; // the last one's name, still drawn for a moment beside the menu's help as the movies close
            static uint32_t movieTick = 0;
            if (g_scene == kGalleryScene && !g_museum.grid && !movie.empty() && g_tick - movieTick <= 30)
                texts.erase(std::remove_if(texts.begin(), texts.end(), [](const Item &i) { return i.kind == Kind::Label && i.text == movie; }), texts.end());
            // The Art Gallery: pictures without a name, of which the screen shows only which are locked (blank tiles).
            if (g_museum.grid)
            {
                if (g_museum.locked)
                    s.museum = "Locked";
                else if (!g_museum.movies)
                    s.museum = pictureWords("Picture");
                for (size_t k = texts.size(); k-- > 0;)
                {
                    const Item &i = texts[k];
                    const bool help = g_museum.movies && i.kind == Kind::Label && !i.hint && i.x < 40.0f;
                    if (help && !g_museum.locked && i.text != "Select a movie.")
                    {
                        s.museum = i.text;
                        movie = i.text, movieTick = g_tick;
                    }
                    if (help || (i.kind == Kind::Text && i.font == 1 && i.y > 300.0f && (i.text == "Page" || i.text.find('/') != std::string::npos)))
                        texts.erase(texts.begin() + static_cast<std::ptrdiff_t>(k));
                }
                if (s.museum.empty())
                    return;
                s.focus = (g_museum.pages > 1 ? "Page " + std::to_string(g_museum.page + 1) + "/" + std::to_string(g_museum.pages) + ". " : "") + s.museum;
                s.focusValue.clear();
                s.list = false;
            }
            // The Event Viewer: the name of the event, in a box at the right.
            else if (g_museum.events)
            {
                for (size_t k = texts.size(); k-- > 0;)
                    if (const Item &i = texts[k]; i.kind == Kind::Text && i.font == 0 && i.y > 110.0f && i.y < 180.0f)
                    {
                        s.museum = i.text + (s.museum.empty() ? "" : " " + s.museum);
                        texts.erase(texts.begin() + static_cast<std::ptrdiff_t>(k));
                    }
            }
            // A character's voice: the line, and its number under it at the right ("2/152").
            else if (viewer())
            {
                const auto count = [](const Item &i) {
                    return i.kind == Kind::Text && i.font == 1 && i.x > 400.0f && i.y > 380.0f && i.text.find('/') != std::string::npos &&
                           i.text.find_first_not_of("0123456789/") == std::string::npos;
                };
                const auto at = std::find_if(texts.begin(), texts.end(), count);
                if (at == texts.end())
                    return;
                s.voice = at->text;
                for (size_t k = texts.size(); k-- > 0;)
                    if (const Item &i = texts[k]; count(i) || (i.kind == Kind::Text && i.font == 0 && i.y > 320.0f && i.y < 390.0f))
                    {
                        if (!count(i))
                            s.museum = i.text + (s.museum.empty() ? "" : " " + s.museum);
                        texts.erase(texts.begin() + static_cast<std::ptrdiff_t>(k));
                    }
            }
        }

        bool choosing() { return g_select.on && (g_select.player[0].choosing || g_select.player[1].choosing); }

        bool onHandicap() { return g_select.on && (g_select.player[0].handicap || g_select.player[1].handicap); }

        // Over a memory card's panel or the bonus characters', and over the list of characters it opens.
        bool panelHeading(const std::string &text) { return text.compare(0, 16, "MEMORY CARD slot") == 0 || text == "BONUS CHARACTER"; }

        // "COSTUME 1", "EDIT COLOR 2", at the top over the character.
        bool costumeLine(const Item &i)
        {
            return i.kind == Kind::Text && i.y < 60.0f && (i.text.compare(0, 8, "COSTUME ") == 0 || i.text.compare(0, 11, "EDIT COLOR ") == 0);
        }

        // A player who has chosen keeps the name on the screen while the other chooses: over an empty panel, where the
        // other has no name, it passed for the new one ("ROCK").
        void dropChosen(std::vector<Item> &texts)
        {
            if (!choosing() && !onHandicap())
                return;
            texts.erase(std::remove_if(texts.begin(), texts.end(),
                                       [](const Item &i) {
                                           return characterName(i) && g_select.player[side(i)].done;
                                       }),
                        texts.end());
        }

        // Battle Theater's random panels draw their name ("RANDOM", font 1 at the top) and the game's words under it in three lines,
        // 5 to 36 frames after the move, fading in and out. frameEnd() says both at once, from the panel's picture: what is drawn
        // is left out, while it fades out too.
        void dropRandom(std::vector<Item> &texts)
        {
            if (!g_select.on || !(g_select.player[0].state == 0 || g_select.player[1].state == 0))
                return; // (the stage select has a "RANDOM" too)
            static const char *const kLines[] = {"Regular characters", "will be selected", "at random.", "Use a custom character",
                                                 "with parts selected", select::randomWords(select::Random::Regular),
                                                 select::randomWords(select::Random::Creation)}; // (lines, or joined: paragraphs())
            texts.erase(std::remove_if(texts.begin(), texts.end(),
                                       [](const Item &i) {
                                           if (i.kind == Kind::Text)
                                               return i.font == 1 && i.y < 100.0f && (i.text == "RANDOM" || i.text == "RANDOM CREATION");
                                           return std::any_of(std::begin(kLines), std::end(kLines), [&](const char *l) { return i.text == l; });
                                       }),
                        texts.end());
        }

        // The handicap page of versus, one for each player on their side: the heading, the percentage and the character's name.
        // Out of the items: both can be on it at once, with the same words (handicap()).
        void takeHandicaps(Screen &s, std::vector<Item> &texts)
        {
            if (!g_select.on)
                return;
            texts.erase(std::remove_if(texts.begin(), texts.end(),
                                       [&](const Item &i) {
                                           const size_t k = side(i);
                                           if (i.kind != Kind::Text || !g_select.player[k].handicap)
                                               return false;
                                           if (i.font == 1 && !i.text.empty() && i.text.back() == '%')
                                               s.handicaps[k] = i.text;
                                           else if (characterName(i))
                                               s.handicapOf[k] = i.text;
                                           else
                                               return i.text == "HANDICAP SETTINGS";
                                           return true;
                                       }),
                        texts.end());
        }

        // The text of the panel SELECT opens over a weapon, which explains its icons one at a time.
        bool panelText(const Item &i)
        {
            return i.kind == Kind::Label && !i.hint && i.y > 60.0f && i.y < 220.0f && g_select.player[side(i)].choosing &&
                   g_select.player[side(i)].panel;
        }

        // The effects are said with the weapon (frameEnd), so the panel adds nothing when another weapon is shown
        // with it open: its text is dropped until the player turns its page, or opens it again. Its page ("1/2") is
        // never said.
        void effectsPanel(std::vector<Item> &texts)
        {
            static int weapon[2] = {-1, -1}, page[2] = {0, 0};
            static bool said[2] = {false, false};
            for (size_t k = 0; k < 2; ++k)
            {
                const select::Player &p = g_select.player[k];
                if (!p.panel || p.page > page[k])
                    said[k] = false;
                if (p.weapon != weapon[k])
                    said[k] = p.panel && settings::on(settings::WeaponEffects);
                weapon[k] = p.weapon;
                page[k] = p.page;
            }
            texts.erase(std::remove_if(texts.begin(), texts.end(),
                                       [](const Item &i) {
                                           const select::Player &p = g_select.player[side(i)];
                                           if (!p.choosing || p.weapon < 0)
                                               return false;
                                           const bool count = i.kind == Kind::Text && i.text.size() == 3 && i.text[1] == '/';
                                           return (count && i.y > 60.0f && i.y < 220.0f) || (panelText(i) && said[side(i)]);
                                       }),
                        texts.end());
        }

        // The weapon select: the weapon's name is the selection. A character's two own weapons have the
        // same name ("Onslaught") and only the picture differs: "1P" and "2P".
        void weaponSelect(Screen &s, std::vector<Item> &texts)
        {
            for (Item &i : texts)
            {
                const select::Player &p = g_select.player[side(i)];
                if (i.kind != Kind::Label || i.hint || !p.choosing || p.weapon < 0 || std::fabs(i.y - 242.0f) > 4.0f)
                    continue;
                i.text += select::ownWeapon(i.text, p.weapon);
                if (!s.startMenu.empty())
                    continue; // START's menu is over it, and has the selection: the weapon is said again as it closes
                s.weapons[side(i)] = i.text;
                s.weapon = true;
            }
            // Two players: the one who has moved, else the one last said.
            for (size_t k = 2; k-- > 0;)
                if (!s.weapons[k].empty() && (s.weapons[k] != g_shown.weapons[k] || s.focus.empty() || s.weapons[1 - k].empty()))
                    s.focus = s.weapons[k];
            if (s.weapon)
            {
                if (s.weapons[0] == g_shown.weapons[0] && s.weapons[1] == g_shown.weapons[1] &&
                    (g_shown.focus == s.weapons[0] || g_shown.focus == s.weapons[1]))
                    s.focus = g_shown.focus;
                s.focusValue.clear();
            }
            effectsPanel(texts);
            if (s.weapon && std::any_of(texts.begin(), texts.end(), [](const Item &i) { return i.text == kWeaponBanner; }))
                s.title = kWeaponBanner;
        }

        // What a player is on, beside another who is in the list of bonus characters: a row of that list, or a weapon.
        const std::string &inHand(const Screen &s, size_t k) { return s.rows[k].empty() ? s.weapons[k] : s.rows[k]; }
        bool besideList(const Screen &s) { return !(s.rows[0].empty() && s.rows[1].empty()) && !inHand(s, 0).empty() && !inHand(s, 1).empty(); }

        // The list of bonus characters, one for each player in versus. Two of them, or one beside the other player's weapon: the general rules
        // know one selection, and player 2's moves were silent. The selection is that of the one who has moved, else the one last said.
        void bonusLists(Screen &s, const std::vector<Item> &texts)
        {
            if (!choosing() || !s.startMenu.empty())
                return;
            for (size_t k = 0; k < 2; ++k)
            {
                const select::Player &p = g_select.player[k];
                if (!p.choosing || p.weapon >= 0 || p.slot != select::kBonusSlot)
                    continue;
                const Item *row = nullptr; // the only one that isn't in the grey of a row at rest
                int lit = 0;
                bool drawn = false, focused = false;
                for (const Item &i : texts)
                    if (i.kind == Kind::Text && i.font == 1 && side(i) == k && i.y > 110.0f && i.y < 240.0f && !black(i.rgba))
                    {
                        drawn = true, focused = focused || i.text == s.focus;
                        if ((i.rgba & 0xFFFFFFu) != 0x707070u)
                            row = &i, ++lit;
                    }
                if (lit == 1)
                    s.rows[k] = row->text;
                else if (drawn)
                    s.rows[k] = focused ? s.focus : g_shown.rows[k];
            }
            if (!besideList(s))
                return;
            if (inHand(s, 0) != inHand(g_shown, 0))
                s.focus = inHand(s, 0);
            else if (inHand(s, 1) != inHand(g_shown, 1) || g_shown.focus == inHand(s, 1))
                s.focus = inHand(s, 1);
            else
                s.focus = inHand(s, 0);
            s.focusValue.clear();
        }

        // In such a list beside the other player: the selection is another, though the words can be those of the other's row.
        bool listMoved(const Screen &now, const Screen &before)
        {
            if (!besideList(now))
                return false;
            return (now.rows[0] == now.focus && before.rows[0] != now.focus) || (now.rows[1] == now.focus && before.rows[1] != now.focus);
        }

        // The stage select (the scene of the character select, once both have chosen): the stage under the cursor is the
        // selection. Its name is a label that slides from the stage's place on the map to the left of its picture, or
        // "RANDOM". "1/3" under one that has variations is never said: the name has the variation ("Grand Labyrinth
        // (Darkness)"). The heading flashes, the other player's "PLEASE WAIT" doesn't.
        void stageSelect(Screen &s, std::vector<Item> &texts)
        {
            const auto heading = [](const std::string &t) {
                return t.size() > 12 && t.compare(t.size() - 12, 12, "SELECT STAGE") == 0;
            };
            std::string title = heading(g_shown.title) ? g_shown.title : std::string();
            for (const Item &i : texts)
                if (i.kind == Kind::Text && (heading(i.text) || i.text == "PLEASE WAIT"))
                {
                    s.stage = true;
                    if (heading(i.text))
                        title = i.text;
                }
            if (!s.stage)
                return;
            if (!title.empty())
                s.title = title;
            for (const Item &i : texts)
                if ((i.kind == Kind::Label && !i.hint && i.y > 60.0f && i.y < 290.0f && i.text.back() != '.') || i.text == "RANDOM")
                    s.focus = i.text, s.focusValue.clear();
            texts.erase(std::remove_if(texts.begin(), texts.end(), [](const Item &i) {
                            return i.kind == Kind::Text && i.text.size() == 3 && i.text[1] == '/';
                        }),
                        texts.end());
        }

        // Lines from the top down, each from left to right. A line is what is within 6 pixels of its highest item. (Not
        // one sort by "the same y within 6, else by y": items 4 pixels apart down the screen make that contradict
        // itself, and std::sort may then run off the end.)
        void readingOrder(std::vector<Item> &texts)
        {
            std::stable_sort(texts.begin(), texts.end(), [](const Item &a, const Item &b) { return a.y < b.y; });
            for (auto line = texts.begin(); line != texts.end();)
            {
                const float y = line->y;
                const auto next = std::find_if(line, texts.end(), [&](const Item &i) { return i.y - y > 6.0f; });
                std::stable_sort(line, next, [](const Item &a, const Item &b) { return a.x < b.x; });
                line = next;
            }
        }

        // The items as chronicles.cpp and competition.cpp are given them.
        template <typename T>
        std::vector<T> drawnAs(const std::vector<Item> &items)
        {
            std::vector<T> drawn(items.size());
            for (size_t k = 0; k < items.size(); ++k)
            {
                const Item &i = items[k];
                drawn[k].text = i.text, drawn[k].font = i.kind == Kind::Label ? -1 : i.font;
                drawn[k].x = i.x, drawn[k].y = i.y, drawn[k].rgba = i.rgba;
            }
            return drawn;
        }
        // Those they have taken, out.
        template <typename T>
        void dropTaken(std::vector<Item> &items, const std::vector<T> &drawn)
        {
            std::vector<Item> left;
            for (size_t k = 0; k < items.size(); ++k)
                if (!drawn[k].taken)
                    left.push_back(items[k]);
            items.swap(left);
        }

        // Words of our own as an item: at the end of the page, and in a font the game doesn't have, so that no rule about a font's
        // rows takes it for a list. More than one: each in the next font, 20 px further down.
        constexpr float kOurs = 500.0f;
        Item ownItem(const std::string &words, int which = 0)
        {
            Item i;
            i.text = words;
            i.font = 10 + which;
            i.rgba = 0x80707070u;
            i.y = kOurs + 20.0f * static_cast<float>(which);
            return i;
        }

        // World Competition (scene 22): its tables leave the items, and come back as sentences (tableItems()); its
        // scrolling schedule just leaves, and its button bar is marked as one (its icons are no part of the labels).
        competition::Page takeTables(std::vector<Item> &items)
        {
            if (g_scene != competition::kScene)
                return {};
            std::vector<competition::Text> drawn = drawnAs<competition::Text>(items);
            // The gold a competition gives in all, there before the page counts up to it (docs/GAME.md). Should the page stop short of it, what it shows counts.
            constexpr uint32_t kGold = 0x4ED898;
            constexpr int kStopped = 150; // frames: it rests for 120 between the wins' and the prize
            static int total = -1, still = 0;
            const int whole = guest::usaDisc() && still < kStopped ? static_cast<int>(u32(kGold)) : 0;
            competition::Page page = competition::read(drawn, whole);
            still = page.total >= 0 && page.total == total ? still + 1 : 0;
            total = page.total;
            for (size_t k = 0; k < items.size(); ++k)
                items[k].hint = items[k].hint || drawn[k].hint;
            dropTaken(items, drawn);
            return page;
        }

        // A table's sentences as items, below the dialogs that open over it. The first is the focus: said with the title, and
        // again when a dialog over the table closes.
        void tableItems(const competition::Page &page, std::vector<Item> &texts)
        {
            if (!page.focus.empty())
                texts.push_back(ownItem(page.focus));
            int which = 0;
            for (const std::string &line : page.lines)
                texts.push_back(ownItem(line + ".", ++which));
        }

        // The discipline in "The discipline of this weapon is / Soul of Taki.", or "" (armor, items, not typed yet).
        std::string shopDiscipline(const std::vector<Item> &texts)
        {
            const Item *line = nullptr, *next = nullptr;
            for (const Item &i : texts)
                if (i.text.compare(0, 32, "The discipline of this weapon is") == 0)
                    line = &i;
            if (line == nullptr)
                return {};
            std::string name = line->text.substr(32);
            for (const Item &i : texts)
                if (i.font == line->font && i.y > line->y + 4.0f && i.y < line->y + 30.0f && std::fabs(i.x - line->x) < 4.0f)
                    next = &i;
            if (next != nullptr)
                name += " " + next->text;
            const size_t a = name.find_first_not_of(' '), dot = name.rfind('.');
            return a == std::string::npos || dot == std::string::npos || dot < a ? std::string() : name.substr(a, dot - a);
        }

        // Words of our own, as one more line at the end of the page, or at y.
        void ownLine(const std::string &words, bool wanted, std::vector<Item> &texts, float y = kOurs)
        {
            if (words.empty() || !wanted)
                return;
            Item i = ownItem(words);
            i.y = y;
            texts.insert(y < kOurs ? std::find_if(texts.begin(), texts.end(), [&](const Item &o) { return o.y >= y; }) : texts.end(), i);
        }

        // A weapon's effects and our description, as one more line at the end of the page: what the settings let be read by
        // itself. The context key reads all of it.
        void weaponLine(Screen &s, const std::string &does, const std::string &words, bool news, std::vector<Item> &texts)
        {
            s.about = does + (does.empty() || words.empty() ? "" : " ") + words;
            if (!news)
                return;
            std::string line;
            if (settings::on(settings::WeaponEffects))
                line = does;
            if (settings::on(settings::Weapons) && !words.empty())
                line += (line.empty() ? "" : " ") + words;
            ownLine(line, true, texts);
        }

        // The Shop's keeper types a letter a frame, over up to four lines: "Weapon Demonstrations, viewable in" / "Museum
        // Mode.". Read as drawn it came late, or without its end. All of it is known as soon as it starts, or a dialog's question.
        void keeperWhole(std::vector<Item> &texts)
        {
            // With the item display on, the thing selected is loaded behind a "NOW LOADING" that fades in and out: half a second was
            // waited for it.
            if (g_shop.item >= 0)
                texts.erase(std::remove_if(texts.begin(), texts.end(), [](const Item &i) { return i.text == "NOW LOADING"; }), texts.end());
            if (g_shop.keeper.empty())
                return;
            std::vector<const Item *> lines;
            for (const Item &i : texts)
                if (keeperLine(i))
                    lines.push_back(&i);
            std::sort(lines.begin(), lines.end(), [](const Item *a, const Item *b) { return a->y < b->y; });
            std::string drawn;
            for (const Item *i : lines)
                drawn += i->text;
            if (drawn.empty() || !shop::startsWith(g_shop.keeper, drawn))
                return; // (what it said before, the frame it changes)
            Item whole = *lines.front();
            whole.text = g_shop.keeper;
            texts.erase(std::remove_if(texts.begin(), texts.end(), keeperLine), texts.end());
            texts.push_back(whole);
        }

        // The Armor Shop's keeper says nothing of the clothes: our description, as Character Creation has it. The Items Shop's says
        // what each thing is, and there is no more to it: the context key says nothing there (the user, 2026-12-18).
        void shopItem(Screen &s, std::vector<Item> &texts)
        {
            s.shopItem = g_shop.item, s.shopAt = g_shop.row, s.shopTab = g_shop.tab;
            static int item = -1;
            static bool asked = false; // "Is this what you're looking for?" since it was selected: described already
            if (g_shop.item != item)
                item = g_shop.item, asked = false;
            asked = asked || s.focus == "Yes" || s.focus == "No";
            if (g_shop.known && g_shop.item < 0) // the menu (Buy weapons, Save...): the keeper beside it
            {
                s.about = looks::shopKeeper(static_cast<int>(g_shop.counter));
                return;
            }
            if (g_shop.item < 0 || s.focus.empty() || s.focus == "Yes" || s.focus == "No")
                return;
            if (g_shop.counter == shop::Counter::Armor)
                ownLine(s.about = creator::describe(g_shop.item), settings::on(settings::CreationItems) && !asked, texts, 280.0f); // before "Which one would you like?"
        }

        // The Shop: what the weapon selected does, which the screen shows as icons under "Special Effects", as one more
        // line after the keeper's words (the weapon's discipline), once those are typed. Not again when the player comes
        // back to the same weapon from the question "Is this what you're looking for?".
        void shopEffects(Screen &s, std::vector<Item> &texts)
        {
            static std::string weapon, discipline;     // the discipline goes when the keeper says something else ("Sorry, it's sold out!")
            static uint32_t since = 0;                 // the tick the weapon was selected
            static bool typed = false, asked = false;  // since then: its discipline typed, the question asked
            texts.erase(std::remove_if(texts.begin(), texts.end(), [](const Item &i) { return i.text == "Special Effects"; }),
                        texts.end());
            if (s.focus.empty())
                return; // between two rows
            const std::string does = effects::inShop();
            if (s.focusValue.empty() || !std::isdigit(static_cast<unsigned char>(s.focusValue[0]))) // not a row with a price
            {
                asked = (g_shop.known ? g_shop.item >= 0 : !does.empty()) || s.focus == "Yes" || s.focus == "No"; // the icons stay behind the question, not behind the Shop's menu
                if (!asked)
                    weapon.clear();
                return;
            }
            if (s.focus != weapon)
                weapon = s.focus, since = g_tick, typed = asked = false, discipline.clear();
            typed = typed || !g_typing.empty();
            // The last weapon's words stay a moment before this one's are typed. (They may not be, when they are the same.)
            s.aboutWait = !g_typing.empty() || (!typed && g_tick - since < 60);
            if (const std::string now = shopDiscipline(texts); !now.empty())
                discipline = now;
            if (g_shop.known) // nothing to wait for but the icons, which are this weapon's 4 frames after the move
                s.aboutWait = g_tick - since < (discipline.empty() ? 60u : 6u);
            if (s.aboutWait)
                return;
            weaponLine(s, does, discipline.empty() ? "" : looks::weaponOf(discipline, s.focus), !asked, texts);
        }

        // EQUIP's list for a created character with a "Soul of Taki" discipline has her two own weapons, with one name: "1P" and
        // "2P", as at the weapon select, or moving from one to the other would say nothing.
        void equipOwnWeapons(const std::string &heading, std::vector<Item> &texts)
        {
            if (heading != "SELECT WEAPON")
                return;
            for (Item &a : texts)
                for (Item &b : texts)
                    if (&a != &b && a.kind == Kind::Text && b.kind == Kind::Text && a.font == 1 && b.font == 1 && a.text == b.text &&
                        a.y < b.y && a.x == b.x && *select::ownWeapon(a.text, 0) != 0)
                        b.text += select::ownWeapon(a.text, 1), a.text += select::ownWeapon(a.text, 0);
        }

        // The row selected, from the game's own lists (rows.h), when that row is drawn. By the colours, a window of the pause menu and the row it
        // was opened from, which goes on blinking under it, took turns or passed for each other (the user's report, 2026-12-19), and a row is
        // told only once it is seen to blink.
        const Item *drawnRow(const rows::List &list, const std::vector<Item> &texts, bool &scrolling)
        {
            if (list.kind == rows::List::Units)
            {
                for (const Item &i : texts)
                    if (i.kind == Kind::Text && i.font == 1 && !black(i.rgba) && i.x >= list.x && i.x < list.x + rows::kUnitWide && i.y >= list.y - 4.0f &&
                        i.y < list.y + rows::kUnitHigh - 4.0f)
                        return &i;
                return nullptr;
            }
            const auto at = static_cast<size_t>(list.selected);
            const std::string row = clean(list.rows[at]), own = list.kind == rows::List::Box ? row + select::ownWeapon(row, list.selected) : row;
            if (row.empty())
                return nullptr;
            // The Tutorial's courses and lessons, in outlined letters. The list scrolls, and a row that came in was read while the selected one was white.
            int others = 0;
            if (list.kind == rows::List::Window)
                for (const Item &i : texts)
                    if (i.kind == Kind::Label && !i.hint)
                    {
                        if (i.text == row)
                            return &i;
                        others += std::any_of(list.rows.begin(), list.rows.end(), [&](const std::string &r) { return clean(r) == i.text; });
                    }
            scrolling = scrolling || others > 1;
            // A menu's words can have codes for how they are drawn before them ("$z0.94/1.0Chronicles of the Sword", "$R32.0Infantry"); Options draws "Game Settings" in capitals.
            const auto same = [](const std::string &a, const std::string &b) {
                return std::equal(a.begin(), a.end(), b.begin(), b.end(), [](char x, char y) {
                    return std::toupper(static_cast<unsigned char>(x)) == std::toupper(static_cast<unsigned char>(y));
                });
            };
            const auto is = [&](const std::string &t) {
                return t == row || t == own || (list.kind == rows::List::Window && same(t, row)) ||
                       (list.kind != rows::List::Window && row[0] == '$' && t.size() > 1 && t.size() < row.size() && row.compare(row.size() - t.size(), t.size(), t) == 0);
            };
            for (const Item &i : texts)
            {
                if (i.kind != Kind::Text || i.font != 1 || i.icon || black(i.rgba) || !is(i.text))
                    continue;
                // At its place: a page's heading can have a row's words ("Options").
                if (list.kind == rows::List::Menu && (std::fabs(i.y - list.y) > 16.0f || i.x > list.x + 8.0f || list.x - i.x > 200.0f))
                    continue;
                // "CLOSE" is in the window underneath too, drawn before this one is: the row beside it is there as well.
                const size_t by = at + 1 < list.rows.size() ? at + 1 : at - 1;
                if (list.kind == rows::List::Window && list.rows.size() > 2 && std::none_of(texts.begin(), texts.end(), [&, beside = clean(list.rows[by])](const Item &o) {
                        const float down = by > at ? o.y - i.y : i.y - o.y;
                        return same(o.text, beside) && down > 8.0f && down < 48.0f;
                    }))
                    continue;
                return &i;
            }
            return nullptr;
        }

        void knownRow(Screen &s, const std::vector<Item> &texts)
        {
            const bool box = !s.chronicle.heading.empty() || s.chronicle.window; // what is behind it is out of the texts already
            for (const rows::List &list : rows::read(g_scene))
            {
                if ((list.kind != rows::List::Window && (list.kind == rows::List::Box) != box) || (list.kind == rows::List::Units && !s.chronicle.briefing))
                    continue;
                if (const Item *i = drawnRow(list, texts, s.scrolling))
                {
                    // Scrolled, the units' words are drawn 3 frames after the row selected has changed.
                    static int above = -1;
                    static uint32_t since = 0;
                    if (list.kind == rows::List::Units && above != list.place - list.selected)
                        above = list.place - list.selected, since = g_tick;
                    s.stale = list.kind == rows::List::Units && g_tick - since < 3;
                    s.focus = i->text, s.known = true, s.place = list.place, s.blinks = list.kind != rows::List::Units, s.scrolling = false;
                    return;
                }
            }
        }

        // The weapon selected on the EQUIP page: its effects, once it has loaded, and our description. The
        // page doesn't say the discipline: it is the one chosen on the page before.
        void equipWeapon(Screen &s, std::vector<Item> &texts)
        {
            static std::string discipline;
            if (s.chronicle.heading == "SELECT DISCIPLINE" && !s.focus.empty())
                discipline = s.focus;
            if (s.chronicle.heading != "SELECT WEAPON" || s.focus.empty())
                return;
            const select::Player shown = select::equipped();
            s.aboutWait = guest::usaDisc() && !shown.loaded;
            if (!s.aboutWait)
                weaponLine(s, shown.effects, looks::weaponOf(discipline, s.focus), true, texts);
        }

        // Chronicles' saved games: the one selected as the focus, when no dialog over them has one.
        void savedGames(Screen &s, std::vector<Item> &texts)
        {
            std::vector<chronicles::Text> drawn = drawnAs<chronicles::Text>(texts);
            const std::string file = chronicles::selectedFile(drawn, s.chronicle.heading);
            if (file.empty())
                return;
            dropTaken(texts, drawn);
            if (s.focus.empty())
                texts.push_back(ownItem(s.focus = file));
        }

        // Chronicles' story boxes: who speaks (font 1) and up to three lines (font 0), over the map at the top or over a picture
        // at the bottom, and nothing else.
        bool storyBox(const std::vector<Item> &texts)
        {
            if (g_scene != chronicles::kScene)
                return false;
            const auto at = [](const Item &i, float x, float y0, float y1) { return std::fabs(i.x - x) <= 4.0f && i.y >= y0 && i.y <= y1; };
            int names[2] = {0, 0}, lines[2] = {0, 0};
            for (const Item &i : texts)
                if (i.kind != Kind::Text)
                    continue;
                else if (i.font == 1 && (at(i, 299.0f, 90.0f, 98.0f) || at(i, 98.0f, 306.0f, 314.0f)))
                    ++names[i.y > 200.0f];
                else if (i.font == 0 && (at(i, 24.0f, 18.0f, 62.0f) || at(i, 120.0f, 330.0f, 375.0f)))
                    ++lines[i.y > 200.0f];
                else
                    return false;
            return (names[0] == 1 && lines[0] > 0 && names[1] + lines[1] == 0) || (names[1] == 1 && lines[1] > 0 && names[0] + lines[0] == 0);
        }

        // A row drawn dark: the Shop's and Chronicles' way to say that it can't be chosen, or is already.
        bool dim(const Item &i)
        {
            return std::max({i.rgba & 0xFFu, (i.rgba >> 8) & 0xFFu, (i.rgba >> 16) & 0xFFu}) <= 0x48u;
        }

        // The Shop draws dim both what the player has and what costs more than their gold, all one grey. What they have is known
        // by having been dim while they could pay for it, or by their gold going down by its price (USA; elsewhere the gold
        // isn't known, and dim is "sold out").
        constexpr uint32_t kGold = 0x4ED894; // at once: the number on the screen counts down to it
        std::set<std::string> g_owned;       // rows of the Shop, as ownedRow() has them

        // "name: price", and at the items' counter the row in its list: one "Custom Character +1" can be owned, and the next not.
        std::string ownedRow(const std::string &name, const std::string &price, int place) { return name + ": " + price + (place < 0 ? "" : " in row " + std::to_string(place)); }

        void shopStock(const std::vector<Item> &texts)
        {
            static uint32_t gold = 0;
            static std::string row; // the last one selected, while its question is asked
            static uint32_t price = 0;
            if (g_scene != kShopScene)
            {
                g_owned.clear(), row.clear(), gold = price = 0;
                return;
            }
            static int place = -1; // the row in the list. The list is drawn a frame after it changes: until then its rows are not known
            const bool settled = place == g_shop.row;
            place = g_shop.row;
            if (!guest::usaDisc())
                return;
            const uint32_t now = u32(kGold);
            if (!row.empty() && now < gold && gold - now == price)
                g_owned.insert(row);
            const bool same = now == gold; // (the rows are drawn anew a frame after it changes)
            gold = now;
            if (!settled)
                return;
            const auto selected = std::find_if(texts.begin(), texts.end(), [](const Item &i) { return i.kind == Kind::Text && i.font == 0 && std::fabs(i.x - 48.0f) <= 4.0f && !shopRest(i); });
            if (place >= 0 && selected == texts.end())
                return;
            for (const Item &i : texts)
                for (const Item &v : texts)
                    if (i.kind == Kind::Text && v.kind == Kind::Text && i.font == 0 && v.font == 0 && std::fabs(i.x - 48.0f) <= 4.0f &&
                        std::fabs(v.x - 330.0f) <= 60.0f && std::fabs(v.y - i.y) <= 2.0f && number(v.text) && v.text.size() < 9)
                    {
                        const uint32_t cost = static_cast<uint32_t>(std::stoul(v.text));
                        const int at = place < 0 ? -1 : place + static_cast<int>(std::lround((i.y - selected->y) / 20.0f)); // (the rows are 20 apart)
                        if (dim(i) && same && cost <= now)
                            g_owned.insert(ownedRow(i.text, v.text, at));
                        if (i.text == g_shown.focus && at == place)
                            row = ownedRow(i.text, v.text, at), price = cost;
                    }
        }

        constexpr const char *kSoldOut = "sold out", *kTooDear = "not enough gold";

        // The Shop: "sold out" or "not enough gold" after the price of a selected row that is drawn dim.
        void soldOut(const std::vector<Item> &texts, const std::string &focus, std::string &value)
        {
            const Item *f = g_scene == kShopScene ? focusItem(texts, focus) : nullptr;
            if (f == nullptr || f->kind != Kind::Text || !dim(*f))
                return;
            const bool dear = guest::usaDisc() && number(value) && value.size() < 9 && std::stoul(value) > u32(kGold) &&
                              g_owned.count(ownedRow(focus, value, g_shop.row)) == 0;
            const std::string why = dear ? kTooDear : kSoldOut;
            value += value.empty() ? why : ", " + why;
        }

        // Takes what soldOut() added off a row's value, and gives it as a sentence of its own; "" for a row that can be bought.
        std::string takeStatus(std::string &value)
        {
            for (const std::string why : {kSoldOut, kTooDear})
                if (value.size() >= why.size() && value.compare(value.size() - why.size(), why.size(), why) == 0)
                {
                    value.erase(value.size() - why.size());
                    if (value.size() >= 2 && value.compare(value.size() - 2, 2, ", ") == 0)
                        value.erase(value.size() - 2);
                    std::string out = why + ".";
                    out[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(out[0])));
                    return out;
                }
            return {};
        }

        // Chronicles' BATTLE RESULT (in the fight's scene, 8): its table as one sentence.
        void battleResult(std::vector<Item> &texts)
        {
            std::vector<chronicles::Text> drawn = drawnAs<chronicles::Text>(texts);
            static uint32_t lastTick = 0; // the page is only looked at while it is there: the battle before's was the last
            const std::string line = chronicles::battleResult(drawn, g_tick - lastTick > 30);
            lastTick = g_tick;
            dropTaken(texts, drawn);
            if (!line.empty())
                texts.push_back(ownItem(line));
        }

        // Chronicles of the Sword (scene 44): the panel at the bottom leaves the items, and what is behind an open window.
        // In the briefing the panel comes back as one sentence (chronicleItems()); on the map, chronicles::map() says it.
        chronicles::Page takeChronicle(std::vector<Item> &items)
        {
            if (g_scene != chronicles::kScene)
                return {};
            std::vector<chronicles::Text> drawn = drawnAs<chronicles::Text>(items);
            chronicles::Page page = chronicles::arrange(drawn);
            for (size_t k = 0; k < items.size(); ++k)
            {
                items[k].text = drawn[k].text;
                // UNIT TYPE's help has icons in it ("Field Map: Move S ..." / "Attack Stronghold A"): no button bar.
                if (items[k].x < 300.0f)
                    items[k].hint = false;
            }
            dropTaken(items, drawn);
            return page;
        }

        void chronicleItems(const chronicles::Page &page, std::vector<Item> &texts)
        {
            // The lines as last read. A menu opened over the page and closed doesn't make them news: only what it changed.
            static std::string last[3], skip[3];
            static uint32_t arrivals = 0;
            if (arrivals != g_arrivals)
            {
                arrivals = g_arrivals;
                for (size_t k = 0; k < 3; ++k)
                    last[k].clear(), skip[k].clear();
            }
            if (!page.result.empty())
                texts.push_back(ownItem(page.result));
            if (!page.briefing)
            {
                for (size_t k = 0; k < 3; ++k)
                    last[k].clear(), skip[k].clear();
                return;
            }
            if (page.window)
            {
                for (size_t k = 0; k < 3; ++k)
                    skip[k] = last[k];
                return;
            }
            const std::string lines[2] = {page.panel, page.selected};
            for (size_t k = 0; k < 2; ++k)
            {
                if (lines[k].empty())
                    continue;
                if (lines[k] != skip[k])
                {
                    skip[k].clear();
                    texts.push_back(ownItem(lines[k] + (lines[k].back() == '.' ? "" : "."), static_cast<int>(k)));
                }
                last[k] = lines[k];
            }
        }

        // World Competition's menus: only the selected row is read. ("Tournament" was followed by "League", as if it
        // were a league.)
        void oneMenuRow(const std::string &focus, std::vector<Item> &texts)
        {
            const auto row = [](const Item &i) {
                return i.kind == Kind::Text && competition::menuRow({i.text, i.font, i.x, i.y, i.rgba});
            };
            const Item *f = focusItem(texts, focus);
            if (f != nullptr && row(*f))
                texts.erase(std::remove_if(texts.begin(), texts.end(), [&](const Item &i) { return row(i) && i.text != focus; }),
                            texts.end());
        }

        // The Glossary's list of terms: the type over it ("State") is its heading, said with the term when L1 or R1 changes it. Not
        // "1" and "9", which of the types it is.
        void glossaryList(Screen &s, std::vector<Item> &texts)
        {
            const auto top = [](const Item &i) { return i.kind == Kind::Text && i.font == 1 && i.y > 80.0f && i.y < 110.0f; };
            if (std::none_of(texts.begin(), texts.end(), [&](const Item &i) { return top(i) && number(i.text); }))
                return; // a term's page: its name is there
            for (const Item &i : texts)
                if (top(i) && !number(i.text))
                    s.chronicle.heading = i.text;
            texts.erase(std::remove_if(texts.begin(), texts.end(), top), texts.end());
        }

        // The pause menu's heading, which flashes.
        bool pauseHeading(const Item &i)
        {
            return i.kind == Kind::Text && i.font == 0 && i.y < 30.0f && (i.text == "1P PAUSE" || i.text == "2P PAUSE");
        }

        // A lesson's message whose end isn't drawn yet: its first line can come whole, and the rest a letter at a time a few frames later
        // ("For you, I would recommend this"). One without a full stop waits a second, in case that is all of it. And its "~" is the Command List's.
        void holdUnfinished(std::vector<Item> &texts)
        {
            constexpr uint32_t kUnfinished = 60;
            static std::map<std::string, uint32_t> since;
            std::map<std::string, uint32_t> now;
            for (size_t k = texts.size(); g_lesson && k-- > 0;)
            {
                Item &i = texts[k];
                if (i.kind != Kind::Text || i.font != 0 || i.icon || i.text.empty() || number(i.text) || pauseHeading(i))
                    continue;
                for (size_t at; (at = i.text.find(" ~ ")) != std::string::npos;)
                    i.text.replace(at, 3, ", then ");
                if (ended(i.text))
                    continue;
                const auto was = since.find(i.text);
                const uint32_t first = now[i.text] = was != since.end() ? was->second : g_tick;
                if (g_tick - first < kUnfinished)
                    texts.erase(texts.begin() + static_cast<std::ptrdiff_t>(k));
            }
            since = std::move(now);
        }

        // The menu START opens over the character select: its heading, "BATTLE THEATER", or the "1P PAUSE" that flashes at the top. The
        // character's name is drawn under it and was taken for the title; "1P PAUSE" was said twice. Empty when it isn't open.
        // Opened while "1P PAUSE" was blinked off, it was "CLOSE" alone: whose it is, the game tells (USA; docs/GAME.md, "The pause menu's windows").
        std::string startMenu(std::vector<Item> &texts)
        {
            constexpr uint32_t kPaused = 0x4ED71C; // 1 while player 1's is open, and behind it player 2's
            static std::string pause;
            if (!choosing())
            {
                pause.clear();
                return {};
            }
            if (guest::usaDisc())
                pause = u32(kPaused) == 1 ? "1P PAUSE" : u32(kPaused + 4) == 1 ? "2P PAUSE" : "";
            std::string heading;
            bool open = false;
            for (size_t k = texts.size(); k-- > 0;)
            {
                const Item &i = texts[k];
                if (i.kind != Kind::Text)
                    continue;
                open = open || (i.font == 1 && i.text == "CLOSE");
                if (i.font == 1 && i.y < 60.0f && i.text == "BATTLE THEATER")
                    heading = i.text;
                if (pauseHeading(i))
                {
                    pause = i.text; // said as the heading, a few frames later
                    texts.erase(texts.begin() + static_cast<std::ptrdiff_t>(k));
                }
            }
            return !open ? std::string() : heading.empty() ? pause : heading;
        }

        // The character select's banner is said once, when it opens, not with each character while it is up.
        void dropBanner(std::vector<Item> &texts)
        {
            static bool shown = false;
            if (!g_select.on)
                shown = false;
            else if (!shown)
                shown = std::any_of(g_shown.items.begin(), g_shown.items.end(), [](const Item &i) { return i.text == kBanner; });
            if (shown && choosing())
                texts.erase(std::remove_if(texts.begin(), texts.end(), [](const Item &i) { return i.text == kBanner; }), texts.end());
        }

        Screen build(const std::vector<Item> &frame)
        {
            Screen s;
            std::vector<Item> texts, labels, items = deduped(frame);
            const competition::Page tables = takeTables(items);
            s.chronicle = takeChronicle(items);
            for (const Item &i : items)
                (i.kind == Kind::Label ? labels : texts).push_back(i);
            g_shop = shop::read(g_scene);
            keeperWhole(texts);
            g_lesson = fight::lesson(g_scene);
            dropNamedIcons(texts); // (before a text that is being typed is held back)
            holdTyping(texts);
            readStoryBoxes(texts, s);
            joinChoiceLines(texts);
            joinWrappedLines(texts);
            holdUnfinished(texts);
            joinTitleLetters(texts);
            takeHandicaps(s, texts);
            dropChosen(texts);
            dropFlying(texts);
            joinTitleLines(texts);
            for (const Item &l : paragraphs(labels))
                texts.push_back(l);
            dropRandom(texts);
            nameButtonRows(texts);
            joinIcons(texts);
            joinAmounts(texts);
            for (size_t i = texts.size(); i-- > 0;)
                if (texts[i].prompt)
                {
                    s.prompt = texts[i].text + (s.prompt.empty() ? "" : " " + s.prompt);
                    texts.erase(texts.begin() + static_cast<std::ptrdiff_t>(i));
                }
            if (std::string known; quicktime::read(known, settings::value(settings::QuickTimeHandicap))) // a little before they are drawn, and not those of a panel that closes
                s.prompt = known;
            keepFlashing(texts, g_scene == chronicles::kScene);
            tableItems(tables, texts);
            chronicleItems(s.chronicle, texts);
            readingOrder(texts);
            std::map<int, int> perFont;
            const bool paused = g_scene == kFightScene && guest::g_host.addr_fight_phase != 0 && guest::u32(guest::g_host.addr_fight_phase + guest::kPause) != 0;
            for (const Item &i : texts)
            {
                if (paused && (i.text == "FIGHT!!" || i.text == "FINAL BATTLE" || i.text.compare(0, 7, "BATTLE ") == 0) && i.font == 2)
                    continue; // still there behind the pause menu when START comes at once: "FIGHT!! CLOSE" for "1P PAUSE. CLOSE" (the user's log, 2026-12-28)
                if (choosing() && i.text == kBanner)
                    continue; // shown for a moment over the first character's name, which is the title
                // A panel that opens a list: its heading is what a character's name is on the others.
                const bool panel = choosing() && i.kind == Kind::Text && i.font == 1 && i.y < 110.0f && panelHeading(i.text); // (not the row of Battle Theater's START menu)
                if (choosing() && (panel || characterName(i)))
                    s.names[side(i)] = i.text;
                if (panel || (i.kind == Kind::Text && i.font == 2 && !number(i.text))) // not a number (the CONTINUE? countdown)
                    s.titles.push_back(i.text);
                // (Two players' "COSTUME 1" and "COSTUME 2" are no list: each character waited 0.5 s for its selected row.)
                else if (i.kind == Kind::Text && !black(i.rgba) && !(choosing() && i.y < 60.0f))
                    s.list = s.list || ++perFont[i.font] >= 2;
            }
            if (storyBox(texts)) // its lines are no menu: half a second was waited for a selected row
                s.list = false;
            if (!tables.title.empty())
                s.title = tables.title;
            else if (s.startMenu = startMenu(texts); !s.startMenu.empty())
            {
                s.title = s.startMenu;
                s.titles = {s.title};
                s.names[0].clear(), s.names[1].clear(); // (said again as it closes)
            }
            else if (!s.titles.empty())
                s.title = s.titles.front();
            else if (!choosing() && !onHandicap()) // no big title (Options): the heading at the top of the screen, as "Options" is there
            {
                // A flashing heading ("1P PAUSE") can be off when its menu is first drawn: the last one seen counts
                // for a little longer than its off time, so the menu is not read once without it and once with it.
                // Not a heading already announced: one that vanishes then is its screen being left (Sound Settings
                // back to Options), and the wait for the next heading in frameEnd is what is needed.
                static std::string lastHeading;
                static uint32_t headingTick = 0, headingScene = 0;
                if (g_scene != headingScene) // a fighter's name over the health bars, left alone as START skips "YOU WIN!!", was said as the next page's heading
                    headingScene = g_scene, lastHeading.clear();
                // Not a sentence: the Tutorial's speech bubble is at the top too ("Welcome!").
                // Not the first line of a longer text (Tales of Souls' introduction scrolls up to the top). Nothing in
                // a fight, whose timer is at the top: the names under the health bars are no heading (the pause menu's is).
                const bool fight = std::any_of(texts.begin(), texts.end(), [](const Item &i) {
                    return i.kind == Kind::Text && i.y < 60.0f && !black(i.rgba) && number(i.text);
                });
                // The timer blinks in a round's last ten seconds, 15 frames on and 15 off: what stood beside it is no heading then either.
                static std::map<std::string, uint32_t> besideTimer;
                if (g_scene != 8)
                    besideTimer.clear();
                else if (fight)
                    for (const Item &i : texts)
                        if (i.kind == Kind::Text && i.y < 60.0f)
                            besideTimer[i.text] = g_tick;
                const auto beside = [&](const std::string &text) {
                    const auto at = besideTimer.find(text);
                    return at != besideTimer.end() && g_tick - at->second <= 30;
                };
                const auto runsOn = [&](const Item &i) {
                    return std::any_of(texts.begin(), texts.end(), [&](const Item &o) {
                        return o.kind == i.kind && o.font == i.font && std::fabs(o.x - i.x) <= 12.0f && o.y - i.y >= 10.0f &&
                               o.y - i.y <= 60.0f && std::islower(static_cast<unsigned char>(o.text[0]));
                    });
                };
                for (const Item &i : texts)
                    if ((pauseHeading(i) || (!fight && !beside(i.text) && !((g_lesson || fight::tutorialMenus(g_scene)) && i.font == 0))) && !costumeLine(i) && i.kind == Kind::Text && !i.icon && i.y < 60.0f && i.text.size() <= 32 && !black(i.rgba) &&
                        !number(i.text) && !ended(i.text) && !runsOn(i) && !spokenLine(i)) // ("Am I not strong enough to beat" / "MEMORY?!", chronicle 9)
                    {
                        s.title = i.text;
                        break;
                    }
                // Not while text is being typed: the line gone is held back, not left (the Tutorial's bubble).
                if (!g_typing.empty())
                    lastHeading.clear();
                if (!s.title.empty())
                    lastHeading = s.title, headingTick = g_tick;
                else if (!lastHeading.empty() && lastHeading != g_shown.title && g_tick - headingTick <= 20)
                    s.title = lastHeading;
            }
            equipOwnWeapons(s.chronicle.heading, texts);
            if (g_scene == glossary::kScene)
                glossaryList(s, texts);
            dropBanner(texts);
            demoOnce(texts);
            noteColours(texts);
            s.focus = findFocus(texts, g_shown.keys);
            knownRow(s, texts);
            // Back from a lesson its list scrolls to its row before it listens to the pad: until then there is no row.
            if (!s.known && s.focus.empty() && fight::tutorialMenus(g_scene) &&
                std::count_if(texts.begin(), texts.end(), [](const Item &i) { return i.kind == Kind::Label && !i.hint; }) > 2)
                s.scrolling = true;
            s.focusValue = valueOf(texts, s.focus);
            // Free Training's panel has its totals in the yellow of a selected row, and nothing to select (over the pause menu the heading is another).
            if (g_scene == kFightScene && s.title == "ATTACK DATA")
                s.focus.clear(), s.focusValue.clear();
            // Chronicles' briefing: its units are drawn half a second before its heading, and a message comes over them with it.
            if (g_scene == chronicles::kScene && s.title.empty() &&
                std::any_of(texts.begin(), texts.end(), [](const Item &i) { return i.text.compare(0, 14, "SELECTED UNIT ") == 0; }))
                s.focus.clear(), s.focusValue.clear();
            if (s.focus == "NOW LOADING") // it pulses
                s.focus.clear(), s.focusValue.clear();
            if (s.focus.empty())
                s.focus = tables.focus; // (a dialog over the table has its own)
            if (g_scene == chronicles::kMenuScene || g_scene == chronicles::kScene)
                savedGames(s, texts);
            if (g_scene == competition::kScene)
                oneMenuRow(s.focus, texts);
            // The Shop (scene 37) draws what the player owns already dim: grey 202020, and selected a dark yellow that
            // blinks 004040, 333333, 404040. Buying it again says "Sorry, it's sold out!".
            shopStock(texts);
            soldOut(texts, s.focus, s.focusValue);
            if (g_scene == kShopScene)
            {
                shopItem(s, texts);
                if (!g_shop.known || g_shop.counter == shop::Counter::Weapons)
                    shopEffects(s, texts);
            }
            // EQUIP's pages with one row: no list to tell the selection in, and neither the row nor the page's name was said as such.
            if (s.focus.empty() && s.chronicle.heading.compare(0, 7, "SELECT ") == 0)
            {
                const Item *only = nullptr;
                int rows = 0;
                for (const Item &i : texts)
                    if (i.kind == Kind::Text && i.font == 1 && i.y > 90.0f && i.y < 290.0f)
                        only = &i, ++rows;
                if (rows == 1)
                    s.focus = only->text;
            }
            equipWeapon(s, texts);
            // A window's dim rows can't be chosen, and the selection on one doesn't blink: its help tells which it is ("ERASE" was
            // taken for the selection, the only row apart).
            if (s.chronicle.window)
            {
                const auto barred = [](const Item &i) { return i.kind == Kind::Text && i.font == 1 && (i.rgba & 0xFFFFFFu) == 0x202020u; };
                if (const Item *f = focusItem(texts, s.focus); f != nullptr && !s.known && barred(*f) && !pulsing(colourKey(*f)))
                    s.focus.clear(), s.focusValue.clear();
                if (s.focus.empty())
                    for (const auto &[help, row] : {std::pair<const char *, const char *>{"Character will be registered", "SORTIE SETTING"}, {"Delete character.", "ERASE"}})
                        for (const Item &i : texts)
                            if (i.text == row && barred(i) && std::any_of(texts.begin(), texts.end(), [&, h = std::string(help)](const Item &l) {
                                    return l.kind == Kind::Label && l.text.compare(0, h.size(), h) == 0;
                                }))
                                s.focus = row;
            }
            // Chronicles' briefing draws a unit already in the sortie dim, and a row of its menus that can't be chosen.
            if (const Item *f = focusItem(texts, s.focus); s.chronicle.briefing && f != nullptr && f->kind == Kind::Text && f->font == 1)
            {
                if (dim(*f))
                    s.focusValue = s.chronicle.window ? "unavailable" : "in the sortie";
                const std::string place = s.chronicle.window ? std::string() : chronicles::startingPlace(s.chronicle, s.focus);
                if (!place.empty())
                    s.focusValue = place;
            }
            if (s.title.size() > 7 && s.title.compare(s.title.size() - 7, 7, " RESULT") == 0 && s.title != "CHRONICLE RESULT") // (that one has a menu)
            {
                // A result screen is no menu: the record in yellow is not a selection, and every line is read.
                s.focus.clear(), s.focusValue.clear();
                s.list = false;
                battleResult(texts);
            }
            if (s.title == "MISSION SELECT")
                missionSelect(s, texts);
            else if (g_scene == missions::kScene) // the box's difficulty, drawn before the title and after it
                texts.erase(std::remove_if(texts.begin(), texts.end(), [](const Item &i) { return i.text == "EASY" || i.text == "NORMAL" || i.text == "HARD"; }), texts.end());
            if (g_select.on)
                weaponSelect(s, texts), bonusLists(s, texts);
            if (g_scene == kSelectScene && !choosing())
                stageSelect(s, texts);
            museumTexts(s, texts);
            // How many matches a side has won in a row, at its bottom corner (docs/GAME.md, "The small number in a fight"): said in words, winsInARow().
            // And in a chronicle's battle the levels over the health bars, just said on the page before.
            if (g_scene == kFightScene)
                texts.erase(std::remove_if(texts.begin(), texts.end(), [&s](const Item &i) {
                                const bool wins = i.kind == Kind::Text && i.font == 1 && number(i.text) && i.text.size() <= 4 && std::fabs(i.y - 409.0f) <= 4.0f &&
                                                  (std::fabs(i.x - 53.0f) <= 12.0f || std::fabs(i.x - 573.0f) <= 12.0f);
                                if (wins)
                                    s.wins[i.x < 320.0f ? 0 : 1] = std::atoi(i.text.c_str());
                                return wins || (i.text.size() <= 6 && i.text.compare(0, 3, "LV.") == 0);
                            }),
                            texts.end());
            s.items = texts;
            for (const Item &i : texts)
                s.keys.insert(key(i));
            return s;
        }

        // ---- what is said

        constexpr int kStableFrames = 3; // a screen counts once it has been drawn the same this many frames

        std::string g_candidate;  // the keys of the frames that agree, as one string
        int g_agree = 0;
        void lookAgain() { g_candidate.clear(), g_agree = 0; } // this frame counts for nothing
        std::string signature(const Screen &s)
        {
            std::string out = s.focus + "|" + s.focusValue + "|";
            if (s.shopAt >= 0) // (rows of the Shop with the same words and price: another row all the same)
                out += std::to_string(s.shopAt) + "|";
            if (besideList(s)) // (one player has come to the row that the other is on)
                out += s.rows[0] + "|" + s.rows[1] + "|";
            for (const auto &k : s.keys)
                out += k + "\x1F";
            return out;
        }

        std::map<std::string, uint32_t> g_said; // text -> the frame it was last said (blinking text)
        constexpr uint32_t kRepeatFrames = 600;

        bool saidLately(const std::string &text)
        {
            auto it = g_said.find(text);
            return it != g_said.end() && g_frame - it->second < kRepeatFrames;
        }

        bool movedOn(const Screen &now, const Screen &before); // (below)
        std::string g_lastFirst, g_lastRest; // the last focus line and the last other text said
        uint32_t g_turned = 0;               // when L1, R1, L2 or R2 was last pressed
        uint32_t g_moved = 0;                // the D-pad

        uint32_t g_closed = 0;   // when our settings menu last closed
        bool g_soft = false;     // since then the player has pressed nothing

        uint32_t g_spoke = 0;    // when speak() last said something
        uint32_t g_pressed = 0;  // when a button was last pressed, by either player

        uint32_t g_promptTick = 0; // when a quick-time prompt was last on the screen, or about to be
        bool g_prompted = false;   // one has been
        bool g_cardChecked = false; // the memory card check is over: our keys are due
        uint32_t g_warnTick = 0;   // when the last warning of Chronicles' map was said, 0 for none
        bool urgent() { return (g_prompted && g_tick - g_promptTick < 60) || (g_warnTick != 0 && g_tick - g_warnTick < 90); } // nothing cuts it off

        std::map<std::string, uint32_t> g_shouted; // the announcer's words said by shouts(), and when

        // Everything the screen says goes through here, but for the prompts, which nothing cuts off. Nothing while our menu is open: what is still
        // there is read when it closes, behind "Settings closed".
        // why: the rule that says it, for the log.
        void speak(const std::string &text, bool interrupt, const std::string &why)
        {
            if (keys::menuOpen())
                return;
            speech::say(text, interrupt && !(g_soft && g_tick - g_closed < 90) && !urgent() && g_scene != kNamcoScene, why); // (behind our keys)
            g_spoke = g_tick;
        }

        // The lines of the focus's list, by y: the rows of its font in its column (menus at one left edge, gaps and
        // all), and the rows evenly spaced above and below it whatever their x (Mode Select's rows step 30 pixels down
        // and to the right; the Shop's menu 20 down). Whatever is on those lines is the list (a setting's value, a
        // weapon's price). Not the text further off: the Shop's keeper below the menu, "Special Effects" 29 pixels
        // under rows 20 apart.
        std::vector<float> listRows(const std::vector<Item> &items, const Item &f)
        {
            std::vector<float> ys;
            if (f.kind != Kind::Text)
                return ys;
            for (const Item &i : items)
                if (i.kind == Kind::Text && i.font == f.font && !black(i.rgba) &&
                    std::none_of(ys.begin(), ys.end(), [&](float y) { return std::fabs(y - i.y) <= 4.0f; }))
                    ys.push_back(i.y);
            std::sort(ys.begin(), ys.end());
            const auto at = std::find_if(ys.begin(), ys.end(), [&](float y) { return std::fabs(y - f.y) <= 4.0f; });
            if (at == ys.end())
                return {f.y};
            const size_t k = static_cast<size_t>(at - ys.begin());
            // The rows with one step: from the focus up and down, over a line that isn't a step away.
            auto spaced = [&](float step) {
                std::vector<float> found{f.y};
                float last = ys[k];
                for (size_t n = k + 1; n < ys.size(); ++n)
                    if (std::fabs(ys[n] - last - step) <= 3.0f)
                        found.push_back(last = ys[n]);
                last = ys[k];
                for (size_t n = k; n-- > 0;)
                    if (std::fabs(last - ys[n] - step) <= 3.0f)
                        found.push_back(last = ys[n]);
                return found;
            };
            // The step: to the nearest line above or below, 12 to 40 pixels, whichever makes more rows, else the smaller. (On
            // Chronicles' map the name of who is speaking can be between the pause menu's first rows.)
            const float down = k + 1 < ys.size() ? ys[k + 1] - ys[k] : 0.0f, up = k > 0 ? ys[k] - ys[k - 1] : 0.0f;
            std::vector<float> rows{f.y};
            for (float step : {std::min(down, up), std::max(down, up)})
                if (step >= 12.0f && step <= 40.0f)
                    if (std::vector<float> found = spaced(step); found.size() > rows.size())
                        rows = std::move(found);
            for (const Item &i : items)
                if (i.kind == Kind::Text && i.font == f.font && std::fabs(i.x - f.x) <= 8.0f)
                    rows.push_back(i.y);
            return rows;
        }

        // A player has come to their weapons.
        bool weaponsOpened(const Screen &now, const Screen &before)
        {
            return (!now.weapons[0].empty() && before.weapons[0].empty()) || (!now.weapons[1].empty() && before.weapons[1].empty());
        }

        void announce(const Screen &now, const Screen &before)
        {
            // A banner that comes a line at a time ("PREPARE TO" / "DEFEND" / "YOURSELF!!"): only the line added, after
            // what is being said.
            const bool grown = !before.title.empty() && now.title.size() > before.title.size() &&
                               now.title.compare(0, before.title.size() + 1, before.title + " ") == 0;
            // "FIGHT!!" comes while "VERSUS" is still fading: read with the rest then, not again as the title.
            auto lately = g_said.find(now.title);
            const auto shouted = g_shouted.find(now.title);
            const bool readAlready = now.focus.empty() && ((lately != g_said.end() && g_frame - lately->second <= 90) ||
                                                           (shouted != g_shouted.end() && g_frame - shouted->second <= 150));
            // Out of such a list, back on its panel: one heading for both.
            const bool back = choosing() && now.title == before.title && panelHeading(now.title) && now.focus.empty() && !before.focus.empty();
            // The character select: a name is news when it is another on its player's side, whatever the other's is. (One player has
            // chosen, or gone back; the other is on the same character; one has no name for a moment, and the title is the other's.)
            const bool named = !now.title.empty() && (now.title == now.names[0] || now.title == now.names[1]);
            const bool newName = named && ((now.names[0] == now.title && before.names[0] != now.title) ||
                                          (now.names[1] == now.title && before.names[1] != now.title));
            if ((now.title != before.title && !grown) || back || newName)
                g_said.clear(); // a new screen: everything may be said again
            if (now.weapon && now.focus != before.focus)
                g_said.clear(); // another weapon: its effects, though another had the same
            // Another item selected: text that has left the screen may be said again when it comes back. The Shop types
            // each weapon's description afresh, "The discipline of this weapon is" / "Soul of Taki.", and the first line,
            // the same for every weapon, was said only for the first.
            if (now.focus != before.focus && !now.focus.empty())
                for (auto it = g_said.begin(); it != g_said.end();)
                    it = std::any_of(now.items.begin(), now.items.end(), [&](const Item &i) { return i.text == it->first; })
                             ? std::next(it)
                             : g_said.erase(it);
            for (const auto &[word, when] : g_shouted)
                if (g_frame - when <= 150)
                    g_said[word] = when;
            bool newTitle = now.title != before.title && !now.title.empty();
            if (readAlready)
                newTitle = false;
            if (named)
                newTitle = newName || back;
            if (newName)
                g_lastFirst.clear(); // not the same words again: the other player's
            bool newFocus = (now.focus != before.focus || movedOn(now, before)) && !now.focus.empty();
            if (movedOn(now, before))
                g_lastFirst.clear();
            const bool inBonusList = listMoved(now, before);
            // A weapon likewise: not the other player's, when one has gone back to the characters.
            if (now.weapon)
            {
                newFocus = (now.weapons[0] == now.focus && before.weapons[0] != now.focus) ||
                           (now.weapons[1] == now.focus && before.weapons[1] != now.focus);
                if (now.title == kWeaponBanner)
                    newTitle = weaponsOpened(now, before);
                if (newFocus)
                    g_lastFirst.clear();
            }
            if (inBonusList)
                newFocus = true, g_lastFirst.clear();
            // Sale Status First: "Sold out. Defender: 11200", the status ahead of all else on the line.
            std::string status, shownValue = now.focusValue;
            if (g_scene == kShopScene && settings::on(settings::SaleStatusFirst))
                status = takeStatus(shownValue);
            const std::string focusLine = now.focus + (shownValue.empty() ? "" : ": " + shownValue);
            // The focus is a menu item of the text renderer, or one of a dialog's choices (labels stacked, or text side
            // by side). A dialog that has just opened says its question before the choice ("Return to the Title
            // Screen." / "No"), even when the menu's help said the same words a moment ago.
            const Item *f = focusItem(now.items, now.focus);
            std::vector<const Item *> otherChoices;
            if (f != nullptr && !now.weapon)
                otherChoices = f->kind == Kind::Label ? choices(now.items, *f) : choiceRow(now.items, *f);
            // "YES" over "NO" in a menu's font, the question above them: leaving the character select.
            if (f != nullptr && f->kind == Kind::Text && otherChoices.empty() && (f->text == "YES" || f->text == "NO"))
                for (const Item &i : now.items)
                    if (i.kind == Kind::Text && i.font == f->font && i.text == (f->text == "YES" ? "NO" : "YES") && std::fabs(i.x - f->x) <= 16.0f &&
                        std::fabs(i.y - f->y) <= 30.0f)
                        otherChoices.push_back(&i);
            // A story's branch: all its choices are read when it appears, then the one selected. No numbers: the screen has none.
            std::string branch;
            if (f != nullptr && otherChoices.empty() && now.title != "Unit Menu" && g_scene != kShopScene) // (Chronicles' map: a stronghold's units; its Shop's menu has four rows)
            {
                const std::vector<const Item *> all = branchChoices(now.items, *f);
                bool opened = false;
                for (size_t n = 0; n < all.size(); ++n)
                {
                    if (all[n] != f)
                        otherChoices.push_back(all[n]);
                    opened = opened || !before.keys.count(key(*all[n]));
                    branch += all[n]->text;
                    if (!all[n]->text.empty() && !ended(all[n]->text))
                        branch += "."; // a pause before the next
                    branch += " ";
                }
                if (!opened)
                    branch.clear();
                else if (!branch.empty())
                    branch += "Selected:";
            }
            const bool dialog = f != nullptr && !otherChoices.empty();
            std::string question;
            // (The Tutorial's menus look like one: the trainer's words about the lesson come behind its name.)
            const bool lessons = fight::tutorialMenus(g_scene) && f != nullptr && f->text != "Yes" && f->text != "No";
            if (dialog && !lessons && (newFocus || newTitle))
                for (const Item &i : now.items)
                    if (i.kind == Kind::Text && i.y < f->y && !before.keys.count(key(i)) && i.text != now.title &&
                        !black(i.rgba) && std::find(otherChoices.begin(), otherChoices.end(), &i) == otherChoices.end())
                    {
                        question += (question.empty() ? "" : " ") + i.text;
                        g_said[i.text] = g_frame;
                    }
            // The Armor Shop's tabs: men's and women's lists can begin with the same name ("Pirate's Bandana").
            const bool shopRow = now.shopItem >= 0 && !now.focus.empty() && now.focus != "Yes" && now.focus != "No";
            static std::string shopTab;
            const bool newTab = shopRow && !now.shopTab.empty() && now.shopTab != shopTab;
            if (now.shopTab.empty())
                shopTab.clear();
            else if (newTab)
                shopTab = now.shopTab, newFocus = true, g_lastFirst.clear();
            // The Items Shop's keeper says what the thing selected is, the same words for twenty-five of them.
            // The Weapons Shop's names the discipline a weapon is for, the last one's too at times: it changes with the cursor, in the same
            // frame. Not what else the keeper says, nor back from the question on the same weapon.
            const bool itemWords = shopRow && newFocus && (g_shop.counter == shop::Counter::Items ||
                                                           (g_shop.counter == shop::Counter::Weapons && now.shopItem != before.shopItem &&
                                                            g_shop.keeper.compare(0, 14, "The discipline") == 0));
            std::string first, why; // why: what first is made of, for the log
            const auto because = [&](const char *part) { why += (why.empty() ? "" : " + ") + std::string(part); };
            if (newTitle)
            {
                because("heading");
                first = grown ? now.title.substr(before.title.size() + 1) : now.title;
                // (Not between the lines of a banner that come one after the other: "PREPARE TO DEFEND", then "YOURSELF!!".)
                if (!ended(first, ".!?:") && now.title.compare(0, 11, "PREPARE TO ") != 0)
                    first += ".";
            }
            // The heading of a window of Chronicles' briefing, with the first row selected in it: "Unit Menu. EQUIP".
            static std::string heading;
            static uint32_t arrivals = 0;
            if (arrivals != g_arrivals)
                arrivals = g_arrivals, heading.clear();
            if (now.chronicle.heading.empty())
                heading.clear();
            else if (now.chronicle.heading != heading && !now.focus.empty())
            {
                heading = now.chronicle.heading;
                first += (first.empty() ? "" : " ") + heading + ".";
                because("window's heading");
            }
            if (newTab)
                first += (first.empty() ? "" : " ") + now.shopTab + ".", because("shop's tab");
            if (!question.empty())
                first += (first.empty() ? "" : " ") + question, because("dialog's question");
            if (!branch.empty())
                first += (first.empty() ? "" : " ") + branch, because("choices");
            // (A heading that fades in after the rows: its focus again. Not behind a character: the focus is the other player's.)
            // START's menu has closed over one player's weapon and the other's character: "Kafziel 1P. TIRA. COSTUME 2", or the weapon passed for Tira's.
            if (newTitle && named && now.weapon && newFocus && !before.startMenu.empty())
                first = focusLine + ". " + first, because("selected row");
            else if ((newFocus || (newTitle && !named && !now.weapon) || !branch.empty()) && !now.focus.empty())
                first += (first.empty() ? "" : " ") + focusLine, because(dialog ? "selected choice" : "selected row");
            else if (!now.focus.empty() && now.focusValue != before.focusValue && !now.focusValue.empty())
                first = shownValue, why = "changed value"; // Left/Right changed the setting
            if (!status.empty() && !first.empty()) // (a changed value too: the whole line, the name behind the status)
                first = status + " " + (why == "changed value" ? focusLine : first);
            // New text: not seen in the last stable screen, not the title, not a menu item of the focus's list (only the
            // selected item of a list is read), not a dialog's other choices or its question, not a button hint.
            std::string rest;
            std::vector<std::string> saying;
            // The focus's list (listRows): other text of its font is read. The Shop draws its keeper's words, "Gold"
            // and the memory card's messages in its menu's font.
            const std::vector<float> rows = f != nullptr && !dialog ? listRows(now.items, *f) : std::vector<float>{};
            const auto onRow = [&](const Item &i) {
                return std::any_of(rows.begin(), rows.end(), [&](float y) { return std::fabs(i.y - y) <= 4.0f; });
            };
            // The colours of the list's values when they are not the grey of the rows' names (settings are green): an
            // item of the font in one of them is a value even off the rows. Controller Settings draws its values a few
            // frames before the rows' names, and "A+B+K A+B" was read. (Not the Shop's: its prices have the
            // grey of its keeper's words.)
            std::set<uint32_t> valueColours;
            if (!rows.empty() && g_scene != kShopScene)
            {
                std::map<uint32_t, int> names;
                for (const Item &i : now.items)
                    if (&i != f && i.kind == Kind::Text && i.font == f->font && std::fabs(i.x - f->x) <= 8.0f &&
                        !pulsing(colourKey(i)))
                        ++names[i.rgba & 0xFFFFFFu];
                uint32_t grey = ~0u;
                int most = 0;
                for (const auto &[c, n] : names)
                    if (n > most)
                        grey = c, most = n;
                for (const Item &i : now.items)
                    if (i.kind == Kind::Text && i.font == f->font && std::fabs(i.x - f->x) > 8.0f && onRow(i) &&
                        (i.rgba & 0xFFFFFFu) != grey)
                        valueColours.insert(i.rgba & 0xFFFFFFu);
            }
            const auto inList = [&](const Item &i) {
                // Chronicles' Briefing Menu opens over the list of units, whose rows are between its own, 36 apart and not in one column.
                if (now.chronicle.briefing && now.chronicle.window && f != nullptr && i.kind == Kind::Text && i.font == 1 && f->font == 1 &&
                    std::fabs(i.x - f->x) <= 24.0f)
                    return true;
                return i.kind == Kind::Text && f != nullptr && i.font == f->font &&
                       (onRow(i) || valueColours.count(i.rgba & 0xFFFFFFu));
            };
            // Free Training's damage, "28 (154%)": back from 0, it is another hit, though it did the same as the last.
            bool hit = false;
            const auto damage = [&](const Item &i) {
                return g_scene == kFightScene && now.title == "ATTACK DATA" && i.text.size() > 2 && i.text[0] != '0' &&
                       i.text.compare(i.text.size() - 2, 2, "%)") == 0;
            };
            // The panel's numbers: DAMAGE, and COMBO and TOTAL, each with the running count and, right of it, the one before (docs/GAME.md).
            const auto counted = [&](const Item &i) {
                return g_scene == kFightScene && now.title == "ATTACK DATA" && i.x > 130.0f && i.x < 230.0f && i.y > 45.0f && i.y < 90.0f &&
                       !i.text.empty() && std::isdigit(static_cast<unsigned char>(i.text[0]));
            };
            // A hit with its labels, "Damage 28 (154%), combo 28, total 46": the running counts, or the finished ones once those are back at 0.
            const auto hitWords = [&](const Item &hitItem) {
                const auto beside = [&](const char *label) {
                    const Item *row = nullptr, *best = nullptr;
                    for (const Item &i : now.items)
                        if (i.text == label)
                            row = &i;
                    for (const Item &i : now.items)
                        if (row != nullptr && counted(i) && std::fabs(i.y - row->y) <= 4.0f && i.text != "0" && (best == nullptr || i.x < best->x))
                            best = &i;
                    return best != nullptr ? best->text : std::string();
                };
                std::string out = "Damage " + hitItem.text;
                if (const size_t usual = out.find(" (100%)"); usual != std::string::npos)
                    out.resize(usual);
                for (const auto &[label, word] : {std::pair<const char *, const char *>{"COMBO", ", combo "}, {"TOTAL", ", total "}})
                    if (const std::string n = beside(label); !n.empty())
                        out += word + n;
                return out + ".";
            };
            const bool panelHit = std::any_of(now.items.begin(), now.items.end(), damage);
            // The next fighter's page is read whole, though the one before had the same job or level (chronicle 11: two knights with a lance).
            const std::string fighter = fighterPage(now);
            const bool nextFighter = !fighter.empty() && fighter != fighterPage(before);
            // Who speaks in Chronicles' box at the top has the name under the words: first all the same, when both come at once ("...pass... AEGE").
            std::vector<const Item *> order;
            for (const Item &i : now.items)
                order.push_back(&i);
            std::stable_partition(order.begin(), order.end(), [](const Item *i) { return speaker(*i); });
            // The character select: a costume is said with every character, though the one before had the same. newCharacter: whose cursor
            // has come to another, by the name over the panels or the row in the list of bonus characters.
            bool newCharacter[2] = {false, false};
            const auto otherRow = [&](const Item &i) { return i.kind == Kind::Text && i.font == 1 && side(i) == 1 && i.y > 110.0f && i.text == now.rows[1]; }; // player 2's, in that list
            if (choosing())
            {
                const auto listed = [&](size_t k) { return !now.rows[k].empty() && now.rows[k] == now.focus; };
                const size_t mover = !listed(0) || (listed(1) && now.rows[0] == before.rows[0]) ? 1 : 0; // (both can be on the same row of their lists)
                for (size_t k = 0; k < 2; ++k)
                    newCharacter[k] = (!now.names[k].empty() && now.names[k] != before.names[k]) || (newFocus && listed(k) && k == mover) ||
                                      (!now.rows[k].empty() && besideList(now) && !before.startMenu.empty()); // (START's menu has closed over them)
                // Two players as versus opens: player 1's costume (the title is their name), then player 2's name and costume.
                const auto place = [&](const Item *i) { return costumeLine(*i) ? (side(*i) == 0 ? 0 : 2) : characterName(*i) || otherRow(*i) ? 1 : 3; };
                std::stable_sort(order.begin(), order.end(), [&](const Item *a, const Item *b) { return place(a) < place(b); });
            }
            for (const Item *each : order)
            {
                const Item &i = *each;
                const bool again = itemWords && keeperLine(i);
                // Both fighters the same character: the title is player 1's, and the other is said too.
                const bool twin = g_scene == kFightScene && i.text == now.title && versusName(i) && i.x >= 320.0f &&
                                  std::any_of(now.items.begin(), now.items.end(), [&](const Item &o) { return o.text == i.text && versusName(o) && o.x < 320.0f; });
                const bool elsewhere = narrated(i) && std::none_of(before.items.begin(), before.items.end(), [&](const Item &o) { return o.text == i.text && std::fabs(o.y - i.y) <= 2.0f; });
                const bool ofFighter = nextFighter && fighterLine(i);
                const bool costume = costumeLine(i) && newCharacter[side(i)];
                // Player 2's name behind player 1's costume, as START's menu closes too: both were drawn under it.
                const bool second = ((characterName(i) && side(i) == 1) || otherRow(i)) && newCharacter[0] && newCharacter[1];
                if ((before.keys.count(key(i)) && !again && !elsewhere && !ofFighter && !costume && !second) || (i.text == now.title && !twin && !second) || (i.text == now.focus && !second))
                    continue;
                if (now.weapon && i.text == kWeaponBanner)
                    continue; // the title as it opens, or nothing
                if (besideList(now) && i.kind == Kind::Text && i.font == 1 && i.y > 110.0f && i.y < 240.0f && !now.rows[side(i)].empty() && i.text != now.rows[side(i)])
                    continue; // the other rows of a list of bonus characters, when the focus is the other player's weapon
                if (inList(i) && !second)
                    continue; // the focus's list: only the selected item is read
                if (std::find(otherChoices.begin(), otherChoices.end(), &i) != otherChoices.end())
                    continue; // the dialog's other choices
                // (A dialog's question said with the choice is marked said; text above a choice that comes later, the
                // Tutorial trainer's words about the lesson selected, is read.)
                if (i.hint)
                    continue; // the button bar ("Confirm", "Back")
                if (black(i.rgba))
                    continue; // a shadow left over
                if (counted(i) && !damage(i) && (panelHit || before.title == now.title))
                    continue; // said with the hit; and going back to 0 is no news
                if (panelHit && i.font == 2 && i.x > 400.0f && number(i.text))
                    continue; // the same number again, large on the right in a combo
                // A heading that its message repeats ("Create the main character of this story.", Chronicles' New Game).
                if (i.kind == Kind::Text && i.text.size() > 20 && i.text.back() == '.' &&
                    std::any_of(now.items.begin(), now.items.end(), [&](const Item &o) {
                        return o.kind == Kind::Text && o.y > i.y && o.text.size() > i.text.size() + 1 &&
                               o.text.compare(0, i.text.size() + 1, i.text + " ") == 0;
                    }))
                    continue;
                if (number(i.text) && std::any_of(before.items.begin(), before.items.end(), [&](const Item &o) {
                        return o.font == i.font && number(o.text) && i.text.size() < 9 && o.text.size() < 9 &&
                               std::abs(std::stol(o.text) - std::stol(i.text)) == 1 && std::fabs(o.x - i.x) <= 8.0f &&
                               std::fabs(o.y - i.y) <= 4.0f && (!red(i.rgba) || red(o.rgba));
                    }))
                    continue; // a counter ticking by one (the lesson timer): said when it appears and as it turns red (5), not at each tick
                              // (the attack data's damage, 0 then 14, is read)
                if (i.y < 60.0f && number(i.text) && std::any_of(before.items.begin(), before.items.end(), [&](const Item &o) {
                        return number(o.text) && std::fabs(o.x - i.x) <= 16.0f && std::fabs(o.y - i.y) <= 4.0f;
                    }))
                    continue; // the fight's timer, whose ticks can be missed while the screen is not steady
                // A changed line under one that runs on into it and stayed (the Shop's "The discipline of this weapon
                // is" / "Soul of Taki.", whose second line alone changes with the page): read with it, as one sentence.
                // Words, not numbers: the attack data's "16" over "14" are two counts.
                const auto words = [](const std::string &t) {
                    return std::any_of(t.begin(), t.end(), [](char c) { return std::isalpha(static_cast<unsigned char>(c)); });
                };
                std::string text = damage(i) ? hitWords(i) : i.text;
                for (const Item &a : now.items)
                    if (!ofFighter && words(i.text) && words(a.text) && a.text.find(' ') != std::string::npos && a.kind == Kind::Text && i.kind == Kind::Text && a.font == i.font && !black(a.rgba) &&
                        (a.rgba & 0xFFFFFFu) == (i.rgba & 0xFFFFFFu) && std::fabs(a.x - i.x) <= 4.0f && i.y - a.y >= 15.0f &&
                        i.y - a.y <= 25.0f && !a.text.empty() && !ended(a.text, ".!?:") &&
                        before.keys.count(key(a)) && !inList(a) && a.text != now.focus && a.text != now.title)
                    {
                        text = a.text + " " + i.text;
                        break;
                    }
                if (saidLately(text) && !again && !ofFighter && !costume && !second && !damage(i) && !speaker(i) && !silence(i) && !narrated(i) && !(now.weapon && panelText(i)))
                    continue; // (only what was said before this screen: a message may have a line twice)
                hit = hit || damage(i);
                saying.push_back(text);
                const bool apart = choosing() && (costumeLine(i) || characterName(i) || second) && !rest.empty() && !ended(rest, ".!?:"); // "COSTUME 1. TIRA. COSTUME 2"
                rest += (rest.empty() ? "" : apart ? ". " : " ") + text;
            }
            for (const std::string &t : saying)
            {
                g_said[t] = g_frame;
                if (fight::demonstration(g_scene))
                    g_demoSaid.insert(t);
            }
            // The same words twice in a row are never news: a screen that flickers between two states while the
            // player idles must not repeat itself. Anything said in between (a move, a changed value) lets them through.
            if (!first.empty() && first == g_lastFirst)
                first.clear();
            if (!rest.empty() && rest == g_lastRest && first.empty() && !hit && !nextFighter) // (the page of a fighter: a save state loaded before it)
                rest.clear();
            if (!first.empty())
            {
                speak(first, !grown, why);
                g_lastFirst = first;
            }
            if (!rest.empty())
            {
                // Behind the title or focus, cut by the next focus move; at once for a page the player has just turned to.
                // (The Shop's tabs turn with L1 and R1 too: the name is said first, and this is about it.)
                speak(rest, first.empty() && !shopRow && g_turned != 0 && g_tick - g_turned < 40, "new text");
                g_lastRest = rest;
                if (first.empty())
                    g_lastFirst.clear(); // a message in between ("Saving..."): the menu's line is news again after it
            }
        }

        // ---- the player's log (always on): enough to see afterwards why something was or was not said

        // The screen as the DLL saw it: title, focus, value, then every item as "text" with its font (L for a label),
        // place, colour (the game's rgba: red in the low byte) and * when it blinks.
        std::string describe(const Screen &s)
        {
            std::string out = "title[" + s.title + "] focus[" + s.focus + "] value[" + s.focusValue + "] |";
            char buf[64];
            for (const Item &i : s.items)
            {
                std::snprintf(buf, sizeof buf, " %s%d@%ld,%ld #%06X%s", i.kind == Kind::Label ? "L" : "f", i.font,
                              std::lround(i.x), std::lround(i.y), i.rgba & 0xFFFFFFu, pulsing(colourKey(i)) ? "*" : "");
                out += " \"" + i.text + "\"" + buf + (i.hint ? " hint" : "") + ";";
            }
            return out;
        }

        // A screen whose items stayed the same for 2 seconds and was never said (its focus flipping between two items,
        // say, or a fade that never ends) is written once, with the foci it had: the silent screens players report.
        void noteUnsaid(const Screen &now)
        {
            static std::string lastKeys;
            static int sameFor = 0;
            static std::set<std::string> foci;
            static bool noted = false;
            std::string keys;
            for (const auto &k : now.keys)
                keys += k + "\x1F";
            if (keys != lastKeys)
            {
                lastKeys = keys;
                sameFor = 0;
                foci.clear();
                noted = false;
            }
            foci.insert(now.focus);
            if (noted || ++sameFor < 120 || now.items.empty() || now.keys == g_shown.keys)
                return;
            noted = true;
            std::string all;
            for (const std::string &f : foci)
                all += "[" + f + "]";
            log::line("unsaid for 2 s (frame %u, scene %s, changing %d, fading %d, foci %s): %s", g_frame, where::scene(g_scene).c_str(), g_changing,
                      g_fading ? 1 : 0, all.c_str(), describe(now).c_str());
        }

        // A controller's buttons (USA), each time they change: what the player held, by name ("pad Cross", "pad none"; "pad 2
        // Cross" for player 2). The bits were found by pressing each button (GAME.md).
        void notePad(int player)
        {
            static uint32_t lasts[2] = {0, 0};
            uint32_t &last = lasts[player];
            static const struct
            {
                uint32_t bit;
                const char *name;
            } kButtons[] = {{0x2000, "Up"},     {0x1000, "Down"},   {0x0800, "Left"},  {0x0400, "Right"},
                            {0x0040, "Cross"},  {0x0020, "Circle"}, {0x0100, "Triangle"}, {0x0200, "Square"},
                            {0x0004, "L1"},     {0x0080, "R1"},     {0x0002, "L2"},    {0x0010, "R2"},
                            {0x8000, "START"},  {0x4000, "SELECT"}};
            if (!guest::usaDisc())
                return;
            const uint32_t now = guest::held(player);
            if (now == last)
                return;
            if ((now & ~last & 0x3C00u) != 0)
                g_moved = g_tick;
            // L1, R1, L2 or R2 turns a page or changes a costume: what it goes back to is said again, though it was said a moment
            // ago, but for what is still on the screen.
            if ((now & ~last & 0x0096u) != 0)
            {
                g_turned = g_tick;
                g_lastRest.clear();
                for (auto it = g_said.begin(); it != g_said.end();)
                    it = std::any_of(g_shown.items.begin(), g_shown.items.end(), [&](const Item &i) { return i.text == it->first; })
                             ? std::next(it)
                             : g_said.erase(it);
            }
            last = now;
            std::string names;
            uint32_t rest = now;
            for (const auto &b : kButtons)
                if (now & b.bit)
                    names += (names.empty() ? "" : "+") + std::string(b.name), rest &= ~b.bit;
            if (rest != 0)
            {
                char hex[16];
                std::snprintf(hex, sizeof hex, "%s%04X", names.empty() ? "" : "+", rest);
                names += hex;
            }
            log::line("pad %s%s (frame %u)", player == 0 ? "" : "2 ", names.empty() ? "none" : names.c_str(), g_frame);
        }

        // Mode Select and the menus under it: what is selected is known while the screen still fades. A move fades the help in
        // for 20 frames, and a menu that opens fades out the one before it for 30 more; waiting for them made every move 0.4 s
        // late. True for a row of the menu already on the screen, and for a new menu that has its title and its selected row.
        bool menuKnown(const Screen &now)
        {
            if (g_scene != kMenuScene || !now.list)
                return false;
            // (Not the title: "Single Player Modes" is also the row that opens it.)
            const auto f = std::find_if(now.items.begin(), now.items.end(), [&](const Item &i) {
                return i.kind == Kind::Text && i.font != 2 && i.text == now.focus;
            });
            if (f == now.items.end())
                return false;
            const bool here = g_shown.keys.count(key(*f)) != 0;
            if (here)
                return now.title == g_shown.title && now.focus != g_shown.focus;
            return std::any_of(now.titles.begin(), now.titles.end(), [](const std::string &t) {
                return std::find(g_shown.titles.begin(), g_shown.titles.end(), t) == g_shown.titles.end();
            });
        }

        // Another row though its words are the same: "NO DATA" under "NO DATA" in Chronicles' briefing.
        // In the Shop by the list's own row: "Custom Character +1" under "Custom Character +1" is the same item, too.
        bool movedOn(const Screen &now, const Screen &before)
        {
            return (now.place >= 0 && before.place >= 0 && now.place != before.place) ||
                   (now.shopAt >= 0 && before.shopAt >= 0 && now.shopAt != before.shopAt);
        }

        std::string focusKey()
        {
            const Item *f = focusItem(g_shown.items, g_shown.focus);
            return f != nullptr ? key(*f) : std::string();
        }

        // ---- what is selected, and our words for it (looks.h, creator.h, effects.h)

        // What a player's cursor is on at the character select. A player who has chosen keeps what they chose.
        struct Selected
        {
            enum Kind
            {
                Nothing,
                Character,
                Created, // in the list of a memory card
                Weapon
            } kind = Nothing;
            std::string name, costume; // a created character's name is its row: "2: ANBU"
            std::string effects;       // a weapon's
            uint32_t character = 0;    // who holds the weapon
            int card = 0;
            bool ready = false; // all of it is on the screen, and loaded
            bool said = false;  // and its name has been said
        };
        Selected g_selected[2];
        bool g_versus = false; // both players choose at once, each with their own cursor

        void readSelected(const Screen &now)
        {
            if (g_scene != kSelectScene)
                g_versus = false;
            const auto shown = [](const Item &i) { return g_shown.keys.count(key(i)) != 0; };
            if (g_select.on && g_select.player[0].choosing && g_select.player[1].choosing)
                g_versus = true;
            for (size_t k = 0; k < 2; ++k)
            {
                const select::Player &p = g_select.player[k];
                Selected &s = g_selected[k];
                if (g_select.on && (p.done || p.handicap))
                    continue;
                s = {};
                if (!g_select.on || !p.choosing || p.emptySlot)
                    continue;
                if (p.weapon >= 0)
                {
                    s.kind = Selected::Weapon;
                    s.effects = p.effects;
                    s.character = p.character;
                    for (const Item &i : now.items)
                        if (i.kind == Kind::Label && !i.hint && side(i) == k && std::fabs(i.y - 242.0f) <= 4.0f)
                        {
                            s.name = i.text;
                            s.ready = p.loaded && now.weapon;
                            // (The title too: a created character's discipline, just chosen, can have its weapon's name.)
                            s.said = s.ready && now.title == g_shown.title && now.weapons[k] == g_shown.weapons[k];
                            break;
                        }
                    continue;
                }
                // A created character, in the list of a memory card: described from what it wears.
                if (p.slot == select::kCardSlot[0] || p.slot == select::kCardSlot[1])
                {
                    if (now.focus.empty() || !std::isdigit(static_cast<unsigned char>(now.focus[0])))
                        continue;
                    s.kind = Selected::Created;
                    s.name = now.focus + ": " + now.focusValue;
                    s.card = p.slot == select::kCardSlot[1] ? 1 : 0;
                    s.ready = true;
                    s.said = now.focus == g_shown.focus;
                    continue;
                }
                // The name is the title over the panels, or the one selected in the list of bonus characters.
                const Item *name = nullptr, *costume = nullptr;
                for (const Item &i : now.items)
                {
                    if (i.kind != Kind::Text || side(i) != k)
                        continue;
                    if (characterName(i) ||
                        (p.slot == select::kBonusSlot && name == nullptr && i.font == 1 && i.text == (now.rows[k].empty() ? now.focus : now.rows[k])))
                        name = &i;
                    else if (costumeLine(i))
                        costume = &i;
                }
                if (name == nullptr)
                    continue;
                s.kind = Selected::Character;
                s.name = name->text;
                s.costume = costume == nullptr ? "" : costume->text;
                s.ready = true;
                s.said = shown(*name) && (costume == nullptr || shown(*costume)) && (name->font != 1 || (now.rows[k].empty() ? g_shown.focus : g_shown.rows[k]) == name->text);
            }
        }

        std::string wordsFor(const Selected &s)
        {
            switch (s.kind)
            {
            case Selected::Character: return looks::character(s.name, s.costume);
            case Selected::Created: return creator::cardCharacter(s.card, s.name);
            case Selected::Weapon: return looks::weapon(s.character, s.name);
            default: return {};
            }
        }

        // What has been described, so that it is said once, until the cursor has been on another.
        struct Told
        {
            std::string character[2], costume[2], weapon[2], stage;
            bool effects[2] = {false, false};
            std::string handicap[2], drawn[2];          // what was last said of it, what is on the screen, and for how long
            int steady[2] = {0, 0};
            int slot[2] = {-1, -1}, frames[2] = {0, 0}; // an empty panel of the character select, and for how long
            int empty = 0;                              // the same of the stage select
            select::Random random[2] = {select::Random::No, select::Random::No}; // Battle Theater's random panel said
        };
        Told g_told;

        // With a description on Automatic: behind the name and what else the screen says of it, once its name has been said.
        void describeSelection(const Screen &now)
        {
            for (size_t k = 0; k < 2; ++k)
            {
                const select::Player &p = g_select.player[k];
                const Selected &s = g_selected[k];
                if (!g_select.on || p.emptySlot)
                    g_told.character[k].clear(), g_told.costume[k].clear();
                if (!g_select.on || !p.choosing || p.weapon < 0)
                    g_told.weapon[k].clear();
                if (!g_select.on || !p.choosing || !s.said)
                    continue;
                settings::Option option = settings::Weapons;
                if (s.kind == Selected::Weapon)
                {
                    if (s.name == g_told.weapon[k])
                        continue;
                    g_told.weapon[k] = s.name;
                }
                else
                {
                    if (s.name == g_told.character[k] && s.costume == g_told.costume[k])
                        continue;
                    option = s.kind == Selected::Created           ? settings::CreatedCharacters
                             : s.name == g_told.character[k] ? settings::Costumes
                                                                   : settings::Characters;
                    g_told.character[k] = s.name, g_told.costume[k] = s.costume;
                }
                if (settings::on(option))
                    if (const std::string words = wordsFor(s); !words.empty())
                        speak(words, false, "description");
            }
            // The stage select; and a panel with no stage in it, where nothing is drawn (the button bar is: not once one is chosen).
            const bool bar = std::any_of(now.items.begin(), now.items.end(), [](const Item &i) { return i.hint && i.text == "Confirm"; });
            if (!now.stage)
                g_told.stage.clear(), g_told.empty = 0;
            else if (!now.focus.empty())
            {
                g_told.empty = 0;
                if (now.focus == g_shown.focus && now.focus != g_told.stage)
                {
                    g_told.stage = now.focus;
                    if (const std::string words = looks::stage(now.focus); !words.empty() && settings::on(settings::Stages))
                        speak(words, false, "description");
                }
            }
            else if (g_moved == g_tick) // to another empty one, perhaps: said again
                g_told.empty = 0;
            else if (!g_told.stage.empty() && bar && ++g_told.empty == 8)
            {
                speak("Empty slot", true, "empty panel");
                g_lastFirst = "Empty slot";
                g_told.stage = "-";
                g_shown.focus.clear(); // the stage left is news again
            }
        }

        // ---- our keys (keys.h): the settings menu, and the description of what is selected

        struct Ask // the context key was pressed: what it describes may still be loading
        {
            bool on = false;
            uint32_t since = 0;
        };
        Ask g_ask[2];

        // All we have to say of what this player has selected; "" for nothing. wait: it isn't all there yet.
        std::string aboutSelection(size_t k, const Screen &now, bool &wait)
        {
            const auto join = [](const std::string &a, const std::string &b) { return a + (a.empty() || b.empty() ? "" : " ") + b; };
            if (now.stage)
            {
                const size_t whose = g_versus && now.title.compare(0, 2, "2P") == 0 ? 1 : 0;
                return !g_versus || k == whose ? looks::stage(now.focus) : std::string();
            }
            if (g_select.on)
            {
                // Alone, one player, with either controller, chooses for both sides.
                if (!g_versus)
                    k = !g_select.player[0].choosing && (g_select.player[1].choosing || g_select.player[1].done) ? 1 : 0;
                const Selected &s = g_selected[k];
                wait = s.kind != Selected::Nothing && !s.ready;
                if (wait)
                    return {};
                // Heard now: not again by itself.
                if (s.kind == Selected::Weapon)
                    g_told.weapon[k] = s.name, g_told.effects[k] = true;
                else
                    g_told.character[k] = s.name, g_told.costume[k] = s.costume;
                return join(s.effects, wordsFor(s));
            }
            if (const std::string picture = galleryWords(); !picture.empty())
                return picture;
            if (now.aboutWait || !now.about.empty()) // the Shop, EQUIP
            {
                wait = now.aboutWait;
                if (!wait)
                    g_said[now.about] = g_frame;
                return now.about;
            }
            if (g_scene == chronicles::kScene && !now.chronicle.briefing && now.items.empty())
                return chronicles::condition(now.chronicle);
            if (g_scene == chronicles::kScene)
            {
                std::string help; // UNIT TYPE's, on two lines
                for (const Item &i : now.items)
                    if (!help.empty() || i.text.compare(0, 10, "Field Map:") == 0)
                        if (i.kind == Kind::Label && i.x < 300.0f)
                            help += (help.empty() ? "" : " ") + i.text;
                if (const std::string words = chronicles::grades(help); !words.empty())
                    return words;
            }
            return creator::about(wait);
        }

        // The game's screen is read as if the player had just come to it: our menu has closed over it.
        void arrive()
        {
            g_shown = {};
            g_said.clear();
            g_lastFirst.clear(), g_lastRest.clear();
            lookAgain();
            const bool stage = !g_told.stage.empty();
            g_told = {};
            if (stage)
                g_told.stage = "-"; // (an empty panel is one only once a stage has been shown)
            ++g_arrivals;
            movelist::reset();
            creator::arrive();
            glossary::arrive();
            if (g_scene == chronicles::kScene)
                chronicles::arrive();
            g_closed = g_tick;
            g_soft = true;
        }

        // Who fights on each side, as the screen last named them: the versus screen as the fight loads (font 2 under the fighters),
        // then the names over the health bars (font 0 at the top; Free Training has none). A created character is named so too.
        std::string g_fighter[2];
        void noteFighters(const Screen &now)
        {
            if (g_scene != kFightScene)
            {
                g_fighter[0].clear(), g_fighter[1].clear();
                return;
            }
            const uint32_t at = guest::g_host.addr_fight_phase;
            const uint32_t phase = at != 0 ? guest::u32(at) : 0;
            const bool loading = phase == 0 || phase == 6 || phase == 7; // not set up, the introductions
            if (std::any_of(now.items.begin(), now.items.end(), [](const Item &i) { return i.text == "ATTACK DATA"; }))
                return;
            for (const Item &i : now.items)
            {
                if (i.kind != Kind::Text || i.text.size() < 2 || number(i.text))
                    continue;
                const bool versus = loading && versusName(i);
                const bool bars = !loading && i.font == 0 && std::fabs(i.y - 42.0f) <= 4.0f;
                if (versus || bars)
                    g_fighter[i.x < 320.0f ? 0 : 1] = i.text;
            }
        }

        // L3 or R3 in a match: "TAKI, 200." (Health Report Verbose) or "200" (Brief).
        std::string healthWords(int side)
        {
            const std::string number = std::to_string(fight::health(side));
            if (!settings::on(settings::HealthReport))
                return number;
            const std::string name = !g_fighter[side].empty() ? g_fighter[side] : looks::characterName(fight::style(side));
            return name.empty() ? number : name + ", " + number + ".";
        }

        // Battle Theater: how many matches a side has won in a row. The number changes with a match's last blow and goes as its winner is
        // announced, to come again in the next match: said behind the winner, or the announcer's "PERFECT!!" would cut it.
        void winsInARow(const Screen &now)
        {
            static int said[2] = {}, seen[2] = {}, agree = 0, wait = 0;
            static std::string news;
            if (g_scene == kSelectScene)
                said[0] = said[1] = 0, news.clear(); // others are chosen
            if (g_scene != kFightScene)
                return;
            constexpr int kBehind = 5, kLongest = 400; // frames: after the winner's words; and when there are none
            if (!news.empty())
            {
                const bool winner = now.title.find("WINS!!") != std::string::npos;
                wait = winner && wait > kBehind ? kBehind : wait - 1;
                if (wait <= 0)
                    speak(news, false, "matches won in a row"), news.clear();
            }
            agree = now.wins[0] == seen[0] && now.wins[1] == seen[1] ? agree + 1 : 0;
            seen[0] = now.wins[0], seen[1] = now.wins[1];
            if (agree != kStableFrames || (seen[0] == 0 && seen[1] == 0)) // (gone between two matches)
                return;
            for (int side = 0; side < 2; ++side)
            {
                const int n = seen[side];
                if (n > 0 && n != said[side])
                {
                    const std::string name = !g_fighter[side].empty() ? g_fighter[side] : looks::characterName(fight::style(side));
                    news = (name.empty() ? "" : name + ", ") + (n == 1 ? "1 win." : std::to_string(n) + " wins in a row."), wait = kLongest;
                }
                said[side] = n;
            }
        }

        // The list of the palette's colours (colors.h): what a press in it does.
        void colorList(const keys::Event &e)
        {
            std::string words;
            switch (e.what)
            {
            case keys::What::Press:
                g_pressed = g_tick;
                if (settings::on(settings::ButtonsInterrupt))
                    speech::silence();
                return;
            case keys::What::Colors:
            {
                const creator::Palette p = creator::palette(g_scene);
                log::line("color list opened (frame %u)", g_frame);
                words = colors::open(guest::u16(p.cursor) + 1, guest::u16(p.cursor + 2) + 1, p.skin);
                sounds::play(sounds::Open);
                break;
            }
            case keys::What::Up:
            case keys::What::Down:
                words = colors::move(e.what == keys::What::Up ? -1 : 1);
                sounds::play(sounds::Cursor);
                break;
            case keys::What::PageLeft:
            case keys::What::PageRight:
                words = colors::group(e.what == keys::What::PageLeft ? -1 : 1);
                sounds::play(sounds::Page);
                break;
            case keys::What::Left:
            case keys::What::Right:
                words = colors::shade(e.what == keys::What::Left ? -1 : 1);
                sounds::play(sounds::Value);
                break;
            case keys::What::Describe:
            {
                bool wait = false;
                words = creator::about(wait); // what the context key says in the palette itself
                break;
            }
            case keys::What::Take:
            {
                const colors::Shade s = colors::chosen();
                log::line("color list closed, %d, %d taken (frame %u)", s.column, s.row, g_frame);
                if (creator::take(g_scene, s.column, s.row, s.rgb))
                    keys::send(SC3A_PAD_RIGHT);
                sounds::play(sounds::Confirm);
                break;
            }
            case keys::What::Close:
                sounds::play(sounds::Close);
                [[fallthrough]];
            case keys::What::Cut:
                log::line("color list closed (frame %u)", g_frame);
                creator::back();
                break;
            default: break; // L1 and R1 do nothing
            }
            speech::say(words, true, "color list");
        }

        void takeKeys(const Screen &now)
        {
            const bool prompt = g_prompted && g_tick - g_promptTick < 10; // it may blink
            const bool result = std::any_of(now.titles.begin(), now.titles.end(), [](const std::string &t) {
                return t == "MISSION RESULT" || t == "BATTLE RESULT";
            });
            const bool fighting = fight::on(g_scene, prompt, result);
            noteFighters(now);
            winsInARow(now);
            const bool map = !prompt && g_scene == chronicles::kScene;
            keys::hold(chronicles::hold(g_scene == chronicles::kScene, static_cast<uint32_t>(settings::value(settings::UnitSpeechDelay)) * 60 / 1000,
                                        keys::letGo() || keys::menuOpen()));
            const bool openMap = map && now.items.empty() && chronicles::onMap();
            keys::frame(fighting, fighting && map, !prompt && fight::match(g_scene), prompt, openMap, g_scene == kShopScene && guest::usaDisc(),
                        creator::palette(g_scene).open, openMap && chronicles::suggests());
            for (const keys::Event &e : keys::events())
            {
                std::string words;
                if (e.list || e.what == keys::What::Colors)
                {
                    colorList(e);
                    continue;
                }
                switch (e.what)
                {
                case keys::What::Press:
                    g_soft = false;
                    g_pressed = g_tick;
                    g_ask[e.player].on = false;
                    if (settings::on(settings::ButtonsInterrupt) && !urgent())
                        speech::silence();
                    break;
                case keys::What::Context: g_ask[e.player] = {true, g_tick}; break;
                case keys::What::Position:
                    speech::say(chronicles::position(now.chronicle), true, "coordinates");
                    break;
                case keys::What::Stop: chronicles::goToStop(); break; // map() goes there, this frame
                case keys::What::Gold:
                    speech::say("Gold: " + std::to_string(u32(kGold)), true, "gold");
                    break;
                case keys::What::Health:
                    words = healthWords(e.side);
                    log::line("health of player %d's fighter, asked by player %d (frame %u)", e.side + 1, e.player + 1, g_frame);
                    speech::say(words, true, "health");
                    cues::ping(e.side);
                    words.clear();
                    break;
                case keys::What::Open:
                    log::line("settings menu opened (frame %u)", g_frame);
                    words = menu::open();
                    sounds::play(sounds::Open);
                    break;
                case keys::What::Close:
                case keys::What::Cut:
                    log::line("settings menu closed (frame %u)%s", g_frame, e.what == keys::What::Cut ? ": a quick-time prompt" : "");
                    if (e.what == keys::What::Close)
                        sounds::play(sounds::Close);
                    speech::say("Settings closed", !prompt, "our menu"); // behind a quick-time prompt
                    arrive();
                    break;
                case keys::What::Up:
                case keys::What::Down:
                    words = menu::move(e.what == keys::What::Up ? -1 : 1);
                    if (menu::learning())
                    {
                        const menu::Sample s = menu::sample();
                        cues::sample(s.tone, s.place, s.volume);
                    }
                    else
                        sounds::play(sounds::Cursor);
                    break;
                case keys::What::PageLeft:
                case keys::What::PageRight:
                    words = menu::page(e.what == keys::What::PageLeft ? -1 : 1);
                    sounds::play(sounds::Page);
                    break;
                case keys::What::Describe: words = menu::describe(); break;
                case keys::What::Colors:
                case keys::What::Take: break; // (colorList())
                case keys::What::Left:
                case keys::What::Right:
                case keys::What::Lower:
                case keys::What::Raise:
                    // On Learn Sounds Cross, Square, Circle and Triangle only play the sound again, without a word.
                    if (!menu::learning() || e.what == keys::What::Left || e.what == keys::What::Right)
                        words = menu::change(e.what == keys::What::Left || e.what == keys::What::Lower ? -1 : 1);
                    if (const menu::Sample s = menu::sample(); s.tone >= 0) // as the game's SE VOLUME does
                        cues::sample(s.tone, s.place, s.volume);
                    else
                        sounds::play(sounds::Value); // (UI Sounds just turned off: silent already)
                    break;
                }
                speech::say(words, true, "our menu");
            }
        }

        void answerContextKey(const Screen &now)
        {
            for (size_t k = 0; k < 2; ++k)
            {
                if (!g_ask[k].on)
                    continue;
                bool wait = false;
                const std::string words = aboutSelection(k, now, wait);
                if (wait && g_tick - g_ask[k].since < 120)
                    continue;
                g_ask[k].on = false;
                log::line("context key, player %d (frame %u)%s", static_cast<int>(k) + 1, g_frame, words.empty() ? ": nothing to describe" : "");
                speech::say(words, true, "context key");
            }
        }

        // The handicap page: whose it is as it opens, then each percentage, at once.
        void handicap(const Screen &now)
        {
            bool said = false; // in this frame: the other player's waits for it
            for (size_t k = 0; k < 2; ++k)
            {
                if (!g_select.on || !g_select.player[k].handicap)
                {
                    g_told.handicap[k].clear(), g_told.drawn[k].clear();
                    continue;
                }
                const std::string &percent = now.handicaps[k];
                g_told.steady[k] = percent == g_told.drawn[k] ? g_told.steady[k] + 1 : 1;
                g_told.drawn[k] = percent;
                if (percent.empty() || g_told.steady[k] < kStableFrames || percent == g_told.handicap[k])
                    continue;
                const bool opens = g_told.handicap[k].empty();
                if (opens && now.handicapOf[k].empty() && g_told.steady[k] < 10)
                    continue;
                speak(opens ? (now.handicapOf[k].empty() ? "" : now.handicapOf[k] + ". ") + "HANDICAP SETTINGS " + percent : percent, !said, "handicap");
                said = true;
                g_told.handicap[k] = percent;
                g_lastFirst.clear(), g_lastRest.clear();
            }
        }

        // The fight's phase (docs/GAME.md, "Fight state"), 0 in another scene.
        uint32_t fightPhase() { return g_scene == kFightScene && guest::g_host.addr_fight_phase != 0 ? guest::u32(guest::g_host.addr_fight_phase) : 0; }

        // The coins of a battle under COIN COLLECTOR: said once, when the count is gone from the screen after the round. It runs on until then, and
        // "BATTLE RESULT", 10 frames later, would cut it off.
        void coins()
        {
            constexpr uint32_t kBehindResult = 40;
            static std::string last;
            static uint32_t shownAt = 0;
            const uint32_t phase = fightPhase();
            if (phase < 1 || phase > 5)
                last.clear();
            else if (!g_coins.empty())
                last = g_coins, shownAt = g_tick;
            else if (!last.empty() && phase >= 3 && g_tick - shownAt >= kBehindResult)
                speak("Coins: " + last + ".", false, "coins"), last.clear();
        }

        // The announcer's words in a fight ("VERSUS", "BATTLE 1", "FIGHT!!", "K.O.!!", "YOU WIN!!"): each as soon as it no longer flies. They fade all the while
        // they are up, and waiting for that said "FIGHT!!" 1.2 s late, or never.
        void shouts(const Screen &now)
        {
            struct Word
            {
                float x = 0, y = 0;
                int still = 0;
                uint32_t last = 0;
                bool said = false;
            };
            static std::map<std::string, Word> words;
            static uint32_t saidAt = 0, fightAt = 0, onAt = 0; // onAt: the round is on since
            static bool mission = false;                    // said, or there is none to say
            static uint32_t wields[2] = {}, wielder[2] = {}; // the discipline each fighter was last seen with, and who that was
            static uint32_t wieldsAt = 0;                   // when one was last said
            static bool voiced = false;                     // a voiced scene came in place of the versus screen, which has the names
            if (g_scene != kFightScene)
                wielder[0] = wielder[1] = wieldsAt = 0, voiced = false;
            const uint32_t phase = fightPhase();
            if (phase < 1 || phase > 5)
            {
                words.clear();
                mission = false, onAt = 0;
                voiced = phase == 0x16 || phase == 0x19 || (voiced && phase != 6 && phase != 7);
                return;
            }
            // QUAKE's countdown, 3, 2, 1 in the middle of the screen every 6 seconds: the game's announcer says it, so we don't.
            if (fight::inForce(fight::kQuake))
                for (const Item &i : now.items)
                    if (i.kind == Kind::Text && i.font == 2 && i.text.size() == 1 && number(i.text) && i.y > 60.0f && i.y < 100.0f)
                        g_shouted[i.text] = g_frame;
            for (const Item &i : now.items)
            {
                if (i.kind != Kind::Text || i.font != 2 || number(i.text) || black(i.rgba) || i.text.size() < 3)
                    continue;
                Word &w = words[i.text];
                if (g_tick - w.last > 30)
                    w = Word{};
                w.still = w.still != 0 && std::fabs(w.x - i.x) <= 8.0f && std::fabs(w.y - i.y) <= 8.0f ? w.still + 1 : 1;
                w.x = i.x, w.y = i.y, w.last = g_tick;
                if (w.said || w.still < kStableFrames)
                    continue;
                w.said = true;
                if (i.text == g_shown.title)
                    continue; // read with its screen
                speak(i.text, g_tick - saidAt > 20 && !(wieldsAt != 0 && g_tick - wieldsAt < 90), "announcer"); // ("VERSUS", and the opponent 3 frames later)
                if (phase == 1)
                    g_lastFirst.clear(); // another round: its "K.O.!!" is news though it was the last heading said (the user's log of 2026-12-30)
                g_shouted[i.text] = g_frame;
                saidAt = g_tick;
                if (i.text == "FIGHT!!")
                    fightAt = g_tick;
            }
            if (phase == 2 && onAt == 0)
                onAt = g_tick;
            // Olcadan has another character's weapon and moves in each round, seen on him as it is announced: said behind "BATTLE 2", and "FIGHT!!" waits for it.
            // Anyone else only when it changes: created characters, Chronicles' units and the Doppelganger have one that isn't their number, and keep it.
            constexpr uint32_t kOlcadan = 0x25;
            if (fight::match(g_scene) && !fight::lesson(g_scene) && ((phase == 1 && saidAt != 0 && g_tick - saidAt < 60) || (onAt != 0 && g_tick - onAt < 60)))
                for (int side = 0; side < 2; ++side)
                {
                    const uint32_t held = fight::discipline(side), own = fight::style(side);
                    const bool first = own != wielder[side]; // (Soul Arena: the next opponent, in the same scene)
                    if (held == 0 || (held == wields[side] && !first))
                        continue;
                    wielder[side] = own, wields[side] = held;
                    if (first && own != kOlcadan)
                        continue;
                    const std::string kind = looks::weaponKind(held);
                    log::line("player %d's fighter, %X, fights as %X (frame %u)", side + 1, own, held, g_frame);
                    if (kind.empty())
                        continue;
                    const std::string name = !g_fighter[side].empty() ? g_fighter[side] : looks::characterName(own);
                    speak((name.empty() ? "" : name + ": ") + kind + ".", false, "discipline"), wieldsAt = g_tick;
                }
            // Whom a chronicle's battle is against, when only the names at the bottom tell: "BATTLE 1", "DEMUTH." (chronicle 10). "FIGHT!!" waits for it.
            if (voiced && phase == 1 && saidAt != 0 && g_tick - saidAt < 60)
            {
                const Item *opponent = nullptr;
                for (const Item &i : now.items)
                    if (i.kind == Kind::Text && i.font == 1 && i.y > 400.0f && !black(i.rgba) && !chronicles::ours(i.text) && (opponent == nullptr || i.x > opponent->x))
                        opponent = &i;
                if (opponent != nullptr)
                    speak(opponent->text + ".", false, "opponent"), wieldsAt = g_tick, voiced = false;
            }
            // What a chronicle's battle is fought under, shown on the fighters from here on: after "FIGHT!!", which would cut it off.
            if (!mission && ((fightAt != 0 && g_tick - fightAt < 300) || (onAt != 0 && g_tick - onAt > 60)))
            {
                if (const std::string name = chronicles::battleMission(); !name.empty())
                    speak(name + ".", false, "mission");
                mission = true;
            }
            // The time and the names over the health bars, and those at the bottom (World Competition's players, a chronicle's units), come as a
            // round is announced, and "FIGHT!!" would cut them off at once. The versus screen has said the names. (Not Free Training's attack data.)
            const bool training = std::any_of(now.items.begin(), now.items.end(), [](const Item &i) { return i.text == "ATTACK DATA"; });
            if (!training && ((phase == 1 && saidAt != 0) || (fightAt != 0 && g_tick - fightAt < 120)))
                for (const Item &i : now.items)
                    if (i.kind == Kind::Text && (i.y < 60.0f || i.y > 400.0f))
                        g_shouted[i.text] = g_frame;
        }

        // The buttons this frame shows. Those of the text renderer are taken out: they are no text of the screen. The labels' stay, marked.
        std::vector<std::string> takeButtons(std::vector<Item> &drawn)
        {
            std::vector<const Item *> bar;
            for (Item &i : drawn)
            {
                // A stage's own news rather than the page's help: said with each stage that has one, its buttons too if they are wanted.
                constexpr const char *kVariation = "STAGE VARIATION";
                if (i.hint && i.help.size() == 1 && i.help[0].find(kVariation) != std::string::npos)
                {
                    i.text = settings::on(settings::ButtonHelp) ? i.help[0] : kVariation;
                    i.hint = false, i.help.clear();
                }
                if (const std::string words = buttons::written(i.text); !words.empty())
                    i.hint = true, i.help = {words};
                if (i.hint && !black(i.rgba))
                    bar.push_back(&i);
            }
            std::stable_sort(bar.begin(), bar.end(), [](const Item *a, const Item *b) { return std::fabs(a->y - b->y) > 4.0f ? a->y < b->y : a->x < b->x; });
            std::vector<std::string> out;
            for (const Item *i : bar)
                for (const std::string &p : i->help)
                    if (std::find(out.begin(), out.end(), p) == out.end())
                        out.push_back(p);
            // CHRONICLE RESULT has an arrow and "L1" at the left, another and "R1" at the right when somebody has joined, and no word of what they turn to.
            const auto at = [](float x, float y, float atX, float atY) { return std::fabs(x - atX) <= 2.0f && std::fabs(y - atY) <= 2.0f; };
            if (g_scene == chronicles::kScene && std::any_of(g_arrows.begin(), g_arrows.end(), [&](const auto &a) { return at(a.first, a.second, 22.0f, 188.0f); }))
                for (const Item &i : drawn)
                    if (i.kind == Kind::Text && i.font == 1 && at(i.x, i.y, 48.0f, 72.0f))
                        out.push_back(std::string("L1 or R1: ") + (i.text == "Assessment" ? "Units That Have Joined You" : "Assessment"));
            drawn.erase(std::remove_if(drawn.begin(), drawn.end(), [](const Item &i) { return i.hint && i.kind == Kind::Text; }), drawn.end());
            return out;
        }

        // Button Help: the buttons shown, once on a page, behind what else it says (buttons.h).
        void tellButtons(std::vector<std::string> help)
        {
            help.erase(std::remove_if(help.begin(), help.end(), buttons::universal), help.end());
            static buttons::Teller teller;
            static std::string last;
            if (!settings::on(settings::ButtonHelp))
                return teller.forget();
            static uint32_t menuAt = 0; // our menu's last frame: "Settings closed" and the screen are still to be said
            if (keys::menuOpen())
            {
                menuAt = g_tick;
                return;
            }
            if (!last.empty() && speech::unheard(last))
                teller.unheard(), last.clear();
            const std::string page = std::to_string(g_scene) + " " + std::to_string(g_arrivals) +
                                     (g_scene == kShopScene ? std::to_string(static_cast<int>(g_shop.counter)) : "");
            const std::string words = teller.frame(help, {g_tick, page, std::max(g_spoke, menuAt), g_pressed, speech::idle(), g_scene != kFightScene});
            if (words.empty())
                return;
            speech::say(words, false, "buttons");
            last = words;
        }

        // The credits: one column that scrolls up, no menu, though its two colours look like one. Each line once, as it comes in at the bottom,
        // behind the one before. The same words can stand there twice at a time ("Visual Designers"): counted.
        bool credits(const Screen &now)
        {
            constexpr float kBottom = 440.0f; // drawn from below the screen's end on
            constexpr int kGone = 10;         // frames
            struct Line
            {
                int there = 0, less = 0;
            };
            static std::map<std::string, Line> lines;
            if (g_scene != kCreditsScene)
            {
                lines.clear();
                return false;
            }
            std::map<std::string, int> here;
            for (const Item &i : now.items)
                if (!i.hint && i.y <= kBottom && ++here[i.text] > lines[i.text].there)
                {
                    lines[i.text].there = here[i.text];
                    speak(i.text, false, "credits");
                }
            for (auto it = lines.begin(); it != lines.end();)
            {
                const auto found = here.find(it->first);
                const int count = found == here.end() ? 0 : found->second;
                Line &line = it->second;
                line.less = count < line.there ? line.less + 1 : 0;
                if (line.less >= kGone)
                    line.there = count, line.less = 0;
                it = line.there == 0 ? lines.erase(it) : std::next(it);
            }
            return true;
        }

        void frameEnd()
        {
            endText();
            g_arrows.swap(g_arrowsDrawing);
            g_arrowsDrawing.clear();
            g_coins.swap(g_coinsDrawing);
            g_coinsDrawing.clear();
            g_select = select::read(g_scene);
            g_missions = missions::read(g_scene);
            g_museum = museum::read(g_scene);
            if (debugging()) // which picture is where (the descriptions are by category and number)
            {
                static uint32_t lastPicture = 0;
                const uint32_t picture = g_museum.number == 0 ? 0 : (g_museum.category + 1) * 1000 + g_museum.number + (g_museum.viewing ? 100000 : 0);
                if (picture != lastPicture)
                    log::line("gallery: category %u, picture %u%s (frame %u)", g_museum.category, g_museum.number, g_museum.viewing ? ", full screen" : "", g_frame);
                lastPicture = picture;
            }
            // The details of a mission opened soon after another's: what is the same in both ("Best Record: --'--"--") is news.
            {
                static bool details = false;
                if (g_missions.details && !details)
                    g_shown.keys.clear();
                details = g_missions.details;
            }
            const std::vector<std::string> bar = takeButtons(g_drawing);
            // Told as this function ends, wherever it does: behind all that this frame says, and once its press is known.
            const struct AtEnd
            {
                const std::vector<std::string> &bar;
                ~AtEnd() { tellButtons(bar); }
            } atEnd{bar};
            Screen now = build(g_drawing);
            g_drawing.clear();
            notePad(0), notePad(1);
            if (!keys::menuOpen())
                noteUnsaid(now);
            readSelected(now);
            if (now.items.empty() && !bar.empty())
                g_lastFirst.clear(); // a page of its own with nothing but its buttons (the Museum's Camera): the row left is news again
            // A log line each time the frame's view of the screen changes (why something is or is not said).
            if (debugging())
            {
                static std::string lastView;
                std::string names;
                for (const Item &i : now.items) // labels as L"..." (help, dialog choices); the button bar left out
                    if (!i.hint)
                        names += (i.kind == Kind::Label ? "L\"" + i.text + "\"" : i.text) + "=" +
                                 std::to_string(i.rgba & 0xFFFFFF) + (pulsing(colourKey(i)) ? "*" : "") + " ";
                const std::string states = !g_select.on ? "" : "select " + std::to_string(g_select.player[0].state) + "/" +
                                                               std::to_string(g_select.player[1].state) + " ";
                const std::string view = states + "title[" + now.title + "] focus[" + now.focus + "] value[" + now.focusValue +
                                         "] changing=" + std::to_string(g_changing) + " fading=" + std::to_string(g_fading) +
                                         " | " + names;
                if (view != lastView)
                    log::line("frame %u %s", g_frame, view.c_str());
                lastView = view;
            }
            // A quick-time event's buttons: said as soon as they are known, over anything else, with no wait for a stable
            // screen (they are up for half a second to a second).
            if (!now.prompt.empty())
            {
                static std::string last;
                if (now.prompt != last || !g_prompted || g_tick - g_promptTick > 10)
                    speech::say(now.prompt, true, "quick-time prompt"); // (our menu open or not)
                last = now.prompt;
                g_promptTick = g_tick, g_prompted = true;
            }
            takeKeys(now);
            if (credits(now))
            {
                answerContextKey(now);
                return;
            }
            // The character select's cursor come to a panel with nothing in it: nothing is drawn, so nothing else says so.
            {
                int (&lastSlot)[2] = g_told.slot, (&frames)[2] = g_told.frames;
                for (size_t k = 0; k < 2; ++k)
                {
                    const select::Player &p = g_select.player[k];
                    // (As the select opens on one, the game has no costume to tell it by yet: no name is drawn there either.)
                    const bool bare = p.noPicture && !p.emptySlot && now.names[k].empty() && now.titles.empty() && !now.weapon;
                    const int empty = g_select.on && (p.emptySlot || bare) ? p.slot : -1;
                    frames[k] = empty == lastSlot[k] ? frames[k] + 1 : 1;
                    if (empty >= 0 && frames[k] == kStableFrames)
                    {
                        speak("Empty slot", true, "empty panel");
                        g_lastFirst = "Empty slot";
                        g_shown.title.clear(); // the character left is news again
                        g_shown.titles.clear();
                        g_shown.names[k].clear();
                    }
                    lastSlot[k] = empty;
                }
            }
            // Battle Theater's random panels: their name and the game's words, as soon as the cursor is on one. Drawn, they come
            // 5 to 36 frames later, and were said only once in a while (dropRandom()).
            for (size_t k = 0; k < 2; ++k)
            {
                const select::Random r = g_select.on ? g_select.player[k].random : select::Random::No;
                if (r != select::Random::No && r != g_told.random[k])
                {
                    speak(std::string(select::randomName(r)) + ". " + select::randomWords(r), true, "random panel");
                    g_lastFirst = select::randomName(r);
                    g_shown.title.clear(); // the character left is news again
                    g_shown.titles.clear();
                    g_shown.names[k].clear();
                }
                g_told.random[k] = r;
            }
            // A weapon's special effects, which the screen shows as icons: after its name, as soon as the game has
            // loaded it (some frames later); once for all of them in a mode without effects. What SELECT explains is read again, though just said.
            {
                static bool panel[2] = {false, false};
                bool (&said)[2] = g_told.effects;
                for (size_t k = 0; k < 2; ++k)
                {
                    const select::Player &p = g_select.player[k];
                    if (p.panel != panel[k])
                        g_lastRest.clear();
                    panel[k] = p.panel;
                    if (!p.choosing || p.weapon < 0 || p.effects.empty())
                        said[k] = false;
                    else if (!said[k] && now.weapon && now.weapons[k] == g_shown.weapons[k])
                    {
                        if (settings::on(settings::WeaponEffects))
                            speak(p.effects, false, "weapon effects"), g_lastRest.clear();
                        said[k] = true;
                    }
                }
            }
            describeSelection(now);
            handicap(now);
            shouts(now);
            coins();
            answerContextKey(now);
            // Mission Select: the mission, at once when the game's state has its name, else 3 frames after it is drawn; after each move, though it has the same words (no mission
            // here either, the difficulty gone round to the same one), and as the details close.
            {
                static std::string seen;
                static bool open = false, told = false;
                static uint32_t moves = 0;
                static int steady = 0;
                constexpr int kHeldRest = 10; // longer than between two moves of a button held
                if (now.title != "MISSION SELECT" || g_shown.title != now.title)
                    seen.clear(), open = told = false, steady = 0;
                else
                {
                    if (!open) // announce() has just said the title, and the mission with it if there was one
                        open = true, told = !g_shown.focus.empty(), moves = g_missions.moves;
                    steady = now.mission == seen && moves == g_missions.moves ? steady + 1 : 1;
                    if (moves != g_missions.moves)
                        told = false, moves = g_missions.moves;
                    seen = now.mission;
                    // A button held moves the cursor every few frames: only where it stops, or every mission on the way would be begun.
                    const bool pressed = g_tick - g_moved <= 10 || g_tick - g_turned <= 10;
                    const int wait = !g_missions.on ? kStableFrames : pressed ? 1 : kHeldRest;
                    if (!seen.empty() && steady >= wait && !told)
                    {
                        speak(seen, true, "mission");
                        g_lastFirst = g_shown.focus = seen;
                        told = true;
                    }
                    now.focus = g_shown.focus; // said here alone: announce() would say what a held button passes
                }
            }
            // The Museum: what the gallery's cursor is on, at once after each move (a movie's name is drawn a frame later), the event, the voice line.
            {
                static bool open = false, first = false, viewing = false;
                static uint32_t told = 0, page = 0, arrivals = 0;
                static std::string seen, last;
                static int steady = 0, since = 0;
                if (arrivals != g_arrivals || !(g_museum.grid || g_museum.viewing || g_museum.events || !now.voice.empty()))
                    open = viewing = false, seen.clear(), last.clear(), steady = since = 0, arrivals = g_arrivals;
                const auto tell = [](const std::string &text, const char *why) {
                    speak(text, true, why);
                    g_lastFirst = text;
                    g_lastRest.clear();
                };
                if (g_museum.viewing)
                {
                    if (!viewing || told != g_museum.moves)
                        tell(pictureWords("Picture, full screen"), "gallery");
                    viewing = true, open = false, told = g_museum.moves;
                }
                else if (g_museum.grid)
                {
                    viewing = false;
                    if (g_shown.title != now.title || now.title.empty())
                        open = false; // announce() says the title, with what the cursor is on
                    else
                    {
                        if (!open) // (back from a movie the title comes first, its name a little later: news then)
                            open = true, told = g_museum.moves - (g_shown.focus.empty() ? 1 : 0), page = g_museum.page;
                        since = told != g_museum.moves ? since + 1 : 0;
                        if (since > (g_museum.movies && !g_museum.locked ? 2 : 0) && !now.museum.empty())
                        {
                            tell(page != g_museum.page ? now.focus : now.museum, "gallery");
                            g_shown.focus = now.focus;
                            told = g_museum.moves, page = g_museum.page, since = 0;
                        }
                        now.focus = g_shown.focus; // said here alone
                    }
                }
                else if (g_museum.events)
                {
                    if (!open)
                        open = first = true, told = g_museum.moves - 1, steady = 0;
                    steady = told != g_museum.moves && now.museum == seen ? steady + 1 : 1;
                    seen = now.museum;
                    // An empty panel has no box; nor has any for a moment as the events come, half a second after the cursor.
                    if (told != g_museum.moves && steady >= (!seen.empty() ? 2 : first ? 60 : 10) && (!seen.empty() || g_museum.bare))
                    {
                        tell(seen.empty() ? "Empty slot" : seen, "event");
                        told = g_museum.moves, first = false;
                    }
                }
                else if (!now.voice.empty())
                {
                    const std::string line = now.voice + " " + now.museum;
                    steady = line == seen ? steady + 1 : 1;
                    seen = line;
                    if (steady == 2 && line != last && !now.museum.empty())
                    {
                        tell(now.museum, "voice line"), last = line;
                        speak(now.voice, false, "voice line's number");
                    }
                }
            }
            // A line of a story scrolled into view: said at once, over the reading of the whole text.
            // Chronicles' boxes go several lines in one press, a few frames apart: all of them are said, as one reading. Going
            // up they come in last line first: said from the top once the box has stopped.
            if (g_scene != chronicles::kScene)
            {
                if (!now.scrolled.empty() && !now.paged)
                    speak(now.scrolled, true, "scrolled line");
                else if (now.scrolledBlank && viewer())
                    speak("blank", true, "scrolled line");
            }
            else
            {
                static uint32_t moved = 0;  // the box last moved
                static std::string up;      // the lines that came in at the top
                static bool blank = false;  // only an empty row has come in so far
                static bool cut = false;    // the player scrolled: the reading of the whole text was cut short
                if (!now.boxed)
                    up.clear(), blank = cut = false;
                // Cross takes the box a page on: read once the whole text no longer is.
                else if (!now.scrolled.empty() && (now.scrolledDown || now.paged))
                {
                    if (!now.paged || cut)
                        speak(now.scrolled, g_tick - moved > 12 || blank, now.paged ? "turned page" : "scrolled line");
                    cut = cut || !now.paged;
                    up.clear(), blank = false;
                    moved = g_tick;
                }
                else if (!now.scrolled.empty())
                {
                    up = now.scrolled + (up.empty() ? "" : " " + up);
                    cut = true, blank = false;
                    moved = g_tick;
                }
                else if (now.scrolledBlank)
                {
                    blank = up.empty() && (blank || g_tick - moved > 12);
                    moved = g_tick;
                }
                else if ((blank || !up.empty()) && g_tick - moved > 8)
                {
                    speak(blank ? "blank" : up, true, "scrolled line");
                    cut = true, blank = false;
                    up.clear();
                }
            }
            // The pause menu's Command List (its tab row: A B K Sim Run T SP Sign HELP): the move list reads the selected
            // move from the game's own list, and the rows drawn are not read. HELP and anything else the list does not
            // know fall back to the reading below.
            {
                int tabWords = 0;
                for (const Item &i : now.items)
                    if (i.kind == Kind::Text && i.y < 60.0f && (i.text == "Sim" || i.text == "Sign" || i.text == "HELP"))
                        ++tabWords;
                std::string say;
                if (tabWords == 3 && movelist::frame(say))
                {
                    if (!say.empty())
                    {
                        speak(say, true, "move list");
                        g_lastFirst = say;
                        g_lastRest.clear();
                    }
                    g_shown = now; // leaving the list, the pause menu's item is news again
                    lookAgain();
                    return;
                }
                if (tabWords < 3)
                    movelist::reset();
            }
            // Character Creation: its pages, lists, colours and Name Entry are read from the game's state, with our
            // descriptions. Its dialogs and messages are read below.
            {
                std::vector<creator::Drawn> drawn;
                std::vector<creator::Say> say;
                for (const Item &i : now.items)
                    if (i.kind == Kind::Text)
                        drawn.push_back({i.text, i.font, i.x, i.y, i.text == now.focus, i.rgba});
                const creator::Result r = creator::frame(g_scene, drawn, say);
                for (const creator::Say &line : say)
                {
                    if ((line.kind == creator::Kind::Item && !settings::on(settings::CreationItems)) ||
                        (line.kind == creator::Kind::Character && !settings::on(settings::CreatedCharacters)) ||
                        (line.kind == creator::Kind::Gauges && !settings::on(settings::Gauges)))
                        continue;
                    speak(line.text, line.interrupt, line.kind == creator::Kind::Game ? "character creator" : "character creator's description");
                    g_lastFirst = line.text;
                    g_lastRest.clear();
                }
                if (r != creator::Result::Off)
                {
                    if (r == creator::Result::Reading)
                        g_shown = now; // a dialog that opens over it: only its own text is new
                    lookAgain();
                    return;
                }
            }
            // A term's page in the Glossary, from the game's state. The list of terms is read below.
            {
                std::string term;
                for (const Item &i : now.items)
                    if (i.kind == Kind::Text && i.font == 1 && i.y > 80.0f && i.y < 110.0f)
                        term = i.text;
                std::vector<glossary::Say> say;
                if (glossary::frame(g_scene, term, say))
                {
                    for (const glossary::Say &line : say)
                    {
                        speak(line.text, line.interrupt, "glossary page");
                        g_lastFirst = line.text;
                        g_lastRest.clear();
                    }
                    g_shown = now; // back in the list, its term is news
                    lookAgain();
                    return;
                }
            }
            // Chronicles' field map: what the cursor is on, from the game's state. Its stories, menus and banners are read below.
            if (g_scene == chronicles::kScene && !now.chronicle.briefing)
            {
                std::vector<chronicles::Say> say;
                const bool listed = std::any_of(now.items.begin(), now.items.end(), [&](const Item &i) { return i.text == now.chronicle.name; });
                chronicles::map(now.chronicle, now.items.empty(), listed, settings::on(settings::Surroundings), settings::on(settings::ButtonHelp), g_tick, say);
                if (chronicles::confirms())
                    keys::send(SC3A_PAD_CIRCLE);
                for (const chronicles::Say &line : say)
                {
                    speak(line.text, line.interrupt, line.urgent ? "map, warning" : "map");
                    if (line.urgent)
                        g_warnTick = g_tick;
                    g_lastFirst = line.text;
                    g_lastRest.clear();
                }
            }
            // A window of the briefing closed: the list behind it shows for a moment before the next one opens.
            {
                static uint32_t windowTick = 0;
                if (now.chronicle.window)
                    windowTick = g_tick;
                else if (now.chronicle.briefing && g_tick - windowTick < 15)
                {
                    lookAgain();
                    return;
                }
            }
            // The map's Unit Menu: its help ("Move unit.") is drawn a few frames before its rows. So is the menu's in the Museum's Character Profiles.
            {
                static int alone = 0;
                const bool help = (g_scene == chronicles::kScene || viewer()) && now.focus.empty() && !now.items.empty() &&
                                  std::all_of(now.items.begin(), now.items.end(), [](const Item &i) { return i.kind == Kind::Label || i.text == "NOW LOADING"; });
                alone = help ? alone + 1 : 0;
                if (help && alone < 15)
                {
                    lookAgain();
                    return;
                }
            }
            // Back from the weapons to the bonus characters: "COSTUME 1" is drawn 3 frames before their list.
            {
                static int alone = 0;
                // (Or there is a row, of the other player's list.)
                const bool early = choosing() && now.startMenu.empty() && std::any_of(now.items.begin(), now.items.end(), [&](const Item &i) {
                    const size_t k = side(i);
                    return costumeLine(i) && g_select.player[k].choosing && now.names[k].empty() && inHand(now, k).empty() &&
                           (now.focus.empty() || (now.focus == now.rows[1 - k] && g_select.player[k].slot == select::kBonusSlot));
                });
                alone = early ? alone + 1 : 0;
                if (early && alone < 15)
                {
                    lookAgain();
                    return;
                }
            }
            // Another row of a list that the game itself tells the selection of: nothing to wait for.
            const auto pause = [](const std::string &t) { return t.size() > 6 && t.compare(t.size() - 6, 6, " PAUSE") == 0; };
            if (now.known && now.title.empty() && pause(g_shown.title))
                now.title = g_shown.title; // "1P PAUSE" flashes: not waited for
            static int scrolling = 0;
            scrolling = now.scrolling ? scrolling + 1 : 0;
            if (scrolling > 0 && scrolling < 20) // (a row a frame, and the MASTER course has 14)
            {
                lookAgain();
                return;
            }
            // It is drawn 8 frames before the window's rows: said with the first of them, which would cut it off.
            static int headingAlone = 0;
            headingAlone = pause(now.title) && now.focus.empty() && now.items.size() == 1 ? headingAlone + 1 : 0;
            if (headingAlone > 0 && headingAlone < 30)
            {
                lookAgain();
                return;
            }
            if (now.stale) // (round from the first row to the last, the words there are those of another page: "XIAOXIN", then "NO DATA")
            {
                lookAgain();
                return;
            }
            static uint32_t rowSaid = 0; // when a row was last said so: its help fades in, and isn't waited for either
            // (A menu that opens has its rows before its heading: not the fight's windows, whose heading isn't a title.)
            const Item *row = now.known && g_scene != kFightScene ? focusItem(now.items, now.focus) : nullptr;
            if (now.known && (now.focus != g_shown.focus || movedOn(now, g_shown)) && now.title == g_shown.title && now.chronicle.heading == g_shown.chronicle.heading &&
                (g_scene == kFightScene ? g_shown.known : row != nullptr && g_shown.keys.count(key(*row)) != 0))
            {
                log::line("screen (frame %u, scene %s): %s", g_frame, where::scene(g_scene).c_str(), describe(now).c_str());
                announce(now, g_shown);
                g_lastRest.clear(); // its help is said apart from it, and is news though it was the last help said (the row between had none)
                g_shown = std::move(now);
                lookAgain();
                rowSaid = g_tick;
                return;
            }
            // A fade: wait for it, a second at most: some screens never stop (the VS screen's logo pulses its alpha,
            // with a calm frame now and then). The second counts until the screen has been calm a few frames running.
            static int unsettled = 0, calm = 0;
            if ((g_changing > (besideList(now) ? 2 : 1) && !now.blinks) || (g_fading && !menuKnown(now) && !(now.known && now.focus == g_shown.focus && g_tick - rowSaid <= 30))) // (a window and the row under it blink, each in its own time)
            {
                calm = 0;
                if (unsettled < 60)
                {
                    ++unsettled;
                    lookAgain();
                    return;
                }
            }
            else if (++calm >= kStableFrames)
                unsettled = 0;
            // Ambiguous this frame: the last focus while its item still looks selected. Once it has turned the usual
            // grey the selection has moved, and the new item is not pulsing yet: no focus until it is (the wait below),
            // so its help is not said before it.
            bool oldStillSelected = false;
            if (const Item *old = focusItem(now.items, g_shown.focus))
                oldStillSelected = yellow(old->rgba) || pulsing(colourKey(*old));
            if (now.focus.empty() && !g_shown.focus.empty() && now.keys.count(focusKey()) && oldStillSelected)
            {
                now.focus = g_shown.focus; // ambiguous this frame: the last focus while its item is still there
                now.focusValue = valueOf(now.items, now.focus);
                soldOut(now.items, now.focus, now.focusValue); // (or its bare price is news as the player leaves it)
            }
            const std::string sig = signature(now);
            if (sig == g_candidate)
                ++g_agree;
            else
            {
                g_candidate = sig;
                g_agree = 1;
            }
            if (g_agree < kStableFrames)
                return;
            if (sig == signature(g_shown))
                return;
            // Two titles while screens cross-fade: the new one.
            // (And two that stay, "MISSION RESULT" and the rank "GREAT": the one last said, or they take turns.)
            if (std::find(now.titles.begin(), now.titles.end(), g_shown.title) != now.titles.end())
                now.title = g_shown.title;
            for (const std::string &t : now.titles)
                if (t != g_shown.title && std::find(g_shown.titles.begin(), g_shown.titles.end(), t) == g_shown.titles.end())
                {
                    now.title = t;
                    break;
                }
            for (size_t k = 2; k-- > 0;)
                if (!now.names[k].empty() && now.names[k] != g_shown.names[k])
                    now.title = now.names[k];
            if (weaponsOpened(now, g_shown) && std::any_of(now.items.begin(), now.items.end(), [](const Item &i) { return i.text == kWeaponBanner; }))
                now.title = kWeaponBanner;
            // A new screen with a menu: its focus first, then its help (half a second at most: a screen of plain
            // lines, such as the memory card's, has none).
            static int waited = 0;
            // (A submenu's heading still fading in. Not the weapon select's, which goes after 2 s and doesn't come back.)
            // (Nor over Chronicles' map: with nothing on the screen its menu has closed, and the next is another's, though it looks the same.
            // A menu has a row selected; the stories' pages, with such a moment between them too, have none.)
            const bool closed = g_scene == chronicles::kScene && now.items.empty() && !g_shown.focus.empty();
            const bool headingGone = now.title.empty() && !g_shown.title.empty() && !now.weapon && !closed;
            if (((now.list && now.focus.empty()) || headingGone) && waited < 30)
            {
                ++waited;
                return;
            }
            waited = 0;
            // New text while the selection seems not to have moved: the help changes the frame the player presses,
            // the new item starts blinking a few frames later. Hold it a moment (0.2 s at most) so the item comes first.
            // Not a costume changed with L1 or R1 in the bonus characters' list: no row is to come.
            // Nor another row of the Shop with the same item ("Custom Character +1" under another): its words are these, blinking yet or not.
            static int held = 0;
            const bool twin = now.shopItem >= 0 && now.shopItem == g_shown.shopItem && movedOn(now, g_shown);
            const bool costume = choosing() && g_turned != 0 && g_tick - g_turned < 40;
            if (now.list && !now.weapon && !now.known && !costume && !twin && !listMoved(now, g_shown) && !now.focus.empty() && now.focus == g_shown.focus && now.focusValue == g_shown.focusValue &&
                now.title == g_shown.title && held < 12)
            {
                ++held;
                return;
            }
            held = 0;
            // A dialog whose question is still being typed (the Shop keeper's "Is this what you're looking for?" over
            // "Yes   No"): its choice waits for the question, 2.5 s at most, so the question is said first. A letter is
            // typed a frame: "Leave the shop"'s four lines take 100 frames with the hold.
            static int typed = 0;
            if (const Item *f = focusItem(now.items, now.focus);
                f != nullptr && f->kind == Kind::Text && now.focus != g_shown.focus && !g_typing.empty() && typed < 150 &&
                !choiceRow(now.items, *f).empty())
            {
                ++typed;
                return;
            }
            typed = 0;
            if (closed)
            {
                for (const Item &i : g_shown.items)
                    g_said.erase(i.text);
                g_lastFirst.clear(), g_lastRest.clear();
            }
            log::line("screen (frame %u, scene %s): %s", g_frame, where::scene(g_scene).c_str(), describe(now).c_str());
            announce(now, g_shown);
            g_shown = std::move(now);
        }

        // Our keys, once, when the memory card check is over; with our menu open, after it has closed and said so.
        void tellKeys()
        {
            static bool told = false;
            static uint32_t menuAt = 0; // our menu's last frame
            if (keys::menuOpen())
                menuAt = g_tick;
            else if (g_cardChecked && !told && (menuAt == 0 || g_tick - menuAt > 1))
            {
                told = true;
                if (settings::on(settings::ButtonHelp))
                    speak(menu::keysInWords(), false, "keys");
            }
        }
    }

    // The game's own number, one more each time, or a few: any other is a save state's (the user's log of 2026-12-28: loaded on Chronicles' map, every unit of it
    // "is defeated").
    void frameBegins(uint32_t frame)
    {
        if (g_frame != 0 && (frame < g_frame || frame - g_frame > 60))
            chronicles::loaded(), g_lastFirst.clear(), g_lastRest.clear();
    }

    void event(const Sc3aEvent &e)
    {
        switch (e.kind)
        {
        case SC3A_EV_TEXT:
            endText();
            beginText();
            {
                // The line with the icons: the string itself ("$Q19$Q21Back"), or the message line it draws via "%i".
                const std::string raw = guest::text(e.a[1], kLineBytes);
                readIcons(raw.find("$Q") != std::string::npos ? e.a[1] : lineSource(raw, e.a[2]));
            }
            break;
        case SC3A_EV_TEXT_PIECE:
            onPiece(e);
            break;
        case SC3A_EV_TEXT_DONE:
            endText();
            break;
        case SC3A_EV_LABELS:
            onLabels(e);
            break;
        case SC3A_EV_FRAME:
            g_frame = e.a[0];
            where::frame(e.a[0], e.a[1]);
            if (e.a[1] != g_scene)
            {
                log::line("scene %s -> %s (frame %u)", g_scene == ~0u ? "none" : std::to_string(g_scene).c_str(), where::scene(e.a[1]).c_str(), g_frame);
                g_cardChecked = g_cardChecked || g_scene == kCardScene;
                g_scene = e.a[1];
            }
            frameEnd();
            tellKeys();
            break;
        default:
            break;
        }
    }
}
