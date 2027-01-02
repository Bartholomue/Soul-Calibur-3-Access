#include "creator.h"
#include "colors.h"
#include "guest.h"
#include "looks.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>

namespace sc3a::creator
{
    using guest::f32;
    using guest::u16;
    using guest::u32;
    using guest::u8;

    namespace
    {
        constexpr uint32_t kScene = 39, kColourScene = 40; // Custom Character Creation, Standard Character Color Edit
        // Not 0 while L3, "Switch Screen Display", has hidden Character Creation's menu to show the character alone (docs/GAME.md;
        // read only in scene 39). Not 0x4B2264, the game's switch for hiding its 2D, which L3 sets too but so do the page loads.
        // Color Edit has its own, in its task (kColourEdit).
        constexpr uint32_t kMenuHidden = 0x467104;
        // What a task is, by the word at +0x4C (docs/GAME.md, "Character Creation").
        constexpr uint32_t kEditor = 0x5813D0, kMenu = 0x5810B8, kCharacters = 0x580F98, kChooser = 0x5811D8,
                           kDialog = 0x5864F8, kPartRow = 0x580CC0, kColourRow = 0x57FCC8, kEntry = 0x57FD80,
                           kParts = 0x580C10, kColours = 0x580B88, kFace = 0x580A20, kFinish = 0x580998,
                           kPartList = 0x580790, kVoiceList = 0x580AC8, kFaceList = 0x5806D0, kPalette = 0x580EB8,
                           kNameEntry = 0x583F00, kNameCursor = 0x583A48, kSprite = 0x57F7A8,
                           kColourEdit = 0x57F148; // Standard Character Color Edit's: +0x40 2 the list, 3 the palette, 5 the menu hidden
        constexpr uint32_t kPaletteOpen = 0xD8; // of the kPalette task, a byte: not 0 while it is open

        struct Look
        {
            const char *part, *name, *words;
        };
        constexpr Look kMale[] = {
#include "looks_male.inc"
        };
        constexpr Look kFemale[] = {
#include "looks_female.inc"
        };
        // What each colour of a thing with two is on.
        struct Portions
        {
            int gender;
            const char *part, *name, *words[2];
        };
        constexpr Portions kPortions[] = {
#include "looks_portions.inc"
        };
        struct Outfit
        {
            int gender;
            const char *name, *parts;
        };
        constexpr Outfit kOutfits[] = {
#include "looks_outfits.inc"
        };
        struct FaceLook
        {
            int gender, number;
            const char *words;
        };
        constexpr FaceLook kFaces[] = {
#include "looks_faces.inc"
        };

        struct PartNumber
        {
            int number;
            const char *part, *name;
        };
        constexpr PartNumber kPartNumbers[] = {
#include "looks_parts.inc"
        };
        constexpr int kFirstFemale = 383; // men's parts are numbered before women's

        std::string describeFace(int gender, int number)
        {
            for (const FaceLook &f : kFaces)
                if (f.gender == gender && f.number == number)
                    return f.words;
            return {};
        }

        // What says the most of a part: enough where many are said together.
        std::string firstSentence(const std::string &words)
        {
            const size_t end = words.find(". ");
            return end == std::string::npos ? words : words.substr(0, end + 1);
        }

        bool near(float a, float b, float by) { return std::fabs(a - b) <= by; }

        // A name as the game has it: "---- Nothing ----" and "------------" are its ways to write that a part is bare.
        std::string plain(uint32_t address)
        {
            if (!guest::isPointer(address))
                return {};
            const std::string raw = guest::text(address, 64);
            std::string s;
            for (char c : raw)
                if (c >= 0x20 && c < 0x7F && !(c == ' ' && !s.empty() && s.back() == ' ')) // ("Blessed  Belt")
                    s += c;
            const size_t b = s.find_first_not_of("- "), e = s.find_last_not_of("- ");
            if (b == std::string::npos)
                return raw.empty() ? std::string() : "none";
            return s.substr(b, e - b + 1);
        }

        // What one frame shows: where the cursor is, and what is said there.
        struct View
        {
            std::string page;    // a new one is said before the focus, by its heading
            std::string heading;
            std::string place;   // the row or entry: another one is a move
            std::string label;   // "Hair"
            std::string value;   // "Crew Cut": alone when it changes under the cursor
            colors::Shade shade; // ... when it is a colour
            std::string detail;  // more of the game's words, behind the rest
            std::string about;   // our description
            bool moved = false;  // ... and it belongs to what the cursor moves over: not a row's present value, for the context key only
            uint32_t record = 0; // a saved character's name: about is made from its record, when it is needed
            std::string typed;   // Name Entry: the name so far
            std::string prompt;  // the page's instruction ("Select a character to edit.")
            bool item = false;   // the cursor is on an item of an open list of parts, which the model tries on
            std::string gauges[2];
            float markers[2] = {0, 0}; // where the gauges' markers are: they slide
        };

        // The selected row of a page or list, by its column.
        struct Row
        {
            uint32_t task = 0, kind = 0;
            std::string label;
        };

        struct Tasks
        {
            uint32_t editor = 0, menu = 0, characters = 0, chooser = 0, dialog = 0, page = 0, pageKind = 0, partList = 0,
                     voiceList = 0, faceList = 0, palette = 0, nameEntry = 0, nameCursor = 0, colourEdit = 0;
            Row row, entry; // the page's, the open list's
            int gauge[2] = {-99, -99};
            float marker[2] = {0, 0};
        };

        constexpr float kRowX = 261.0f;
        constexpr char kBox[] = "box"; // View::page of a question or a message over a page

