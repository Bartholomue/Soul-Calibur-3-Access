#include "colors.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <map>
#include <utility>
#include <vector>

namespace sc3a::colors
{
    namespace
    {
        constexpr int kColumns = 36, kRows = 27, kPalest = 14, kFull = 19; // the rows of the palest colours and of the pure ones
        constexpr uint32_t kPalette[] = {
#include "palette.inc"
        };
        static_assert(std::size(kPalette) == kColumns * kRows);

        float high(uint32_t c) { return static_cast<float>(std::max({c & 0xFF, c >> 8 & 0xFF, c >> 16 & 0xFF})) / 255.0f; }
        float low(uint32_t c) { return static_cast<float>(std::min({c & 0xFF, c >> 8 & 0xFF, c >> 16 & 0xFF})) / 255.0f; }
        float chroma(uint32_t c) { return high(c) - low(c); }
        float round360(float h) { return std::fmod(std::fmod(h, 360.0f) + 360.0f, 360.0f); }

        float hueOf(uint32_t c) // in degrees; of a gray 0
        {
            const float r = static_cast<float>(c & 0xFF) / 255.0f, g = static_cast<float>(c >> 8 & 0xFF) / 255.0f, b = static_cast<float>(c >> 16 & 0xFF) / 255.0f;
            const float most = high(c), by = chroma(c);
            if (by <= 0.0f)
                return 0.0f;
            return round360(60.0f * (most == r ? (g - b) / by : most == g ? 2.0f + (b - r) / by : 4.0f + (r - g) / by));
        }

        int away(uint32_t a, uint32_t b) // how far two colours are from each other
        {
            int sum = 0;
            for (int shift = 0; shift < 24; shift += 8)
            {
                const int by = static_cast<int>(a >> shift & 0xFF) - static_cast<int>(b >> shift & 0xFF);
                sum += by * by;
            }
            return sum;
        }

        // ---- a name for each place of the palette

        // What the 35 hues are called, from column 2 on: the light, strong tones (pale red is salmon), the dark ones and the muted ones have
        // words of their own where people use one. An empty one: the hue's own.
        struct Hue
        {
            const char *name, *light, *dark, *beige;
        };
        constexpr Hue kHues[kColumns - 1] = {
            {"red", "salmon", "", ""},
            {"scarlet", "coral", "", ""},
            {"orange red", "peach pink", "rust brown", "pinkish beige"},
            {"red orange", "peach", "chestnut brown", "peach beige"},
            {"orange", "apricot", "brown", "beige"},
            {"tangerine", "", "caramel brown", "sandy beige"},
            {"amber", "", "bronze brown", "golden beige"},
            {"golden yellow", "", "mustard brown", "yellowish beige"},
            {"sunflower yellow", "", "golden olive", ""},
            {"yellow", "", "olive", ""},
            {"lemon yellow", "", "green olive", ""},
            {"yellow green", "", "", ""},
            {"lime green", "", "", ""},
            {"grass green", "", "", ""},
            {"green", "", "", ""},
            {"emerald green", "", "", ""},
            {"sea green", "", "", ""},
            {"turquoise", "", "", ""},
            {"cyan", "", "teal", ""},
            {"sky blue", "", "peacock blue", ""},
            {"azure blue", "", "", ""},
            {"cobalt blue", "", "", ""},
            {"royal blue", "", "", ""},
            {"blue", "", "", ""},
            {"ultramarine blue", "", "", ""},
            {"indigo", "", "", ""},
            {"blue violet", "", "", ""},
            {"violet", "", "", ""},
            {"purple", "", "", ""},
            {"grape purple", "", "", ""},
            {"magenta", "", "", ""},
            {"fuchsia", "", "", ""},
            {"orchid", "", "", ""},
            {"pink", "", "wine red", ""},
            {"rose", "", "", ""},
        };

