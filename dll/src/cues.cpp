#include "cues.h"
#include "chronicles.h"
#include "fight.h"
#include "guest.h"
#include "keys.h"
#include "log.h"
#include "player.h"
#include "ring.h"
#include "settings.h"
#include "speech.h"
#include "tones.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <initializer_list>
#include <iterator>
#include <string>
#include <vector>

namespace sc3a::cues
{
    namespace
    {
#include "grab_reaches.inc"

        // docs/GAME.md, "Fight state" and "A fighter's attack"
        constexpr uint32_t kMove = 0x312, kMoveFrame = 0x314, kAnimation = 0x318, kCrouching = 0x216E, kCharacter = 0x4034, kAt = 0x1450, kOut = 0x37CC, kLying = 0x216F, kJumping = 0x2170, kThrown = 0x217E, kMostHealth = 0x37E0;
        constexpr uint32_t kRecords = 0x10, kGroups = 0x18, kMoves = 0x28, kMoveSize = 0x40, kScript = 0x38, kAttack = 0x3C, kRecordSize = 0x58; // a character's file
        constexpr uint32_t kWhom = 0x32, kStrikes = 0x36, kHow = 0x4E;
        constexpr uint16_t kNoMove = 0xFFFF;
        constexpr uint16_t kShared = 0x2000; // from here on: being hit, getting up and the like, with the last attack's record left
        constexpr uint32_t kView = 0x469250, kMatrix = 0x448; // the fight's own view: the current one (*0x46DA88) is another in the Command List's demonstrations
        constexpr uint32_t kSure = 3; // the frame an attack is sounded at on Startup, and a wind-up: two after the press, when it is sure what it is
        constexpr float kLead = 2.0f;       // frames: sent that much before an attack can hit (the user's choice; a sound takes 42 to 56 ms to the speaker)
        constexpr uint32_t kRoundOn = 2;   // the fight's phase
        constexpr float kFarthest = 3.0f, kClosest = 0.8f; // how far from an edge or a wall its sound begins, and is at its loudest: no fighter stands closer (measured)
        constexpr float kFuseStart = 30.0f, kFuseEnd = 5.0f; // frames from one tick of the bomb to the next: with the fuse whole, and burnt down
        constexpr float kMiddle = 2048.0f, kHalfScreen = 256.0f;

        constexpr struct { float share; int tone; } kSteps[] = {
            {0.75f, tones::Health75}, {0.50f, tones::Health50}, {0.25f, tones::Health25}, {0.05f, tones::Health5}};

        // Which side the player is on. Against the computer the game says so; when two people play, or nobody does, it can't: My Side, or player 1.
        int mine()
        {
            constexpr uint32_t kWho = 0x2118; // below 2 a controller, else the computer (docs/GAME.md, "Fight state")
            const bool one = guest::u32(guest::fighter(0) + kWho) < 2, two = guest::u32(guest::fighter(1) + kWho) < 2;
            return one && two ? settings::value(settings::MySide) : two ? 1 : 0;
        }
        // The one of two options that is about this side's fighter.
        settings::Option of(int side, settings::Option my, settings::Option opponent) { return side == mine() ? my : opponent; }

        struct Fighter
        {
            uint16_t move = kNoMove;
            uint32_t frame = 0;
            float animation = 0.0f; // where that is in its animation
            uint32_t strikes = 0;   // where in it the move can first hit
            int tone = -1;          // what it sounded, or would have
            bool waiting = false;   // not sounded yet: its time is still to come
            uint32_t count = 0;     // the frames since the press, while waiting
            std::string why;        // for the log
            int crouched = 0;     // the frames of this crouch, as far as 2
            float lowest = -1.0f; // of its health this round; under 0: not looked at yet
        };
        Fighter g_fighter[2];

        uint32_t matrix() // of the fight's 3D view; 0: none now
        {
            const uint32_t m = guest::u32(kView + kMatrix);
            return guest::isPointer(m) ? m : 0;
        }