        Tasks find()
        {
            Tasks t;
            for (const uint32_t a : guest::tasks())
            {
                const uint32_t kind = u32(a + 0x4C);
                switch (kind)
                {
                case kEditor: t.editor = a; break;
                case kMenu: t.menu = a; break;
                case kCharacters: t.characters = a; break;
                case kChooser: t.chooser = a; break;
                case kDialog: t.dialog = a; break;
                case kParts: case kColours: case kFace: case kFinish: t.page = a, t.pageKind = kind; break;
                case kPartList: t.partList = a; break;
                case kVoiceList: t.voiceList = a; break;
                case kFaceList: t.faceList = a; break;
                case kPalette: t.palette = a; break;
                case kNameEntry: t.nameEntry = a; break;
                case kNameCursor: t.nameCursor = a; break;
                case kColourEdit: t.colourEdit = a; break;
                case kPartRow: case kColourRow: case kEntry:
                    if (u8(a + 0x52) == 1)
                    {
                        Row &r = near(f32(a + 0x64), kRowX, 4.0f) ? t.row : t.entry;
                        r.task = a;
                        r.kind = kind;
                        r.label = plain(u32(a + 0x5C));
                    }
                    break;
                case kSprite:
                    // The gauges' markers: the upper one at y 390, the lower at 402, x 126 in the middle, 17.6 a step.
                    // (A third with their picture, at 125.5, 400, is the line between them.)
                    if (u32(a + 0x68) == 0xC)
                    {
                        const float x = f32(a + 0x70), y = f32(a + 0x74);
                        const bool upper = near(y, 390.0f, 3.0f), lower = near(y, 402.0f, 1.5f);
                        if ((upper || lower) && x > 30.0f && x < 225.0f)
                        {
                            t.gauge[lower ? 1 : 0] = static_cast<int>(std::lround((x - 126.0f) / 17.6f));
                            t.marker[lower ? 1 : 0] = x;
                        }
                    }
                    break;
                default: break;
                }
            }
            return t;
        }

        // The gauges under the model, which the clothes move. They are pictures, without a name: the upper, from a red plus
        // to a blue minus, is the alignment, good to evil; the lower, from a red sun to a blue moon, the temperament,
        // lively to quiet (docs/GAME.md).
        std::string gaugeWords(int which, int step)
        {
            static const char *const ends[2][2] = {{"good", "evil"}, {"lively", "quiet"}};
            if (step < -6 || step > 6)
                return {};
            const std::string name = which == 0 ? "Alignment: " : "Temperament: ";
            if (step == 0)
                return name + (which == 0 ? "neutral." : "balanced.");
            const int far = std::abs(step);
            return name + (far == 1 ? "slightly " : far >= 4 ? "strongly " : "") + ends[which][step > 0 ? 1 : 0] + ".";
        }

        const Drawn *drawnAt(const std::vector<Drawn> &drawn, float x, float y, float byX, float byY)
        {
            for (const Drawn &d : drawn)
                if (d.font >= 0 && near(d.x, x, byX) && near(d.y, y, byY))
                    return &d;
            return nullptr;
        }

        // A colour and its numbers, the palette's column and row: "light yellow, 11, 17".
        void setColour(View &v, const colors::Shade &shade, bool skin)
        {
            v.shade = shade;
            v.value = colors::named(shade.rgb, skin) + (shade.column == 0 ? "" : ", " + std::to_string(shade.column) + ", " + std::to_string(shade.row));
        }

        // A colour task's.
        void colour(uint32_t task, bool skin, View &v)
        {
            if (!guest::isPointer(task))
                return;
            if (u32(task + 0xC8) == 0)
            {
                v.value = "none"; // nothing worn there to colour
                return;
            }
            int column = 0, row = 0; // "05,20"
            if (std::sscanf(plain(u32(task + 0x5C)).c_str(), "%d,%d", &column, &row) != 2)
                column = row = 0;
            setColour(v, {u32(task + 0xC4), column, row}, skin);
        }

        // A row of colours has two for some things (a ponytail's hair and its tie). The screen then numbers the row by the one under
        // the cursor: "Hair 1", "Hair 2". Up and Down go from one to the other before they leave the row.
        struct Swatch
        {
            uint32_t task = 0;
            std::string label;
            int which = -1; // 0 or 1 of two, -1 the only one
        };
        Swatch swatch(const Row &row)
        {
            const uint32_t many = u8(row.task + 0xCC), on = u8(row.task + 0xCD);
            if (many != 2 || on > 1)
                return {u32(row.task + 0xC4), row.label};
            return {u32(row.task + 0xC4 + 4 * on), row.label + " " + std::to_string(on + 1), static_cast<int>(on)};
        }

        // ---- Name Entry

        std::string keyName(float x, float y)
        {
            if (x > 450.0f)
                return y < 222.0f ? "Space" : y < 266.0f ? "Backspace" : "Enter";
            static const char *const rows[] = {"ABCDEFGHIJK", "LMNOPQRSTUV", "WXYZ&!?.-:'", "1234567890\x01"};
            const int column = static_cast<int>(std::lround((x - 61.0f) / 34.0f)),
                      row = static_cast<int>(std::lround((y - 203.0f) / 37.0f));
            if (column < 0 || column > 10 || row < 0 || row > 3)
                return {};
            switch (const char c = rows[row][column])
            {
            case '&': return "ampersand";
            case '!': return "exclamation mark";
            case '?': return "question mark";
            case '.': return "period";
            case '-': return "dash";
            case ':': return "colon";
            case '\'': return "apostrophe";
            case '\x01': return "music note";
            default: return std::string(1, c);
            }
        }

        // The name typed so far: a chain of letters, each with its character at +0x60 and the next one at +0x64. It ends at
        // the one to fill next (+0x58 of the name): those after it may hold a space that was never typed, as an erased
        // letter becomes one. A full name's last letter is also the one to fill next.
        std::string typedName(uint32_t entry)
        {
            std::string s;
            const uint32_t name = u32(entry + 0x58), next = u32(name + 0x58);
            uint32_t t = u32(name + 0x5C);
            for (int n = 0; n < 16 && guest::isPointer(t); ++n, t = u32(t + 0x64))
            {
                const uint32_t c = u32(t + 0x60);
                if (c >= 0x20 && c < 0x7F && (t != next || c != ' '))
                    s += static_cast<char>(c);
                if (t == next)
                    break;
            }
            return s;
        }

        // As it is said: a space at the end is heard only as a word ("HERO space").
        std::string sayName(const std::string &name)
        {
            const size_t e = name.find_last_not_of(' ') + 1; // 0 when there is nothing else
            std::string s = name.substr(0, e);
            for (size_t n = e; n < name.size(); ++n)
                s += s.empty() ? "space" : " space";
            return s.empty() ? "empty" : s;
        }