        // The colours of the list in its order, each group from its plainest on.
        struct Listed
        {
            const char *name, *group;
        };
        constexpr Listed kListed[] = {
            {"red", "Red"}, {"scarlet", "Red"}, {"wine red", "Red"},
            {"orange", "Orange"}, {"tangerine", "Orange"}, {"amber", "Orange"}, {"red orange", "Orange"}, {"orange red", "Orange"}, {"apricot", "Orange"}, {"peach", "Orange"},
            {"yellow", "Yellow"}, {"lemon yellow", "Yellow"}, {"sunflower yellow", "Yellow"}, {"golden yellow", "Yellow"}, {"olive", "Yellow"}, {"golden olive", "Yellow"}, {"green olive", "Yellow"},
            {"green", "Green"}, {"emerald green", "Green"}, {"sea green", "Green"}, {"grass green", "Green"}, {"lime green", "Green"}, {"yellow green", "Green"},
            {"cyan", "Cyan"}, {"turquoise", "Cyan"}, {"teal", "Cyan"},
            {"blue", "Blue"}, {"royal blue", "Blue"}, {"cobalt blue", "Blue"}, {"azure blue", "Blue"}, {"sky blue", "Blue"}, {"peacock blue", "Blue"}, {"ultramarine blue", "Blue"},
            {"purple", "Purple"}, {"grape purple", "Purple"}, {"violet", "Purple"}, {"blue violet", "Purple"}, {"indigo", "Purple"},
            {"pink", "Pink"}, {"rose", "Pink"}, {"salmon", "Pink"}, {"coral", "Pink"}, {"peach pink", "Pink"}, {"orchid", "Pink"}, {"fuchsia", "Pink"}, {"magenta", "Pink"},
            {"brown", "Brown"}, {"chestnut brown", "Brown"}, {"rust brown", "Brown"}, {"caramel brown", "Brown"}, {"bronze brown", "Brown"}, {"mustard brown", "Brown"},
            {"beige", "Brown"}, {"sandy beige", "Brown"}, {"golden beige", "Brown"}, {"yellowish beige", "Brown"}, {"peach beige", "Brown"}, {"pinkish beige", "Brown"},
            {"gray", "Gray"}, {"white", "Gray"}, {"black", "Gray"}};
        // On the skin these come first, from light to dark.
        constexpr const char *kSkinTones[] = {"white", "very pale", "pale", "fair", "light tan", "tan", "deep tan", "light brown", "brown", "dark brown", "very dark brown"};

        struct Label
        {
            std::string colour; // what the list goes by: "red"
            std::string name;   // all of it: "dark red"
            float order = 0.0f; // among the shades of its colour, from dark to light
        };

        float light(uint32_t c) { return (high(c) + low(c)) / 2.0f; }

        Label grayLabel(float value, bool first) // first: the pure black
        {
            const char *name = first             ? "black"
                               : value < 0.085f  ? "off-black"
                               : value < 0.12f   ? "blackish gray"
                               : value < 0.19f   ? "very dark gray"
                               : value < 0.27f   ? "dark gray"
                               : value < 0.36f   ? "medium dark gray"
                               : value < 0.49f   ? "gray"
                               : value < 0.595f  ? "medium light gray"
                               : value < 0.72f   ? "light gray"
                               : value < 0.84f   ? "very light gray"
                               : value < 0.91f   ? "pale gray"
                               : value < 0.995f  ? "off-white"
                                                 : "white";
            return {value < 0.085f ? "black" : value < 0.91f ? "gray" : "white", name, value};
        }