        Seen seen(int side)
        {
            const uint32_t m = matrix();
            if (m == 0)
                return {};
            const uint32_t at = guest::fighter(side) + kAt;
            const float p[4] = {guest::f32(at), guest::f32(at + 4), guest::f32(at + 8), 1.0f};
            float x = 0.0f, w = 0.0f;
            for (uint32_t row = 0; row < 4; ++row)
                x += p[row] * guest::f32(m + row * 16), w += p[row] * guest::f32(m + row * 16 + 12);
            if (!std::isfinite(x) || !std::isfinite(w) || w <= 0.01f)
                return {};
            return {(x / w - kMiddle) / kHalfScreen, w, true};
        }

        tones::Place placeOf(int side)
        {
            const uint32_t a = guest::fighter(0) + kAt, b = guest::fighter(1) + kAt;
            return place(seen(side), seen(1 - side), std::hypot(guest::f32(a) - guest::f32(b), guest::f32(a + 8) - guest::f32(b + 8)));
        }

        bool noting() // in the transcripts of the tests that ask for it
        {
            static const bool noted = std::getenv("SC3_ACCESS_NOTE_CUES") != nullptr;
            return noted;
        }

        // To the log, and to a test's transcript: without why.
        void note(const std::string &what, const std::string &why = {})
        {
            log::line("sound: %s%s", what.c_str(), why.c_str());
            if (noting())
                speech::note(what);
        }

        std::string inWords(tones::Place at)
        {
            const auto percent = [](float part) { return std::to_string(std::lround(std::fabs(part) * 100.0f)); };
            return (at.side < 0.0f ? ", left " : ", right ") + percent(at.side) + (at.depth < 0.0f ? ", near " : ", far ") + percent(at.depth);
        }

        void sound(int tone, tones::Place at, int volume, const std::string &who, const std::string &why)
        {
            player::play(tone, at, volume);
            note(who + ": " + tones::name(tone) + inWords(at), why);
        }
        std::string player(int side) { return "player " + std::to_string(side + 1); }

        uint32_t headerOf(uint32_t character, uint16_t move)
        {
            return character + kMoves + (guest::u16(character + kGroups + (move >> 12) * 4) + (move & 0x7FFu)) * kMoveSize;
        }

        // A move's attack, as the game finds it; 0: it has none. (The fighter's own pointers still have the last attack's then.)
        uint32_t recordOf(uint32_t character, uint16_t move)
        {
            if (!guest::isPointer(character))
                return 0;
            const uint32_t number = guest::u32(headerOf(character, move) + kAttack);
            const uint32_t record = character + guest::u32(character + kRecords) + number * kRecordSize;
            return number < 0x1000 && guest::isPointer(record) ? record : 0;
        }

        // A wind-up: a move without an attack whose script says, for its end, to go on to one that has one.
        bool windsUp(uint32_t character, uint16_t move)
        {
            if (!guest::isPointer(character) || recordOf(character, move) != 0)
                return false;
            const uint32_t script = character + guest::u32(headerOf(character, move) + kScript);
            const auto matches = [](uint32_t at, std::initializer_list<uint8_t> want) {
                return std::all_of(want.begin(), want.end(), [&](uint8_t w) { return guest::u8(at++) == w; });
            };
            for (uint32_t at = script; guest::isPointer(at) && at < script + 200; ++at)
                if (matches(at, {0x8B, 0x00, 0x09, 0xA5, 0x01, 0x01, 0x96, 0x28})) // unless it has ended, go on at:
                {
                    const uint32_t end = script + (guest::u8(at + 8) << 8 | guest::u8(at + 9));
                    const uint16_t next = static_cast<uint16_t>(guest::u8(end + 1) << 8 | guest::u8(end + 2));
                    return guest::u8(end) == 0x8B && matches(end + 3, {0x25, 0x07, 0x01}) && next < kShared && recordOf(character, next) != 0;
                }
            return false;
        }