        // ---- the pages

        // Choosing the gender and the job: text alone, at the left under the model.
        constexpr const char *kJobs[] = {"BARBARIAN", "MONK",  "THIEF",    "DANCER", "SAINT",   "NINJA",       "GLADIATOR",
                                     "PIRATE",    "SAGE",  "ASSASSIN", "KNIGHT", "SAMURAI", "SWORD MASTER"};

        Result chooser(const std::vector<Drawn> &drawn, View &v)
        {
            const Drawn *question = nullptr;
            bool dialog = false;
            std::string words, chosen, answer;
            for (const Drawn &d : drawn)
            {
                if (d.font == 1 && near(d.y, 28.0f, 4.0f))
                    question = &d;
                if (d.font != 0)
                    continue;
                const bool choice = d.text == "Yes" || d.text == "No";
                dialog = dialog || choice;
                if (choice && d.selected)
                    answer = d.text;
                if (near(d.y, 252.0f, 4.0f))
                    chosen += " " + d.text;
                if (near(d.x, 48.0f, 4.0f) && d.y > 280.0f)
                    words += (words.empty() ? "" : " ") + d.text;
            }
            if (question == nullptr)
                return Result::Off;
            if (dialog) // "Character gender and job are as follows:", which are drawn half a second after it
            {
                if (chosen.empty() || answer.empty())
                    return Result::Wait;
                v.page = "confirm";
                v.heading = question->text + chosen + ". " + words;
                v.place = v.label = answer;
                return Result::Reading;
            }
            if (words.empty())
                return Result::Wait;
            v.page = v.heading = question->text;
            v.place = v.label = words;
            for (const char *job : kJobs)
                if (const size_t n = std::strlen(job); words.compare(0, n, job) == 0 && words.size() > n + 1)
                {
                    v.label = job;
                    v.detail = words.substr(n + 1);
                }
            return Result::Reading;
        }

        // A question over a page ("Character will be deleted. ... Is this OK?"): its words and the answer selected, from its
        // task. (On the screen, the row behind it can blink as the answer does, and then neither was said.)
        Result question(uint32_t task, const std::vector<Drawn> &drawn, View &v)
        {
            // Its task is there a moment before its words, and stays a moment after them.
            if (std::none_of(drawn.begin(), drawn.end(), [](const Drawn &d) { return d.text == "Yes" || d.text == "OK"; }))
                return Result::Wait;
            const uint32_t text = u32(task + 0xC4), answer = u32(task + 0x130);
            if (!guest::isPointer(text) || answer > 3)
                return Result::Off;
            std::string words;
            for (char c : guest::text(text, 400))
                if (const char p = c == '\n' ? ' ' : c; p != ' ' || (!words.empty() && words.back() != ' '))
                    words += p;
            v.page = kBox;
            v.place = v.label = words;
            v.value = plain(u32(task + 0xF8 + 4 * answer));
            return words.empty() || v.value.empty() ? Result::Off : Result::Reading;
        }

        // The memory card's messages and questions, in a box between the first page's menu and its characters. Name
        // Entry's question is in the same place.
        Result cardBox(const std::vector<Drawn> &drawn, View &v)
        {
            std::string words, answer;
            bool choice = false;
            for (const Drawn &d : drawn)
            {
                if (d.font != 0 || d.x < 150.0f || d.x > 360.0f || d.y < 130.0f || d.y > 310.0f)
                    continue;
                if (d.text == "Yes" || d.text == "No")
                {
                    choice = true;
                    if (d.selected)
                        answer = d.text;
                }
                else if (d.text.compare(0, 11, "MEMORY CARD") == 0)
                    v.heading = d.text;
                else
                    words += (words.empty() ? "" : " ") + d.text;
            }
            if (words.empty())
                return Result::Off;
            v.page = kBox;
            v.place = v.label = words;
            v.value = answer;
            return choice && answer.empty() ? Result::Wait : Result::Reading; // its answer starts to blink a little later
        }

        // The first page: the menu at the left, the characters at the right. One of them has the cursor.
        Result frontPage(const Tasks &t, const std::vector<Drawn> &drawn, View &v)
        {
            if (const Result r = cardBox(drawn, v); r != Result::Off)
                return r;
            const bool menu = u8(t.menu + 0x50) == 1, characters = t.characters != 0 && u8(t.characters + 0x50) == 1;
            if (menu == characters)
                return Result::Wait; // between a question and the message after it
            const uint32_t list = menu ? t.menu : t.characters;
            const uint32_t index = u8(list + 0xA5), row = u32(list + 0x5C + 4 * index);
            if (index >= 16 || !guest::isPointer(row))
                return Result::Off;
            v.page = menu ? "menu" : "characters";
            v.heading = menu ? "MENU" : "CHARACTERS";
            v.label = plain(u32(row + 0x5C));
            v.place = std::to_string(index);
            for (const Drawn &d : drawn)
            {
                if (d.font == 1 && d.y < 90.0f)
                    v.prompt = d.text;
            }
            // The screen adds "FEMALE" and "SWORD MASTER" once the model is loaded, half a second later: they are in the
            // character's record, before the name.
            if (characters && v.label != "NO DATA")
            {
                const uint32_t name = u32(row + 0x5C), job = u8(name - 0x25);
                if (guest::isPointer(name) && job < std::size(kJobs))
                {
                    v.detail = std::string(u8(name - 0x26) == 1 ? "FEMALE " : "MALE ") + kJobs[job];
                    v.record = name;
                }
            }
            return v.label.empty() ? Result::Wait : Result::Reading;
        }

        Result nameEntry(const Tasks &t, View &v)
        {
            if (t.nameCursor == 0)
                return Result::Wait;
            v.page = v.heading = "NAME ENTRY";
            v.label = keyName(f32(t.nameCursor + 0x70), f32(t.nameCursor + 0x74));
            v.place = v.label;
            v.typed = typedName(t.nameEntry);
            return v.label.empty() ? Result::Wait : Result::Reading;
        }