        // Of a place, from 0. Rows 0 to 12 are the palette's muted half, from nearly black to nearly white; 13 to 26 its strong one, from
        // pale through the full colour, 18, to nearly black.
        Label labelAt(int column, int row)
        {
            const uint32_t c = kPalette[row * kColumns + column];
            if (column == 0)
                return grayLabel(high(c), high(c) == 0.0f);
            const Hue &hue = kHues[column - 1];
            const auto own = [&](const char *word) { return std::string(word[0] != 0 ? word : hue.name); };
            const bool brown = hue.beige[0] != 0, olive = column >= 9 && column <= 11;
            if (row == 0)
                return {"black", std::string(hue.name) + "-tinted black", 1.0f + static_cast<float>(column)};
            if (row < kPalest - 1)
            {
                const float l = light(c);
                const bool beige = brown && l >= 0.45f;
                const std::string colour = beige ? own(hue.beige) : brown || high(c) < (olive ? 0.74f : 0.62f) ? own(hue.dark) : hue.light[0] != 0 && low(c) > 0.45f ? own(hue.light) : hue.name;
                constexpr const char *kMuted[] = {"blackish ", "very dark ", "dark ", "medium dark ", "deep ", "", "medium light ", "light ", "very light ", "pale ", "very pale ", "whitish "};
                return {colour, kMuted[row - 1] + std::string(beige ? "" : "muted ") + colour, l};
            }
            constexpr const char *kStrong[] = {"very pale ", "pale ", "very light ", "light ", "bright ", "", "strong ", "rich ", "deep ", "medium dark ", "dark ", "very dark ", "blackish ", "near-black "};
            constexpr const char *kDark[] = {"rich ", "", "medium dark ", "dark ", "very dark ", "blackish "}; // the words for the dark, from row 21 on
            constexpr const char *kLight[] = {"very pale ", "pale ", ""};
            const int step = row - (kPalest - 1);
            if (hue.dark[0] != 0 && step >= (brown || olive ? 8 : 9))
                return {hue.dark, kDark[step - 8] + std::string(hue.dark), light(c)};
            if (hue.light[0] != 0 && step < 3)
                return {hue.light, kLight[step] + std::string(hue.light), light(c)};
            return {hue.name, kStrong[step] + std::string(hue.name), light(c)};
        }

        // Which of kHues a hue is, in degrees.
        size_t hueAt(float h)
        {
            size_t hue = 0;
            const auto off = [&](size_t i) { return std::fabs(round360(hueOf(kPalette[(kFull - 1) * kColumns + i + 1]) - h + 180.0f) - 180.0f); };
            for (size_t i = 1; i < std::size(kHues); ++i)
                if (off(i) < off(hue))
                    hue = i;
            return hue;
        }

        // The place of a colour, or of the one most like it: of its own hue, unless it is closest to a gray. (By the distance alone a dark
        // brown was a scarlet.)
        size_t nearest(uint32_t c)
        {
            const auto best = [&](size_t from, size_t step) {
                size_t at = from;
                for (size_t i = from; i < std::size(kPalette); i += step)
                    if (away(kPalette[i], c) < away(kPalette[at], c))
                        at = i;
                return at;
            };
            const size_t any = best(0, 1);
            return kPalette[any] == c || any % kColumns == 0 ? any : best(hueAt(hueOf(c)) + 1, kColumns);
        }

        // What the body shows of a colour. Measured on screenshots of 30 skin colours (2026-12-12), white at 0.64.
        uint32_t onBody(uint32_t c)
        {
            const float r = static_cast<float>(c & 0xFF) / 255.0f, g = static_cast<float>(c >> 8 & 0xFF) / 255.0f, b = static_cast<float>(c >> 16 & 0xFF) / 255.0f;
            const auto part = [](float v) { return static_cast<uint32_t>(std::lround(255.0f * std::min(1.0f, v / 0.64f))); };
            return part(0.416f * r - 0.043f * g + 0.042f * b + 0.192f) | part(0.104f * r + 0.223f * g + 0.046f * b + 0.233f) << 8 |
                   part(0.095f * r - 0.046f * g + 0.302f * b + 0.242f) << 16;
        }

