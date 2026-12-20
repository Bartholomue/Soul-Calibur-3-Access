#include "museum.h"
#include "guest.h"

namespace sc3a::museum
{
    using guest::u16;
    using guest::u32;
    using guest::u8;

    namespace
    {
        constexpr uint32_t kGalleryScene = 31, kSelectScene = 11;
        constexpr uint32_t kGallery = 0x57F368; // the gallery's task: +0x130 what it shows, +0x138 the category
        constexpr uint32_t kCursor = 0x57EAD8;  // a cursor at the selects: +0x68 its picture, +0x132 what it is on
        constexpr uint32_t kEventCursor = 8;    // the picture of the Event Viewer's, wider than the characters'
        constexpr uint32_t kEventPanel = 0x57EB38, kNoPicture = 0x31; // the events: 3 rows of 5
        constexpr uint32_t kGrid = 3, kOne = 4, kMovies = 5;
        constexpr uint32_t kPage = 0xC0F104, kPages = 0xC0F108, kCell = 0xC0F12C;
        constexpr uint32_t kCategories = 0xC0F0BC; // 12 bytes each: how many cells, the address of their pictures' numbers
        constexpr uint32_t kMovieNumbers = 0xC0F09C; // the movies', a word each
        constexpr uint32_t kCells = 21;            // to a page

        // What the game knows of each thing that can be unlocked: 4 bits each, two to a byte, the first in the low half. A picture's
        // place is its category's first, then its number. 5 is unlocked and new, 6 unlocked.
        constexpr uint32_t kThings = 0x5045D0, kFirstOf = 0x53FA28, kPictures = 0x19F;

        uint8_t thing(uint32_t n)
        {
            const uint8_t two = u8(u32(kThings) + n / 2);
            return (n & 1) != 0 ? two >> 4 : two & 0xF;
        }

        void readCell(State &s, uint32_t category)
        {
            const uint32_t first = u32(kFirstOf + 4 * category) + kPictures;
            uint8_t state = 0;
            if (s.movies)
                state = thing(first + u32(kMovieNumbers + 4 * s.cell));
            else
            {
                const uint32_t at = kCategories + 12 * category, cell = s.page * kCells + s.cell;
                const uint16_t number = cell < u32(at) ? u16(u32(at + 4) + 2 * cell) : 0xFFFF; // from 1
                if (number != 0xFFFF && number != 0)
                {
                    state = thing(first + number - 1);
                    s.category = category, s.number = number;
                }
            }
            s.locked = state != 5 && state != 6;
        }
    }

    State read(uint32_t scene)
    {
        static State last;
        static uint32_t moves = 0;
        State s;
        uint32_t without = 0; // the events' panels without a picture
        if ((scene == kGalleryScene || scene == kSelectScene) && guest::usaDisc())
        {
            uint32_t t = u32(guest::kRootTask);
            for (int n = 0; n < guest::kMaxTasks && guest::isPointer(t); ++n, t = u32(t))
            {
                const uint32_t kind = u32(t + 0x4C);
                if (scene == kGalleryScene && kind == kGallery)
                {
                    const uint32_t shows = u32(t + 0x130), category = u32(t + 0x138);
                    if (category > kMovies || shows < kGrid || shows > kMovies)
                        break;
                    s.movies = shows == kMovies;
                    s.grid = shows == kGrid || s.movies;
                    s.viewing = shows == kOne;
                    s.page = s.movies ? 0 : u32(kPage), s.pages = s.movies ? 1 : u32(kPages);
                    s.cell = u16(kCell);
                    readCell(s, category);
                    break;
                }
                if (scene == kSelectScene && kind == kCursor && u32(t + 0x68) == kEventCursor)
                {
                    s.events = true;
                    s.cell = u8(t + 0x132);
                }
                if (scene == kSelectScene && kind == kEventPanel && u32(t + 0x68) == kNoPicture)
                {
                    const float column = (guest::f32(t + 0x70) - 88.0f) / 116.0f, row = (guest::f32(t + 0x74) - 308.0f) / 44.0f;
                    if (column > -0.5f && column < 4.5f && row > -0.5f && row < 2.5f)
                        without |= 1u << (static_cast<unsigned>(row + 0.5f) * 5 + static_cast<unsigned>(column + 0.5f));
                }
            }
        }
        s.bare = s.events && s.cell < 15 && (without >> s.cell & 1u) != 0;
        if (s.cell != last.cell || s.page != last.page)
            ++moves;
        s.moves = moves;
        last = s;
        return s;
    }
}