        // What goes in a place of the body, where its name doesn't tell: "Upper Torso" is over "Mid Torso", not above it.
        std::string layer(int gender, const std::string &part)
        {
            struct Layer
            {
                const char *part, *men, *women; // women: nullptr when the same
            };
            static constexpr Layer kLayers[] = {
                {"Mask", "Worn over the eyes: glasses, eye patches and masks.", "Worn over the eyes or face: glasses and masks."},
                {"Chin", "On the face: beards, moustaches and a scar.", "On the face: face paint and half masks."},
                {"Lower Torso", "Inner layer of the body, next to the skin: undershirts, chain mail and a tattoo.",
                 "Inner layer of the body, next to the skin: tops, corsets and body suits."},
                {"Mid Torso", "Middle layer of the body: shirts, tunics and robes.", "Middle layer of the body: shirts, robes and dresses."},
                {"Upper Torso", "Outer layer of the body: vests, armor and coats.", nullptr},
                {"Arms", "Forearms and hands: gloves, bracelets and guards.", "Arms and hands: gloves, bracelets and guards."},
                {"Neck", "Around the neck: necklaces, scarves and capes.", nullptr},
                {"Waist", "Around the waist: belts, loincloths and hip armor.", nullptr},
                {"Lower Legs", "Inner layer of the legs, next to the skin: leggings and chain pants.",
                 "Inner layer of the legs, next to the skin: underwear, tights and close pants."},
                {"Upper Legs", "Outer layer of the legs: shorts and pants.", "Outer layer of the legs: skirts, hose and pants."},
                {"Shins", "Guards around the shins.", nullptr},
                {"Feet", "Shoes, boots and leg armor.", nullptr},
            };
            for (const Layer &l : kLayers)
                if (part == l.part)
                    return gender == 1 && l.women != nullptr ? l.women : l.men;
            return {};
        }

        // The thing worn in a place, which the Colors page doesn't show: the editor's pointers to the things' records, each beginning
        // with its number, in the order of kPlaces (docs/GAME.md, "What the editor's character wears").
        std::string wornNow(const std::string &part)
        {
            constexpr uint32_t kWornNow = 0x131A154;
            static constexpr const char *kPlaces[] = {"Head", "Face", "Hair", "Mask", "Chin", "Lower Torso", "Mid Torso", "Upper Torso", "Arms",
                                                      "Shoulders", "Neck", "Waist", "Lower Legs", "Upper Legs", "Shins", "Socks", "Feet"};
            for (uint32_t i = 0; i < std::size(kPlaces); ++i)
                if (const uint32_t thing = u32(kWornNow + 4 * i); part == kPlaces[i] && guest::isPointer(thing))
                    for (const PartNumber &p : kPartNumbers)
                        if (p.number == u16(thing) && part == p.part)
                            return p.name;
            return {};
        }

        // A row of the Colors page, for the context key: what is worn there, what this colour of it is on, and the layer.
        std::string aboutColour(int gender, const std::string &part, int which)
        {
            if (part == "All")
                return "One color for everything worn, the hair too.";
            const std::string name = wornNow(part);
            std::string words = name;
            if (which >= 0)
                for (const Portions &p : kPortions)
                    if (p.gender == gender && part == p.part && name == p.name)
                        words += std::string(": ") + p.words[which];
            words += words.empty() ? "" : ".";
            const std::string where = layer(gender, part);
            return words + (words.empty() || where.empty() ? "" : " ") + where;
        }

        Result editor(const Tasks &t, const std::vector<Drawn> &drawn, View &v)
        {
            const int gender = u8(t.editor + 0xA4) == 1 ? 1 : 0;
            // The tabs are pictures of shields: these are our names.
            v.page = v.heading = t.pageKind == kParts     ? "Equipment"
                                 : t.pageKind == kColours ? "Colors"
                                 : t.pageKind == kFace    ? "Face and voice"
                                                          : "Finish";
            // Its PROFILE panel, "SEX: FEMALE", "JOB: BARBARIAN", are labels: worded as in the list of characters.
            if (t.pageKind == kFinish)
                if (const uint32_t job = u8(t.editor + 0x5E); job < std::size(kJobs))
                    v.prompt = std::string(gender == 1 ? "FEMALE " : "MALE ") + kJobs[job];
            if (t.row.task == 0)
                return Result::Wait;
            for (int k = 0; k < 2; ++k)
                v.gauges[k] = gaugeWords(k, t.gauge[k]), v.markers[k] = t.marker[k];
            v.place = t.row.label;
            v.label = t.row.label;
            const bool skin = t.row.label == "Skin";
            if (t.partList != 0 || t.voiceList != 0)
            {
                if (t.entry.task == 0)
                    return Result::Wait;
                v.label = t.entry.label;
                v.place += " list " + std::to_string(u16((t.partList != 0 ? t.partList : t.voiceList) + 0xB4)) + v.label;
                v.item = t.partList != 0;
                if (v.item)
                    v.about = describe(gender, t.row.label, v.label), v.moved = true;
            }
            else if (t.faceList != 0)
            {
                const int number = u8(t.faceList + 0xB4) + 1;
                v.label = "Face " + std::to_string(number);
                v.place += " list " + v.label;
                v.about = describeFace(gender, number), v.moved = true;
            }
            else if (t.palette != 0 && u8(t.palette + kPaletteOpen) != 0 && t.row.kind == kColourRow)
            {
                const Swatch s = swatch(t.row);
                v.label = "Palette";
                v.place = s.label + " palette";
                colour(s.task, skin, v);
                if (t.pageKind == kColours)
                    v.about = aboutColour(gender, t.row.label, s.which);
            }
            else if (t.row.kind == kPartRow)
            {
                v.value = plain(u32(t.row.task + 0xC4));
                v.about = layer(gender, t.row.label);
                if (const std::string words = describe(gender, t.row.label, v.value); !words.empty())
                    v.about += (v.about.empty() ? "" : " ") + words;
            }
            else if (t.row.kind == kColourRow)
            {
                const Swatch s = swatch(t.row);
                v.place = v.label = s.label;
                colour(s.task, skin, v);
                if (t.pageKind == kColours)
                    v.about = aboutColour(gender, t.row.label, s.which);
            }
            else if (t.row.label == "Face")
            {
                if (const Drawn *d = drawnAt(drawn, 405.0f, 64.0f, 8.0f, 8.0f))
                {
                    const int number = std::atoi(d->text.c_str());
                    v.value = std::to_string(number);
                    v.about = describeFace(gender, number), v.moved = true;
                }
            }
            else if (t.row.label == "Voice")
            {
                if (const Drawn *d = drawnAt(drawn, 403.0f, 231.0f, 8.0f, 8.0f))
                    v.value = d->text;
            }
            return Result::Reading;
        }