        // The same place as a skin: a person's skin has its tone and what it leans to ("golden light tan"), any other the name of the colour it is.
        Label skinLabelAt(int column, int row)
        {
            const uint32_t c = onBody(kPalette[row * kColumns + column]);
            const float l = light(c), strong = chroma(c), h = hueOf(c);
            if (l > 0.93f && strong < 0.06f)
                return {"white", "white", l};
            if (strong < 0.035f)
                return grayLabel(high(c), false);
            if (h > 66.0f && h < 335.0f)
            {
                const char *shade = l < 0.37f   ? "blackish "
                                    : l < 0.40f ? "very dark "
                                    : l < 0.44f ? "dark "
                                    : l < 0.48f ? "medium dark "
                                    : l < 0.53f ? "deep "
                                    : l < 0.58f ? ""
                                    : l < 0.64f ? "medium light "
                                    : l < 0.70f ? "light "
                                    : l < 0.76f ? "very light "
                                    : l < 0.82f ? "pale "
                                    : l < 0.88f ? "very pale "
                                                : "whitish ";
                const std::string called = kHues[hueAt(h)].name;
                return {called, shade + (strong < 0.10f ? called + "-tinted gray" : (strong < 0.20f ? "muted " : strong < 0.36f ? "" : "strong ") + called), l};
            }
            const char *tone = kSkinTones[l > 0.88f ? 1 : l > 0.82f ? 2 : l > 0.76f ? 3 : l > 0.70f ? 4 : l > 0.64f ? 5 : l > 0.59f ? 6 : l > 0.55f ? 7 : l > 0.51f ? 8 : l > 0.465f ? 9 : 10];
            const int leans = h >= 335.0f && h < 354.0f ? 0 : h >= 354.0f || h < 4.0f ? 1 : h < 12.0f ? 2 : h < 22.0f ? 3 : h < 32.0f ? 4 : h < 42.0f ? 5 : h < 50.0f ? 6 : h < 58.0f ? 7 : 8;
            constexpr const char *kLeans[] = {"pinkish ", "rosy ", "reddish ", "coppery ", "warm ", "golden ", "honey ", "yellowish ", "greenish "};
            const int much = strong < 0.105f ? 0 : strong < 0.15f ? 1 : strong < 0.30f ? 2 : 3;
            constexpr const char *kMuch[] = {"faintly ", "slightly ", "", "strongly "};
            return {tone, std::string(kMuch[much]) + kLeans[leans] + tone, static_cast<float>(10 * leans + much) + l};
        }

        // For a description: the colour, with how light it is at most: one word, and "very" before it. A skin tone's is the tone alone.
        std::string briefOf(const Label &l, bool skin)
        {
            if (skin && std::find(std::begin(kSkinTones), std::end(kSkinTones), l.colour) != std::end(kSkinTones))
                return l.colour;
            const auto has = [&](const char *word) { return l.name.find(word) != std::string::npos; };
            if (l.colour == "black" || l.colour == "white")
                return l.colour;
            const std::string colour = has("-tinted gray") ? "gray" : l.colour;
            const std::string very = has("very ") || has("blackish ") || has("near-black ") || has("whitish ") || (colour == "gray" && has("pale ")) ? "very " : "";
            if (has("dark ") || has("blackish ") || has("near-black "))
                return very + "dark " + colour;
            if (has("pale ") || has("whitish "))
                return very + (colour == "gray" ? "light " : "pale ") + colour;
            return has("light ") && !has("medium light ") ? very + "light " + colour : colour;
        }

        // ---- the list's colours, each with its shades

        struct Entry
        {
            size_t place; // in kPalette
            std::string name, plain; // with its letter, if it has one, and without
        };
        struct Colour
        {
            std::string name;
            const char *group = "Others"; // (none: tests/creator_test.cpp)
            std::vector<Entry> shades;    // from dark to light; a skin tone's by what they lean to
            size_t typical = 0;
        };
        struct Names
        {
            std::vector<Colour> colours;
            std::string brief[kColumns * kRows], full[kColumns * kRows]; // for a description; with a letter where it takes one
        };

        std::string letterOf(size_t n) { return (n < 26 ? std::string() : letterOf(n / 26 - 1)) + static_cast<char>('A' + n % 26); }

        // The shade that a colour is come to in: the one that has its name alone ("red"), or else the strongest; a skin tone's the one closest to all the others.
        size_t typicalOf(const Colour &n, bool tone)
        {
            size_t best = 0;
            float most = -1e9f;
            std::vector<size_t> alone;
            for (size_t i = 0; i < n.shades.size(); ++i)
                if (n.shades[i].plain == n.name)
                    alone.push_back(i);
            if (!alone.empty())
                return alone[alone.size() / 2];
            for (size_t i = 0; i < n.shades.size(); ++i)
            {
                const uint32_t c = kPalette[n.shades[i].place];
                float score = tone ? 0.0f : chroma(c);
                for (const Entry &other : n.shades)
                    score -= tone ? static_cast<float>(away(onBody(c), onBody(kPalette[other.place]))) : 0.0f;
                if (score > most)
                    most = score, best = i;
            }
            return best;
        }

