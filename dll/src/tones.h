// The sounds of our own for a fight (docs/READING.md, "The fight's sounds"), made by calculation: there are no sound files.
// None is longer than a sixteenth note at 120 beats a minute (an eighth of a second), the user's limit, but for the two that go on: the ring's edge and a wall.
#pragma once

#include <cstdint>
#include <optional>
#include <vector>

namespace sc3a::tones
{
    // An attack's is its kind + its height: Horizontal + High.
    enum Tone
    {
        Horizontal = 0, // one soft note, with a breath of air
        Vertical = 3,   // one hard, solid note
        Kick = 6,       // one thump, as of a drum
        Grab = 9,       // rises
        Unblockable,    // an attack that can't be guarded: its own sound as a chord. Unblockable + its kind + its height
        Health75 = 19,  // one bell
        Health50,       // two, falling
        Health25,       // three, falling
        Health5,        // a fast alarm
        WindUp,         // a rush of air: an attack is coming
        Crouch,         // falls
        Stand,          // rises
        Ping,           // where a fighter is, and how much health is left (L3, R3; the user, 2027-01-02): over 75 percent, a chord of bells
        Ping75,         // from here on the health's own sound, bent by the depth
        Ping50,
        Ping25,
        Ping5,
        TickLying,      // one short tick: a fighter has come into a grab's reach. Its pitch, C2 to C5, says how they are
        TickCrouching,
        TickStanding,
        TickInAir,
        OutLying,       // the same ticks backwards: they have left it
        OutCrouching,
        OutStanding,
        OutInAir,
        Fuse,           // Blast Chase's bomb: one tick of its fuse, as of a clock: a single click of noise, without a note. How bright it is, in four steps (Fuse to Fuse + 3), says how much of it is burnt
        Contact = Fuse + 4, // Chronicles' map: one of our units and an enemy unit have met: two strikes of steel, the second higher, to be heard over speech
        Siege,    // an enemy has begun to attack a stronghold of ours: the same first strike, the second an octave lower than it (the user, 2027-01-02)
        Assault,  // one of ours has begun to attack a stronghold of the enemy's: the second an octave higher than the first
        Arrival,  // one of our units has arrived: one soft tap on wood, half as loud as the others, as several may come in a row (the user, 2027-01-02)
        RingEdge, // goes on: wind
        Wall,           // goes on: a low, throbbing bass, and notes over it
        Tones
    };
    enum Height
    {
        Low,  // C3
        Mid,  // C4
        High, // C5
    };
    constexpr double kLongest = 0.125; // seconds
    constexpr int kLoops = 2;          // RingEdge and Wall
    constexpr double kLoopSample = 3.0; // seconds of one, when our menu plays it: a gust or a note is in it
    constexpr bool unblockable(int tone) { return tone >= Unblockable && tone < Health75; }
    constexpr bool goesOn(int tone) { return tone == RingEdge || tone == Wall; }

    // Its samples, one channel, within -1 to 1, all about as loud to the ear. Nothing for one that goes on.
    std::vector<float> make(int tone, int rate);

    // Its name for the log and the transcripts: "high horizontal", "grab".
    const char *name(int tone);

    // Where a sound comes from: side -1 left to 1 right, depth -1 towards the player to 1 into the screen.
    struct Place
    {
        float side = 0.0f, depth = 0.0f;
    };

    // One that goes on for as long as it is wanted, made as it is played: RingEdge or Wall. Its whole pitch is higher further into the
    // screen and lower towards the player. What it is told is come to smoothly. It never sounds the same twice (docs/READING.md): the wind
    // has gusts and changes its texture; over the wall's steady bass ring notes, four of its own each time a wall is come to.
    class Loop
    {
    public:
        Loop(int tone, int rate, uint32_t seed = 0); // the same from the same seed (0: one of its own)
        void aim(Place place, float level);          // level 0: silent
        bool silent() const { return m_level < 1e-4f && m_wanted <= 0.0f; }
        void next(float &left, float &right);
        float raw(); // the sound alone, before its side and level

    private:
        // Wanders smoothly between -1 and 1.
        struct Drift
        {
            double seconds, at = 0.0, length = 0.0, from = 0.0, to = 0.0;
        };
        struct Band // noise about a pitch
        {
            double g = 0.0, width = 1.0, one = 0.0, two = 0.0;
        };
        static constexpr int kParts = 4, kOwn = 4, kRinging = 3;
        struct Note // a bowl that rings: its parts' waves, each a point going round
        {
            double f = 0.0, loud = 0.0, at = -1.0; // at: seconds since it was struck; below 0: none
            double x[kParts] = {}, y[kParts] = {}, turnX[kParts] = {}, turnY[kParts] = {}, gain[kParts] = {}, slope[kParts] = {};
        };

        void arrive();
        void tune();
        void tuneWind(double passed);
        void tuneWall(double passed);
        void tuneNote(Note &note, double passed, double shift);
        double wander(Drift &drift, double passed);
        double gust(double passed);
        double between(double low, double high);
        double otherNote();

        int m_tone, m_rate;
        float m_side = 0.0f, m_depth = 0.0f, m_level = 0.0f, m_wantedSide = 0.0f, m_wantedDepth = 0.0f, m_wanted = 0.0f;
        bool m_here = false;        // come to, and not gone since
        uint32_t m_chance, m_noise; // what is to happen; the wind's air
        int m_until = 0;            // samples before it is tuned again
        double m_loud = 0.0;
        Drift m_drifts[5];
        // The wind: its two layers, and the gust that blows or is waited for.
        Band m_bands[2];
        double m_upper = 0.0, m_power = 1.0, m_wait = 0.0, m_gustAt = 0.0, m_gustLength = 1.0, m_gustHeight = 0.0, m_gustTop = 0.5;
        int m_weigh = 0; // tunings before its loudness is calculated again
        // The wall: its two strings and its throb; its notes.
        double m_phase[3] = {}, m_step[3] = {}, m_bright = 1.0, m_own[kOwn] = {};
        Note m_notes[kRinging];
        int m_nextOwn = 0, m_nextNote = 0;
    };

    // One sound as it comes from its place. The side is how loud and how late each ear hears it. The depth is heard in the pitch, never in the
    // volume, which the game's own noise would drown: higher is further into the screen. A ping and
    // an attack bend as they end, by much less than the octave between two heights. Health, a wind-up, a stance, the bomb and the contact have no depth.
    struct Voice
    {
        std::vector<float> samples;
        size_t at = 0;
        float gain[2] = {1.0f, 1.0f}; // left, right
        size_t delay[2] = {0, 0};
        bool sample = false; // a piece of one that goes on, for our menu: the next sound ends it
        std::optional<Loop> going; // what makes that piece, as it is played: all at once would hold the player up
        size_t whole = 0;          // and how long it will be

        float ear(int which);
        bool over() const;
        void end(int rate); // soon, without a click

    private:
        void grow(size_t count);
    };
    Voice placed(int tone, const std::vector<float> &samples, Place place, int rate);
}