        // A colour the game keeps as hue (0 to 6), saturation and value, as rgb, red low.
        uint32_t rgbOf(float h, float s, float v)
        {
            s = std::clamp(s, 0.0f, 1.0f), v = std::clamp(v, 0.0f, 1.0f);
            const auto part = [&](float offset) {
                const float k = std::fmod(std::fmod(offset + h, 6.0f) + 6.0f, 6.0f);
                return static_cast<uint32_t>(std::lround(255.0f * (v - v * s * std::clamp(std::min(k, 4.0f - k), 0.0f, 1.0f))));
            };
            return part(5.0f) | part(3.0f) << 8 | part(1.0f) << 16;
        }

        // ---- Standard Character Color Edit: a menu, then three colours (A, B, C) of a character's costume

        constexpr uint32_t kCostume = 0xC0F000; // the colours, 16 bytes each: hue (0 to 6, as in the palette's table), saturation, value, 1
        constexpr uint32_t kCostumeColumn = 0xC0F040, kCostumeRow = 0xC0F048; // where they are in the palette, 16 bits each
        constexpr uint32_t kPaletteShut = 0xC0F0DC;                           // 0 while the palette is open
        constexpr uint32_t kResting = 0x707070; // the colour of a row that is not selected; the selected one pulses

        colors::Shade costumeColour(uint32_t n)
        {
            const uint32_t at = kCostume + 16 * n;
            return {rgbOf(f32(at), f32(at + 4), f32(at + 8)), u16(kCostumeColumn + 2 * n), u16(kCostumeRow + 2 * n)};
        }

        Result colourEdit(const std::vector<Drawn> &drawn, View &v)
        {
            const auto chosen = [](const Drawn &d) { return (d.rgb & 0xFFFFFF) != kResting; };
            const Drawn *row = nullptr, *title = nullptr, *prompt = nullptr, *yes = nullptr, *answer = nullptr;
            std::string who;
            bool menu = false, editor = false;
            for (const Drawn &d : drawn)
            {
                if (d.text.compare(0, 11, "MEMORY CARD") == 0) // its box is over the menu, whose rows are still drawn
                {
                    std::vector<Drawn> box;
                    for (const Drawn &b : drawn)
                        if (b.text != "EDIT" && b.text != "SAVE" && b.text != "LOAD" && b.text != "EXIT")
                            box.push_back(b);
                    return cardBox(box, v);
                }
                if (d.font == 2 && d.y < 60.0f)
                    title = &d;
                if (d.font == 1 && d.y < 110.0f)
                    prompt = &d;
                if (d.font != 0)
                    continue;
                if (d.text == "Yes")
                    yes = &d;
                if ((d.text == "Yes" || d.text == "No") && chosen(d))
                    answer = &d;
                menu = menu || (d.text == "EXIT" && near(d.x, 296.0f, 8.0f));
                editor = editor || (d.text == "DEFAULT" && near(d.x, 391.0f, 8.0f));
                if (near(d.y, 381.0f, 3.0f) || near(d.y, 401.0f, 3.0f)) // "ZASALAMEL", "EDIT COLOR 1"
                    who += (who.empty() ? "" : ". ") + d.text;
                if (chosen(d) && ((d.x > 285.0f && d.x < 305.0f && d.y > 200.0f && d.y < 345.0f) ||
                                  (d.x > 385.0f && d.x < 440.0f && d.y < 300.0f)))
                    row = &d;
            }
            if (yes != nullptr)
            {
                std::vector<const Drawn *> lines;
                for (const Drawn &d : drawn)
                    if (d.font == 0 && near(d.x, yes->x - 114.0f, 8.0f) && d.y < yes->y && d.y > yes->y - 120.0f)
                        lines.push_back(&d);
                if (lines.empty())
                    return Result::Off;
                if (answer == nullptr)
                    return Result::Wait;
                std::sort(lines.begin(), lines.end(), [](const Drawn *a, const Drawn *b) { return a->y < b->y; });
                for (const Drawn *d : lines)
                    v.label += (v.label.empty() ? "" : " ") + d->text;
                v.page = kBox;
                v.place = v.label;
                v.value = answer->text;
                return Result::Reading;
            }
            if (!menu && !editor)
                return Result::Off;
            if (row == nullptr || (menu && title == nullptr) || (editor && who.empty()))
                return Result::Wait;
            v.page = menu ? "color menu" : "color editor";
            v.heading = menu ? title->text : who;
            v.prompt = menu && prompt != nullptr ? prompt->text : "";
            v.place = v.label = row->text;
            if (editor && v.label.size() == 1 && v.label[0] >= 'A' && v.label[0] <= 'C')
            {
                setColour(v, costumeColour(static_cast<uint32_t>(v.label[0] - 'A')), false);
                v.about = looks::colored(who, static_cast<size_t>(v.label[0] - 'A'));
                if (u32(kPaletteShut) == 0)
                    v.place += " palette", v.label = "Palette";
            }
            return Result::Reading;
        }

        // ---- what is said

        View g_last;          // what was said last
        View g_seen;          // the last frame's
        bool g_fresh = true;  // just come into the creator: its first page is said with its heading
        bool g_back = false;  // back from a dialog: the row again, without the page's heading
        bool g_tried = false; // another item is tried on: its gauges are to be said, the same as the last one's or not
        bool g_shut = false;  // the box said last has closed: the same question opened again is news
        int g_agree = 0;      // frames the view has stayed the same
        int g_waiting = 0;
        std::string g_page; // the last page that was not a box
        std::string g_row;  // and its row: the same one after the box is no news, and can wait for another box
        View g_now;             // this frame's, when it is read here
        bool g_reading = false;
        std::string g_typed, g_prompt, g_saidTyped, g_saidPrompt, g_saidGauges[2];
        float g_markers[2] = {0, 0};
        int g_typedAgree = 0, g_promptAgree = 0, g_gaugeAgree = 0;
        constexpr int kStable = 2, kPromptStable = 12, kGaugeStable = 20, kMostWait = 90;
        constexpr int kAfterBox = 45; // the page shows for a moment between "Yes" and "Saving to memory card..."
        constexpr int kItemStable = 40; // an item moves the gauges about 23 frames after the cursor is on it