        // Made once. Where several places have the same name after all, letters tell them apart, A the darkest.
        const Names &names(bool skin)
        {
            static Names both[2];
            Names &out = both[skin ? 1 : 0];
            if (!out.colours.empty())
                return out;
            std::map<std::string, std::vector<std::pair<Label, size_t>>> byColour;
            for (size_t i = 0; i < std::size(kPalette); ++i)
            {
                const int column = static_cast<int>(i % kColumns), row = static_cast<int>(i / kColumns);
                const Label l = skin ? skinLabelAt(column, row) : labelAt(column, row);
                out.brief[i] = briefOf(l, skin);
                out.full[i] = l.name;
                byColour[l.colour].push_back({l, i});
            }
            for (auto &[name, all] : byColour)
            {
                std::stable_sort(all.begin(), all.end(), [](const auto &a, const auto &b) { return a.first.order < b.first.order; });
                std::map<std::string, size_t> many, met;
                for (const auto &one : all)
                    ++many[one.first.name];
                Colour colour;
                colour.name = name;
                for (const auto &[label, place] : all)
                {
                    if (many[label.name] > 1)
                        out.full[place] += " (" + letterOf(met[label.name]++) + ")";
                    colour.shades.push_back({place, out.full[place], label.name});
                }
                out.colours.push_back(colour);
            }
            // In the list's order.
            std::vector<Colour> sorted;
            const auto take = [&](const char *name, const char *group, bool tone) {
                for (Colour &c : out.colours)
                    if (c.name == name && !c.shades.empty())
                    {
                        c.group = group;
                        c.typical = typicalOf(c, tone);
                        sorted.push_back(c);
                        c.shades.clear();
                    }
            };
            if (skin)
                for (const char *tone : kSkinTones)
                    take(tone, "Skin tones", true);
            for (const Listed &l : kListed)
                take(l.name, l.group, false);
            for (const Colour &c : out.colours)
                if (!c.shades.empty())
                    sorted.push_back(c);
            out.colours = sorted;
            return out;
        }

        // ---- the list

        bool g_skin = false;
        size_t g_name = 0, g_shade = 0;

        std::string words()
        {
            const Entry &s = names(g_skin).colours[g_name].shades[g_shade];
            return s.name + ", " + std::to_string(s.place % kColumns + 1) + ", " + std::to_string(s.place / kColumns + 1);
        }

        void stepName(int step)
        {
            const size_t count = names(g_skin).colours.size();
            g_name = (g_name + (step < 0 ? count - 1 : 1)) % count;
            g_shade = names(g_skin).colours[g_name].typical;
        }
    }

    std::string brief(uint32_t rgb, bool skin) { return names(skin).brief[nearest(rgb)]; }

    std::string named(uint32_t rgb, bool skin) { return names(skin).full[nearest(rgb)]; }

    std::string open(int column, int row, bool skin)
    {
        g_skin = skin;
        g_name = g_shade = 0;
        const std::vector<Colour> &all = names(skin).colours;
        for (size_t n = 0; n < all.size(); ++n)
            for (size_t i = 0; i < all[n].shades.size(); ++i)
                if (all[n].shades[i].place == static_cast<size_t>((row - 1) * kColumns + column - 1))
                    g_name = n, g_shade = i;
        return "Color List. " + words();
    }

    std::string move(int step)
    {
        stepName(step);
        return words();
    }

    std::string group(int step)
    {
        const std::vector<Colour> &all = names(g_skin).colours;
        const auto here = [&] { return std::string(all[g_name].group); };
        for (const std::string was = here(); here() == was;)
            stepName(step);
        if (step < 0) // on to its first
        {
            for (const std::string now = here(); here() == now;)
                stepName(-1);
            stepName(1);
        }
        return here() + ": " + words();
    }

    std::string shade(int step)
    {
        const int last = static_cast<int>(names(g_skin).colours[g_name].shades.size()) - 1;
        g_shade = static_cast<size_t>(std::clamp(static_cast<int>(g_shade) + step, 0, last));
        return words();
    }

    Shade chosen()
    {
        const size_t at = names(g_skin).colours[g_name].shades[g_shade].place;
        return {kPalette[at], static_cast<int>(at % kColumns) + 1, static_cast<int>(at / kColumns) + 1};
    }
}