        // Active: the attack can hit by the time the sound is heard. speed: how far its animation went in this frame.
        bool due(const Fighter &f, float speed) { return f.animation + kLead * std::clamp(speed, 0.0f, 2.0f) >= static_cast<float>(f.strikes); }

        // Its time has come. On Startup, and for a wind-up, it is counted from the press, whatever it has been swapped for since: A+G pressed a frame apart begins as an A.
        bool ripe(const Fighter &f, bool active, float speed)
        {
            if (active && f.tone != tones::WindUp)
                return due(f, speed);
            // Many begin as their unblockable form for a frame, and stay it only if the button is held.
            return f.count >= kSure && (!tones::unblockable(f.tone) || f.frame >= kSure);
        }

        void attack(int side, Fighter &f)
        {
            const int volume = settings::value(of(side, settings::MyAttacks, settings::OpponentAttacks));
            if (volume == 0)
                return;
            const bool active = settings::on(settings::AttackTiming); // sounded as it can hit, not as it begins
            const uint32_t at = guest::fighter(side);
            const uint16_t move = guest::u16(at + kMove);
            const uint32_t frame = guest::u32(at + kMoveFrame);
            const bool begins = move < kShared && (move != f.move || frame < f.frame);
            // A move that can be held is swapped for another as the button comes up, or once it was held long enough, before it
            // has struck: one attack. (Its frames go by its animation, which a held one slows.)
            const int before = begins && f.move < kShared && f.animation < static_cast<float>(f.strikes) && !f.waiting ? f.tone : -1;
            const bool goesOn = move == f.move && !begins;
            const float last = f.animation;
            f.move = move, f.frame = frame, f.animation = guest::f32(at + kAnimation);
            f.count = f.waiting ? f.count + 1 : frame;
            if (goesOn)
            {
                if (f.waiting && ripe(f, active, f.animation - last))
                {
                    f.waiting = false;
                    sound(f.tone, placeOf(side), volume, player(side), f.why + " now " + std::to_string(std::lround(f.animation)));
                }
                return;
            }
            f.strikes = 0, f.tone = -1, f.waiting = false;
            // One begun by a button starts at 1. What goes on by itself after a blow or a grab that landed starts at 0.
            if (!begins || frame == 0 || frame > 3)
                return;
            const uint32_t character = guest::u32(at + kCharacter), record = recordOf(character, move);
            char why[120];
            if (record != 0)
            {
                const uint16_t whom = guest::u16(record + kWhom), how = guest::u16(record + kHow);
                f.strikes = guest::u16(record + kStrikes), f.tone = toneOf(whom, how);
                std::snprintf(why, sizeof why, " (move %X, %X, %X, its frame %u; strikes at %u)", move, whom, how, frame, f.strikes);
            }
            else if (windsUp(character, move))
            {
                f.tone = tones::WindUp;
                std::snprintf(why, sizeof why, " (move %X)", move);
            }
            if (f.tone < 0)
                return;
            f.why = why;
            f.waiting = f.tone != before && !ripe(f, active, 1.0f);
            if (f.waiting)
                return;
            if (f.tone == before)
                log::line("no sound: player %d's attack goes on%s", side + 1, why);
            else
                sound(f.tone, placeOf(side), volume, player(side), why);
        }

        void stance(int side, Fighter &f)
        {
            const int volume = settings::value(of(side, settings::MyPosture, settings::OpponentPosture));
            if (volume == 0)
                return;
            if (guest::u8(guest::fighter(side) + kCrouching) != 0)
            {
                if (f.crouched < 2 && ++f.crouched == 2) // for a frame alone it is no crouch
                    sound(tones::Crouch, placeOf(side), volume, player(side), {});
                return;
            }
            if (f.crouched == 2)
                sound(tones::Stand, placeOf(side), volume, player(side), {});
            f.crouched = 0;
        }