        // Counts the frames a text has been the same; true on the frame it reaches `need`.
        bool settled(const std::string &now, std::string &was, int &agree, int need)
        {
            agree = now == was ? agree + 1 : 1;
            was = now;
            return agree == need;
        }

        std::string describeRecord(uint32_t name);

        std::string aboutView(const View &v) { return v.record != 0 ? describeRecord(v.record) : v.about; }

        void speak(const View &v, std::vector<Say> &say)
        {
            const bool typing = v.page == "NAME ENTRY";
            g_shut = g_shut || (g_last.page == kBox && v.page != kBox);
            const int need = g_last.page == kBox && v.page != kBox && v.place + "|" + v.label == g_row ? kAfterBox : kStable;
            if (settled(v.page + "|" + v.label + "|" + v.value, g_seen.label, g_agree, need) || g_agree > need)
            {
                const bool page = g_fresh || v.page != (v.page == kBox ? g_last.page : g_page),
                           moved = page || g_back || (v.page == kBox && g_shut) || v.page != g_last.page || v.place != g_last.place;
                std::string first;
                if (page)
                {
                    const bool front = v.page == "menu" && (g_fresh || g_last.page != "characters");
                    first = front ? "CUSTOM CHARACTER CREATION" : v.heading;
                    if (!first.empty() && std::strchr(".!?", first.back()) == nullptr)
                        first += ".";
                    first += first.empty() ? "" : " ";
                    if (v.page != kBox)
                        g_saidPrompt.clear();
                    if (typing)
                    {
                        first += "Name: " + sayName(v.typed) + ". ";
                        g_saidTyped = v.typed;
                    }
                }
                if (moved)
                    first += v.label + (v.value.empty() ? "" : (v.page == kBox ? " " : ": ") + v.value);
                else if (v.value != g_last.value && !(v.page == kBox && v.value.empty()))
                    first = v.value.empty() ? "none" : v.value;
                if (!first.empty())
                {
                    // Not over the card's last message ("Save complete.") when the menu is back.
                    say.push_back({first, g_last.page != kBox || !g_last.value.empty() || v.page == kBox || g_fresh});
                    if (!v.detail.empty())
                        say.push_back({v.detail, false});
                    if (v.moved || v.record != 0)
                        if (const std::string words = aboutView(v); !words.empty())
                            say.push_back({words, false, v.record != 0 ? Kind::Character : Kind::Item});
                    g_tried = v.item && (g_tried || (v.place != g_last.place && g_last.page != kBox));
                    g_fresh = g_back = g_shut = false;
                    g_last = v;
                    if (v.page != kBox)
                        g_page = v.page, g_row = v.place + "|" + v.label;
                }
            }
            settled(v.prompt, g_prompt, g_promptAgree, kPromptStable);
            if (g_promptAgree >= kPromptStable && g_agree >= need && !v.prompt.empty() && v.prompt != g_saidPrompt) // after the page's heading
            {
                say.push_back({v.prompt, false});
                g_saidPrompt = v.prompt;
            }
            if (settled(v.typed, g_typed, g_typedAgree, kStable) && typing && v.typed != g_saidTyped)
            {
                say.push_back({sayName(v.typed), true}); // a letter typed or taken back
                g_saidTyped = v.typed;
            }
            // The gauges, behind the description: once on coming into the editor, then both for each item of a list, whether it
            // moved them or not (the player can't tell that it didn't), and elsewhere the one that has changed. Not while they
            // slide, nor the last item's when the cursor has just left it.
            const bool still = near(v.markers[0], g_markers[0], 0.1f) && near(v.markers[1], g_markers[1], 0.1f);
            g_gaugeAgree = still ? g_gaugeAgree + 1 : 1;
            std::string gauges;
            for (int k = 0; k < 2; ++k)
            {
                g_markers[k] = v.markers[k];
                if (g_gaugeAgree < kGaugeStable || g_agree < kItemStable || v.gauges[k].empty() ||
                    (v.gauges[k] == g_saidGauges[k] && !g_tried))
                    continue;
                gauges += (gauges.empty() ? "" : " ") + v.gauges[k];
                g_saidGauges[k] = v.gauges[k];
            }
            if (!gauges.empty())
            {
                say.push_back({gauges, false, Kind::Gauges});
                g_tried = false;
            }
        }

        // A colour taken from our list, until the game has gone to it.
        struct Taking
        {
            int frames = 0; // left to wait
            uint32_t cursor = 0;
            uint16_t column = 0, row = 0, from = 0, oldColumn = 0, oldRow = 0; // from: the column before it, where the game's step begins
            uint32_t rgb = 0;
        } g_taking;
        constexpr int kTakeWait = 30;

        // One colour, but for how the game's hue, saturation and value are rounded.
        bool sameColour(uint32_t a, uint32_t b)
        {
            for (int shift = 0; shift < 24; shift += 8)
                if (std::abs(static_cast<int>(a >> shift & 0xFF) - static_cast<int>(b >> shift & 0xFF)) > 3)
                    return false;
            return true;
        }

        // Whether it is still on its way there. The colour too: one that isn't in the palette can have the numbers already. The palette is open: frame().
        bool taking(const View &v)
        {
            if (g_taking.frames == 0)
                return false;
            if (v.shade.column == g_taking.column + 1 && v.shade.row == g_taking.row + 1 && sameColour(v.shade.rgb, g_taking.rgb))
                return g_taking.frames = 0, false;
            const uint16_t column = u16(g_taking.cursor), row = u16(g_taking.cursor + 2);
            const bool waits = column == g_taking.from && row == g_taking.row, there = column == g_taking.column && row == g_taking.row;
            if (!waits && !there) // the player has moved on already: what is there is read, and is theirs
                return g_taking.frames = 0, false;
            if (--g_taking.frames > 0)
                return true;
            if (waits) // the press didn't reach the game (the window has lost the focus, say): its cursor is where it shows it again
            {
                guest::write(g_taking.cursor, g_taking.oldColumn);
                guest::write(g_taking.cursor + 2, g_taking.oldRow);
            }
            return false;
        }

