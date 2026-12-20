// Speech for SC3Access.dll: Prism (prism.dll beside the DLL, loaded at run time through its C API), on a thread of
// its own so the game's thread never waits on a screen reader.
//
// SC3_ACCESS_TRANSCRIPT=<file>: no speech, each utterance written to the file instead (the headless tests).
#pragma once

#include <string>

namespace sc3a::speech
{
    // Loads Prism and starts the speech thread. The folder is where prism.dll is (the DLL's own), with its last slash.
    void start(const std::string &folder);
    void stop();

    // For the log: where the game is, in words, and its frame (the clock of a transcript, whose run is faster than the game).
    struct Place
    {
        std::string words;
        unsigned frame = 0;
    };
    void setPlace(Place (*place)()); // any thread may ask; before start()

    // interrupt: cut what is being said (a focus change); else queue it behind (details, help lines).
    // why: the rule that says it, for the log ("heading", "selected row").
    void say(const std::string &text, bool interrupt, const std::string &why = {});
    // Behind what a screen reader says of our window as it comes to the front (its title), which would cut it off: said half a second after
    // that, or after 5 seconds if it never does. At once in a transcript.
    void sayOnceInFront(const std::string &text, const std::string &why);
    // Reckoned from the lines' lengths (heard.h): whether all has been said, and whether this line was cut off before half of it was (asked once).
    bool idle();
    bool unheard(const std::string &text);
    // Stops what is being said, and forgets what is waiting. (In a transcript: "-- silence".)
    void silence();
    // A line for the transcript alone, "-- text", in its place among what is said.
    void note(const std::string &text);
    // The backend in use, for the log ("NVDA", "SAPI", "none").
    std::string backendName();
}