        // The Grab Indicator: whether the one who could be grabbed is within the other's reach. Sounded as they come into it and as they leave it, whatever they
        // are doing, from where the one whose grab it is stands (the user, 2026-12-22).
        bool g_inReach = false;
        bool g_grabberMoved = false; // the one whose grab it is was in a move of their own in the last frame
        int g_beyond = 0; // frames on end beyond the reach

        void grabRange()
        {
            const int volume = settings::value(settings::GrabIndicator), side = settings::on(settings::GrabView) ? mine() : 1 - mine(); // who could be grabbed
            const uint32_t a = guest::fighter(0), b = guest::fighter(1);
            const float apart = std::hypot(guest::f32(a + kAt) - guest::f32(b + kAt), guest::f32(a + kAt + 8) - guest::f32(b + kAt + 8));
            if (volume == 0 || !std::isfinite(apart) || guest::u32(a + kOut) != 0 || guest::u32(b + kOut) != 0)
            {
                g_inReach = false, g_beyond = 0;
                return;
            }
            // Nobody grabs before their own move is over, and it may carry them in and back again: a missed grab lunges 0.4 and ends 0.1 further
            // on (Kilik; the user, 2026-12-22). So it is judged as it ends, afresh.
            const bool moving = guest::u16(guest::fighter(1 - side) + kMove) != kNoMove, over = g_grabberMoved && !moving;
            g_grabberMoved = moving;
            if (moving)
                return;
            // A body sways as it stands, once a second: one who does so by up to 0.1 at the end of the reach has not left it. Who stays beyond it for longer has.
            // Some sway further (Tira with Cassandra, 0.12), and tick each time: the grab does miss then, and the user wants to hear it (2026-12-22).
            constexpr float kSway = 0.1f;
            constexpr int kOneSway = 75; // frames
            const float reach = grabReach(fight::style(1 - side), fight::style(side)) + 0.005f; // the table has whole centimetres
            const bool was = g_inReach;
            g_beyond = apart <= reach ? 0 : g_beyond + 1;
            g_inReach = apart <= (was && !over && g_beyond < kOneSway ? reach + kSway : reach);
            if (g_inReach == was)
                return;
            const uint32_t at = guest::fighter(side);
            const int tone = guest::u8(at + kLying) != 0                                       ? tones::TickLying
                             : guest::u8(at + kJumping) != 0 || guest::u8(at + kThrown) != 0 ? tones::TickInAir
                             : guest::u8(at + kCrouching) != 0                                 ? tones::TickCrouching
                                                                                               : tones::TickStanding;
            sound(was ? tone - tones::TickLying + tones::OutLying : tone, placeOf(1 - side), volume, player(side), " (" + std::to_string(apart) + " of " + std::to_string(reach) + ")");
        }

        // Which way the camera looks along the ground, and what is right on the screen: (x, z) of length 1.
        struct Camera
        {
            float ahead[2] = {}, right[2] = {};
            bool ok = false;
        };
        Camera camera()
        {
            Camera c;
            const uint32_t m = matrix();
            if (m == 0)
                return c;
            for (uint32_t i = 0; i < 2; ++i) // the rows of x and z
            {
                c.ahead[i] = guest::f32(m + i * 32 + 12);
                c.right[i] = guest::f32(m + i * 32) - kMiddle * c.ahead[i];
            }
            const float a = std::hypot(c.ahead[0], c.ahead[1]), r = std::hypot(c.right[0], c.right[1]);
            if (!std::isfinite(a) || !std::isfinite(r) || a < 1e-4f || r < 1e-4f)
                return c;
            for (uint32_t i = 0; i < 2; ++i)
                c.ahead[i] /= a, c.right[i] /= r;
            c.ok = true;
            return c;
        }

        // The ring's edge and the walls, for as long as either fighter is near one.
        struct Going
        {
            int tone;
            settings::Option volume;
            bool heard = false;
            int side = 0; // whose fighter it follows
        };
        Going g_going[tones::kLoops] = {{tones::RingEdge, settings::RingEdge}, {tones::Wall, settings::Walls}};