        // Another screen, or a dialog: where the cursor is is said again after it.
        void leave()
        {
            g_back = true;
            g_agree = g_typedAgree = g_promptAgree = 0;
        }
    }

    Palette palette(uint32_t scene)
    {
        Palette p;
        if ((scene != kScene && scene != kColourScene) || !guest::usaDisc())
            return p;
        const Tasks t = find();
        if (scene == kColourScene)
        {
            const uint32_t own = t.colourEdit != 0 && u32(t.colourEdit + 0x40) == 3 ? u32(t.colourEdit + 0x5C) : 0;
            const uint32_t table = guest::isPointer(own) ? u32(own + 0x50) : 0;
            if (!guest::isPointer(table))
                return p;
            p.cursor = own + 0x7C, p.width = u16(table + 8), p.height = u16(table + 0xA);
        }
        else
        {
            if (t.palette == 0 || u8(t.palette + kPaletteOpen) == 0 || t.row.kind != kColourRow)
                return p;
            p.cursor = t.palette + 0xEC, p.width = u8(t.palette + 0xF8), p.height = u8(t.palette + 0xF9);
            p.skin = t.row.label == "Skin";
        }
        p.open = p.width == 36 && p.height == 27; // the one palette.inc has
        return p;
    }

    void back() { leave(); }

    bool take(uint32_t scene, int column, int row, uint32_t rgb)
    {
        leave();
        const Palette p = palette(scene);
        if (!p.open || column < 1 || column > p.width || row < 1 || row > p.height)
            return false;
        Taking t;
        t.frames = kTakeWait, t.cursor = p.cursor, t.oldColumn = u16(p.cursor), t.oldRow = u16(p.cursor + 2);
        t.column = static_cast<uint16_t>(column - 1), t.row = static_cast<uint16_t>(row - 1), t.rgb = rgb;
        if (t.column == t.oldColumn && t.row == t.oldRow && sameColour(g_now.shade.rgb, rgb))
            return false;
        t.from = static_cast<uint16_t>((t.column + p.width - 1) % p.width); // (it goes round)
        g_taking = t;
        guest::write(p.cursor, t.from);
        guest::write(p.cursor + 2, t.row);
        return true;
    }

    std::string about(bool &wait)
    {
        if (!g_reading || g_now.page == kBox)
            return {};
        std::string out = aboutView(g_now);
        if (g_now.gauges[0].empty() && g_now.gauges[1].empty())
            wait = g_agree < kStable;
        else
            wait = g_gaugeAgree < kGaugeStable || g_agree < (g_now.item ? kItemStable : kStable);
        for (const std::string &gauge : g_now.gauges)
            out += (out.empty() || gauge.empty() ? "" : " ") + gauge;
        return out;
    }

    void arrive()
    {
        leave();
        g_fresh = true;
        g_last = {};
        g_page.clear(), g_row.clear();
        g_saidPrompt.clear(), g_saidTyped.clear();
        g_saidGauges[0].clear(), g_saidGauges[1].clear();
    }

    Result frame(uint32_t scene, const std::vector<Drawn> &drawn, std::vector<Say> &say)
    {
        g_reading = false;
        static bool hidden = false;
        if ((scene != kScene && scene != kColourScene) || !guest::usaDisc())
        {
            hidden = false;
            leave();
            g_fresh = true;
            g_saidGauges[0].clear(), g_saidGauges[1].clear();
            g_waiting = 0;
            g_taking = {};
            return Result::Off;
        }
        // The palette has gone before the game took the step (cancelled, or a save state loaded): its memory may be something else's by now.
        if (g_taking.frames != 0)
            if (const Palette p = palette(scene); !p.open || p.cursor != g_taking.cursor)
                g_taking = {};
        const Tasks t = find();
        // L3 hides the menu, and the screen goes quiet: say so, and when it is back, read it again.
        const bool hide = scene == kColourScene ? t.colourEdit != 0 && u32(t.colourEdit + 0x40) == 5 : u32(kMenuHidden) != 0;
        if (hide != hidden)
        {
            hidden = hide;
            if (hide)
                say.push_back({"Menu hidden. L3 brings it back.", true, Kind::Game});
            else
                arrive();
        }
        if (hidden)
        {
            g_reading = true;
            return Result::Reading;
        }
        View v;
        Result r = Result::Off;
        if (scene == kColourScene)
            r = colourEdit(drawn, v);
        else if (t.editor == 0)
            r = Result::Off;
        else if (t.chooser != 0)
            r = chooser(drawn, v);
        else if (t.dialog != 0 && t.nameEntry != 0) // "Register as NAME?": START has also drawn the cursor's letter after the name
        {
            r = cardBox(drawn, v);
            if (r == Result::Off)
                r = Result::Wait;
        }
        else if (t.dialog != 0)
            r = question(t.dialog, drawn, v);
        else if (t.nameEntry != 0)
            r = nameEntry(t, v);
        else if (t.page != 0)
            r = editor(t, drawn, v);
        else if (t.menu != 0)
            r = frontPage(t, drawn, v);
        g_waiting = r == Result::Wait ? g_waiting + 1 : 0;
        if (t.page == 0 && t.nameEntry == 0)
            g_saidGauges[0].clear(), g_saidGauges[1].clear(); // the next character's are not a change
        if (g_waiting > kMostWait)
            r = Result::Off; // it isn't coming: the general rules, rather than silence
        if (r == Result::Reading)
        {
            if (!taking(v))
                speak(v, say);
            g_now = v;
            g_reading = true;
        }
        else if (r == Result::Off)
            leave();
        return r;
    }

    std::string describe(int gender, const std::string &part, const std::string &name)
    {
        if (part == "All")
        {
            for (const Outfit &o : kOutfits)
                if (o.gender == gender && name == o.name)
                    return o.parts;
            return {};
        }
        const Look *first = gender == 1 ? std::begin(kFemale) : std::begin(kMale);
        const Look *last = gender == 1 ? std::end(kFemale) : std::end(kMale);
        for (const Look *l = first; l != last; ++l)
            if (part == l->part && name == l->name)
                return l->words;
        return {};
    }

