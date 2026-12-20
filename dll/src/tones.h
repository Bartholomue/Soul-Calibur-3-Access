// The sounds of our own for a fight (docs/READING.md, "The fight's sounds"), made by calculation: there are no sound files.
// None is longer than a sixteenth note at 120 beats a minute (an eighth of a second), the user's limit, but for the two that go on: the ring's edge and a wall.
#pragma once

#include <cstdint>
#include <vector>

namespace sc3a::tones
{
    // An attack's is its kind + its height: Horizontal + High.
    enum Tone
    {
        Horizontal = 0, // one soft note, with a breath of air
        Vertical = 3,   // plucked, four times quickly
        Kick = 6,       // one thump, as of a drum
        Grab = 9,       // rises
        Unblockable,    // growls
        Health75,       // one bell
        Health50,       // two, falling
        Health25,       // three, falling
        Health5,        // a fast alarm
        WindUp,         // a rush of air: an attack is coming
        Crouch,         // falls
        Stand,          // rises
        Ping1,          // where a fighter is (L3, R3): two notes, the second telling its depth. Player 1's: pure
        Ping2,          // player 2's: hollow
        RingEdge,       // goes on: wind
        Wall,           // goes on: a low, throbbing bass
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
    constexpr double kLoopSample = 1.2; // seconds of one, when our menu plays it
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

    // One sound as it comes from its place. The side is how loud and how late each ear hears it. The depth is heard in the pitch, never in the
    // volume, which the game's own noise would drown: higher is further into the screen. A ping's second note tells it against the first;
    // an attack bends as it ends, by much less than the octave between two heights. Health, a wind-up and a stance have no depth.
    struct Voice
    {
        std::vector<float> samples;
        size_t at = 0;
        float gain[2] = {1.0f, 1.0f}; // left, right
        size_t delay[2] = {0, 0};
        bool sample = false; // a piece of one that goes on, for our menu: the next sound ends it

        float ear(int which) const;
        bool over() const;
        void end(int rate); // soon, without a click
    };
    Voice placed(int tone, const std::vector<float> &samples, Place place, int rate);

    // One that goes on for as long as it is wanted, made as it is played: RingEdge or Wall. Its whole pitch is higher further into the
    // screen and lower towards the player. What it is told is come to smoothly.
    class Loop
    {
    public:
        Loop(int tone, int rate);
        void aim(Place place, float level); // level 0: silent
        bool silent() const { return m_level < 1e-4f && m_wanted <= 0.0f; }
        void next(float &left, float &right);
        float raw(); // the sound alone, before its side and level

    private:
        void tune();

        int m_tone, m_rate;
        float m_side = 0.0f, m_depth = 0.0f, m_level = 0.0f, m_wantedSide = 0.0f, m_wantedDepth = 0.0f, m_wanted = 0.0f;
        uint32_t m_dice = 1;
        int m_until = 0; // samples before it is tuned again
        double m_time = 0.0;
        double m_phase[3] = {}, m_step[3] = {};         // the wall's two strings, and its throb
        double m_one[2] = {}, m_two[2] = {};            // the wind's two filters
        double m_g[2] = {}, m_loud = 0.0;
    };
}