        // How far a fighter is, for choosing whom to follow: beyond where the sound begins, all are alike.
        float farness(const ring::Near &near) { return near.found && near.distance < kFarthest ? near.distance : kFarthest; }

        // Whose fighter it follows: the closer one (the user, 2026-12-31: one sound, for whoever is close to an edge, and no option). While it is heard, the
        // other must be closer by a little, or it would leap from one to the other and back as two who are as close sway.
        int followed(const Going &g, const ring::Near &one, const ring::Near &two)
        {
            constexpr float kCloser = 0.25f;
            const float far[2] = {farness(one), farness(two)};
            const int now = g.side, other = 1 - now;
            const float margin = g.heard && far[now] < kFarthest ? kCloser : 0.0f;
            return far[other] < far[now] - margin ? other : now;
        }

        void goOn(Going &g, const ring::Near &one, const ring::Near &two, const Camera &c)
        {
            const int side = followed(g, one, two);
            const ring::Near &near = side == 0 ? one : two;
            if (g.heard && side != g.side)
                g.heard = false, note(player(g.side) + ": " + tones::name(g.tone) + " no longer near");
            g.side = side;
            const int volume = settings::value(g.volume);
            const float level = near.found && volume != 0 ? loudnessAt(near.distance) : 0.0f;
            const tones::Place at = level > 0.0f && c.ok ? placeAlong(near.x, near.z, c.right, c.ahead) : tones::Place{};
            player::loop(g.tone, at, level * static_cast<float>(volume) / settings::kVolumeDefault);
            if (g.heard == (level > 0.0f))
                return;
            g.heard = level > 0.0f;
            note(player(side) + ": " + tones::name(g.tone) + (g.heard ? " near" + inWords(at) : " no longer near"));
        }

        void surroundings(bool fighting)
        {
            ring::Around around[2]; // of each fighter
            Camera c;
            const bool wanted = settings::value(settings::RingEdge) != 0 || settings::value(settings::Walls) != 0;
            // One of them out of the ring decides the round: silent from then on. It went over to the other fighter for the one frame left, a burst of wind
            // at every ring out (the user, 2026-12-31).
            if (fighting && wanted && guest::u32(guest::fighter(0) + kOut) == 0 && guest::u32(guest::fighter(1) + kOut) == 0)
            {
                c = camera();
                for (int side = 0; side < 2; ++side)
                {
                    const uint32_t at = guest::fighter(side) + kAt;
                    around[side] = ring::around(guest::f32(at), guest::f32(at + 8));
                }
            }
            goOn(g_going[0], around[0].edge, around[1].edge, c);
            goOn(g_going[1], around[0].wall, around[1].wall, c);
        }

        // Blast Chase's bomb (docs/GAME.md, "Blast Chase"): its fuse is the health of the fighter who has it, on the screen too.
        struct Bomb
        {
            int holder = -1;       // the side who has it
            float left = 0.0f;     // of the fuse, as health
            float since = 1000.0f; // frames since the last tick: the first comes as the fuse is lit
        };
        Bomb g_bomb;

        int bombHolder() // -1: there is no bomb in this fight
        {
            constexpr uint32_t kFlags = 0x53CD40, kBombRule = 83;
            const bool one = (guest::u16(kFlags) & 1) != 0, two = (guest::u16(kFlags + 2) & 1) != 0;
            return one == two || !fight::inForce(kBombRule) ? -1 : two ? 1 : 0;
        }

        // Where a fighter is, as far as the bomb goes: well to their side even when the two stand close together, as they do when a blow passes it on, so that
        // it is always plain who has it (the user, 2026-12-25).
        tones::Place bombPlace(int side)
        {
            const float at = placeOf(side).side;
            return {at == 0.0f ? 0.0f : std::copysign(std::max(0.8f, std::fabs(at)), at), 0.0f};
        }