    std::string describe(int number)
    {
        for (const PartNumber &p : kPartNumbers)
            if (p.number == number)
                return describe(number >= kFirstFemale ? 1 : 0, p.part, p.name);
        return {};
    }

    namespace
    {
        // A created character's record, from its name (docs/GAME.md, "A created character's record"; USA).
        constexpr uint32_t kRecord = 0x6F0, kRecords = 10;
        constexpr uint32_t kCardList[] = {0xC2DC00, 0xC32960}; // the first name of each card's, at the character select
        constexpr uint32_t kSkin = 0x5F0, kHair = 0x5E0;       // before the name: hue 0 to 6, saturation, value, 1
        struct Worn
        {
            const char *part;
            uint32_t colour; // before the name; 0: none
        };
        // In the order of the numbers of what is worn, 16 bits each, from 0x22 before the name; 0xFFFF for nothing.
        constexpr Worn kWorn[] = {
            {"Head", 0x550},      {"Face", 0},          {"Hair", kHair},       {"Mask", 0x460},  {"Chin", 0x410},
            {"Lower Torso", 0x3C0}, {"Mid Torso", 0x370}, {"Upper Torso", 0x320}, {"Arms", 0x2D0}, {"Shoulders", 0x280},
            {"Neck", 0x230},      {"Waist", 0xA0},      {"Lower Legs", 0x1E0}, {"Upper Legs", 0x190}, {"Shins", 0x140},
            {"Socks", 0x50},      {"Feet", 0xF0},
        };

        // In words, or "" for the colour of a place that was never given one.
        std::string recordColour(uint32_t at, bool skin = false)
        {
            const float h = f32(at), s = f32(at + 4), v = f32(at + 8);
            if (!std::isfinite(h) || std::fabs(h) > 100.0f || !std::isfinite(s) || !std::isfinite(v) ||
                (h == 3.0f && s == 0.7f && v == 0.85f))
                return {};
            return colors::brief(rgbOf(h, s, v), skin);
        }

        std::string capital(std::string s)
        {
            if (!s.empty() && s[0] >= 'a' && s[0] <= 'z')
                s[0] = static_cast<char>(s[0] - 'a' + 'A');
            return s;
        }

        std::string describeRecord(uint32_t name)
        {
            const int gender = u8(name - 0x26);
            const uint32_t job = u8(name - 0x25);
            if (gender > 1 || job >= std::size(kJobs))
                return {};
            std::string title = kJobs[job]; // "Sword Master"
            for (size_t i = 1; i < title.size(); ++i)
                if (title[i] != ' ' && title[i - 1] != ' ')
                    title[i] = static_cast<char>(title[i] - 'A' + 'a');
            std::string out = std::string(gender == 1 ? "Female " : "Male ") + title;
            if (const std::string skin = recordColour(name - kSkin, true); !skin.empty())
                out += " with " + skin + " skin";
            out += ".";

            const PartNumber *worn[std::size(kWorn)] = {};
            for (uint32_t i = 0; i < std::size(kWorn); ++i)
                for (const PartNumber &p : kPartNumbers)
                    if (p.number == u16(name - 0x22 + 2 * i) && std::strcmp(p.part, kWorn[i].part) == 0)
                        worn[i] = &p;
            // Hair, what is on the head and what covers the chest with the first sentence of their descriptions, which tells the most;
            // the rest by its names, a colour at a time: more would be very long.
            const auto full = [&](size_t i, const std::string &what) {
                const std::string colour = recordColour(name - kWorn[i].colour);
                const std::string words = firstSentence(describe(gender, worn[i]->part, worn[i]->name));
                out += " " + capital(colour + (colour.empty() ? "" : " ") + what) + (words.empty() ? "." : ": " + words);
                worn[i] = nullptr;
            };
            if (worn[2] != nullptr && std::strcmp(worn[2]->name, "Bald") == 0)
                out += " Bald.", worn[2] = nullptr;
            if (worn[2] != nullptr)
                full(2, "hair");
            if (worn[0] != nullptr)
                full(0, worn[0]->name);
            for (size_t i : {7, 6, 5}) // upper, mid, lower torso: the outermost
                if (worn[i] != nullptr)
                {
                    full(i, worn[i]->name);
                    break;
                }
            struct Group
            {
                std::string colour;
                std::vector<std::string> names;
            };
            std::vector<Group> colours; // the things of each together
            for (size_t i = 0; i < std::size(kWorn); ++i)
            {
                if (worn[i] == nullptr || kWorn[i].colour == 0)
                    continue;
                const std::string colour = recordColour(name - kWorn[i].colour);
                auto c = std::find_if(colours.begin(), colours.end(), [&](const Group &g) { return g.colour == colour; });
                if (c == colours.end())
                    c = colours.insert(c, {colour, {}});
                c->names.push_back(worn[i]->name);
            }
            for (const Group &g : colours)
            {
                const std::vector<std::string> &names = g.names;
                out += g.colour.empty() ? " Also: " : " In " + g.colour + ": ";
                for (size_t i = 0; i < names.size(); ++i)
                    out += (i == 0 ? "" : i + 1 == names.size() ? " and " : ", ") + names[i];
                out += ".";
            }
            if (worn[1] != nullptr)
                if (const std::string face = describeFace(gender, std::atoi(worn[1]->name)); !face.empty())
                    out += " Face: " + firstSentence(face);
            return out;
        }
    }

    std::string cardCharacter(int card, const std::string &row)
    {
        const size_t colon = row.find(": ");
        if (!guest::usaDisc() || card < 0 || card > 1 || colon == std::string::npos || colon == 0)
            return {};
        const int number = std::atoi(row.c_str());
        const std::string who = row.substr(colon + 2);
        if (number < 1 || number > static_cast<int>(kRecords))
            return {};
        const uint32_t name = kCardList[card] + (static_cast<uint32_t>(number) - 1) * kRecord;
        return guest::text(name, 13) == who ? describeRecord(name) : std::string();
    }
}