        void bomb(int holder)
        {
            const int volume = settings::value(settings::Bomb);
            if (volume == 0 || holder < 0)
            {
                g_bomb = {};
                return;
            }
            const uint32_t at = guest::fighter(holder);
            const float most = guest::f32(at + kMostHealth), left = guest::f32(at + guest::kHealth);
            if (holder != g_bomb.holder)
            {
                g_bomb = {}, g_bomb.holder = holder, g_bomb.left = left; // the other side ticks as soon as its fuse burns: that tells that it changed hands
                return;
            }
            const bool burning = left < g_bomb.left;
            g_bomb.left = left, g_bomb.since += 1.0f;
            if (!burning || !(left > 0.0f) || !(most > 0.0f))
                return;
            const float share = std::min(1.0f, left / most);
            if (g_bomb.since < kFuseEnd + (kFuseStart - kFuseEnd) * share)
                return;
            g_bomb.since = 0.0f;
            sound(tones::Fuse + std::clamp(static_cast<int>((1.0f - share) * 4.0f), 0, 3), bombPlace(holder), volume, player(holder), " (" + std::to_string(std::lround(share * 100.0f)) + " percent left)");
        }

        void health(int side, Fighter &f, bool bomb)
        {
            const int volume = settings::value(of(side, settings::MyHealth, settings::OpponentHealth));
            if (volume == 0 || (bomb && settings::value(settings::Bomb) != 0)) // (the bomb's fuse is their health, and ticks)
            {
                f.lowest = -1.0f;
                return;
            }
            const uint32_t at = guest::fighter(side);
            const float most = guest::f32(at + kMostHealth), now = guest::f32(at + guest::kHealth);
            if (!(most > 0.0f) || !(now >= 0.0f))
                return;
            const float share = now / most;
            if (share >= 1.0f || f.lowest < 0.0f) // full again, as Training's; or a round that began so
                f.lowest = share;
            if (share >= f.lowest)
                return;
            const int tone = share > 0.0f ? toneOf(f.lowest, share) : -1; // none left: the announcer says so
            f.lowest = share;
            if (tone >= 0)
                sound(tone, placeOf(side), volume, player(side), {});
        }
    }

    int toneOf(uint16_t whom, uint16_t how)
    {
        constexpr uint16_t kStanding = 1, kCrouching = 2, kLying = 4, kGuard = 8, kLowGuard = 0x10, kThrough = 0x40, kGrab = 0x80;
        if (whom & kGrab)
            return tones::Grab;
        if (!(whom & (kStanding | kCrouching | kLying)))
            return -1;
        const bool onGround = !(whom & (kStanding | kCrouching)); // it strikes only a fighter who lies there
        const bool unblockable = !(whom & (kGuard | kLowGuard)) && !onGround;
        // Low: to be guarded crouching. What either guard stops, or none, is low when it can be jumped over (a special low), mid otherwise.
        const bool low = onGround || (unblockable && !(whom & kThrough)) || ((whom & kLowGuard) && (!(whom & kGuard) || !(whom & kThrough)));
        const int height = low ? tones::Low : (whom & kCrouching) ? tones::Mid : tones::High;
        const int strikes = (how >> 4) & 0xF;
        return (unblockable ? tones::Unblockable : 0) + (strikes == 0 ? tones::Horizontal : strikes == 1 ? tones::Vertical : tones::Kick) + height;
    }

    int toneOf(float before, float after)
    {
        int tone = -1;
        for (const auto &step : kSteps)
            if (before > step.share && after <= step.share)
                tone = step.tone;
        return tone;
    }

    tones::Place place(const Seen &fighter, const Seen &other, float apart)
    {
        if (!fighter.ok)
            return {};
        tones::Place p;
        // The side of the other they are on, as far as they are apart on the screen: the camera keeps the middle between them, or close to it.
        // Near the middle, where they mostly fight, a little further, to be told at once.
        const float across = other.ok ? (fighter.x - other.x) / 2.0f : fighter.x;
        p.side = std::copysign(std::pow(std::min(1.0f, std::fabs(across)), 0.6f), across);
        // How much of what is between them goes into the screen: none when they stand side by side, all of it one behind the other.
        if (other.ok && apart > 0.05f)
            p.depth = std::clamp((fighter.depth - other.depth) / apart, -1.0f, 1.0f);
        return p;
    }

    float grabReach(uint32_t one, uint32_t other)
    {
        const auto place = [](uint32_t character) { return static_cast<size_t>(std::find(std::begin(kGrabbers), std::end(kGrabbers), character) - std::begin(kGrabbers)); };
        const size_t a = place(one), b = place(other);
        constexpr float kUsual = 1.8f; // somebody we don't know
        return a < std::size(kGrabbers) && b < std::size(kGrabbers) ? static_cast<float>(kGrabReaches[a][b]) / 100.0f : kUsual;
    }

    float loudnessAt(float distance)
    {
        const float near = std::clamp((kFarthest - distance) / (kFarthest - kClosest), 0.0f, 1.0f);
        return near * std::sqrt(near);
    }

    tones::Place placeAlong(float x, float z, const float (&right)[2], const float (&ahead)[2])
    {
        return {std::clamp(x * right[0] + z * right[1], -1.0f, 1.0f), std::clamp(x * ahead[0] + z * ahead[1], -1.0f, 1.0f)};
    }

    void frame(uint32_t scene)
    {
        const bool match = fight::match(scene);
        const int alert = settings::value(settings::ContactAlert);
        player::want(match || keys::menuOpen() || (scene == chronicles::kScene && alert != 0));
        const chronicles::Contact begun = chronicles::contact(); // (asked at 0 too: it keeps who has met)
        // Two at once, as the enemy attacks a stronghold that one of ours is in: one behind the other, as their first strikes are the same.
        constexpr int kApart = 10;
        static std::vector<int> waiting;
        static int wait = 0;
        wait = std::max(0, wait - 1);
        for (const auto &[is, tone] : {std::pair{begun.siege, tones::Siege}, {begun.assault, tones::Assault}, {begun.units, tones::Contact}})
            if (is && alert != 0)
                waiting.push_back(tone);
        if (begun.arrival && alert != 0)
        {
            player::play(tones::Arrival, {}, alert);
            note(tones::name(tones::Arrival));
        }
        if (!waiting.empty() && wait == 0)
        {
            const int tone = waiting.front();
            wait = kApart;
            waiting.erase(waiting.begin());
            player::play(tone, {}, alert);
            note(tones::name(tone));
        }
        const uint32_t phase = guest::g_host.addr_fight_phase;
        const bool fighting = match && guest::u32(phase) == kRoundOn;
        surroundings(fighting && guest::u32(phase + guest::kPause) == 0);
        if (!fighting)
        {
            g_fighter[0] = g_fighter[1] = {}, g_inReach = g_grabberMoved = false, g_beyond = 0, g_bomb = {};
            return;
        }
        if (guest::u32(phase + guest::kPause) != 0)
            return;
        const int holder = bombHolder();
        for (int side = 0; side < 2; ++side)
        {
            attack(side, g_fighter[side]);
            stance(side, g_fighter[side]);
            health(side, g_fighter[side], holder >= 0);
        }
        bomb(holder);
        grabRange();
    }

    void ping(int side)
    {
        if (const int volume = settings::value(settings::Pings); volume != 0)
        {
            const uint32_t at = guest::fighter(side);
            const float most = guest::f32(at + kMostHealth);
            sound(pingOf(most > 0.0f ? guest::f32(at + guest::kHealth) / most : 1.0f), placeOf(side), volume, player(side), {});
        }
    }

    int pingOf(float share)
    {
        int tone = tones::Ping;
        for (const auto &step : kSteps)
            if (share <= step.share)
                tone = step.tone - tones::Health75 + tones::Ping75;
        return tone;
    }

    void sample(int tone, tones::Place place, int volume)
    {
        if (volume != 0)
            sound(tone, place, volume, "sample", {});
    }
}
