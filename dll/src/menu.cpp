#include "menu.h"
#include "bindings.h"
#include "guest.h"
#include "keys.h"
#include "settings.h"

#include <iterator>

namespace sc3a::menu
{
    namespace
    {
        using settings::Option;

        struct Entry
        {
            Option option;
            const char *name;
            const char *off, *on; // what it does on each value; a number: on alone (of a volume, describe() adds its range)
        };
        // Manual's words follow "Press the context key, G, R3, to hear"; the map's, "Press F, L3, to hear".
        constexpr Entry kDescriptions[] = {
            {settings::Characters, "Characters",
             "what a character looks like, in the costume shown.",
             "The description of a character is read when you move to them, in the costume shown."},
            {settings::Costumes, "Costumes",
             "what a character looks like after you change their costume with L1 or R1. It is the same text as for Characters.",
             "The description is read when you change a character's costume with L1 or R1."},
            {settings::CreatedCharacters, "Created Characters",
             "what a character made in Character Creation looks like, put together from everything they wear. It can be long.",
             "The description of a character made in Character Creation is read when you move to them. It is put together from "
             "everything they wear, and can be long."},
            {settings::Stages, "Stages",
             "what a stage looks like.",
             "The description of a stage is read when you move to it."},
            {settings::Weapons, "Weapons",
             "what a weapon looks like, after its effects. This includes the Shop, and the EQUIP page of Chronicles of the Sword.",
             "The description of a weapon is read when you move to it, after its effects if those are read. This includes the "
             "Shop, and the EQUIP page of Chronicles of the Sword."},
            {settings::WeaponEffects, "Weapon Effects",
             "what a weapon's special effects do, or that the mode has none. This includes the Shop, and the EQUIP page of "
             "Chronicles of the Sword.",
             "A weapon's special effects are read after its name. In a mode without effects, that is said once. This includes "
             "the Shop, and the EQUIP page of Chronicles of the Sword."},
            {settings::CreationItems, "Character Creation Items",
             "what a hairstyle, face, piece of clothing or outfit looks like in the editor.",
             "The description of a hairstyle, face, piece of clothing or outfit is read when you move to it in the editor."},
            {settings::Gauges, "Alignment and Temperament",
             "both of them in the editor, after the description of what is selected.",
             "Both are read when you enter the editor, and after each item you move to in a list."},
            {settings::Surroundings, "Map Surroundings",
             "what is nearest to the cursor in each direction on the map of Chronicles of the Sword, or where the roads lead "
             "while you choose a unit's destination.",
             "On the map of Chronicles of the Sword, what is nearest in each direction is read when the cursor stops on an empty "
             "spot, and where the roads lead each time you stop while you choose a unit's destination."},
            {settings::Gallery, "Museum Pictures",
             "what a picture of the Museum's Art Gallery shows, on its page or full screen.",
             "The description of a picture of the Museum's Art Gallery is read when you move to it, and when you open it full "
             "screen."},
        };
        constexpr Entry kVerbosity[] = {
            {settings::ButtonsInterrupt, "Buttons Interrupt Speech",
             "Speech goes on until it is finished, or until something new is read.",
             "Pressing any button of the game stops speech, and clears what is waiting to be read. The sticks don't, and the "
             "buttons to press in a quick-time event are still read to the end."},
            {settings::ButtonHelp, "Button Help",
             "The buttons that a screen shows are not read.",
             "The buttons that a screen shows are read once, after the rest."},
            {settings::HealthReport, "Health Report",
             "In a match, and in its pause menu, L3 says the health of player 1's fighter and R3 that of player 2's: the number "
             "alone.",
             "In a match, and in its pause menu, L3 says the health of player 1's fighter and R3 that of player 2's: their name, "
             "then the number."},
            {settings::QuickTimeHandicap, "Quick Time Handicap", nullptr,
             "A handicap override, unless it is 0: how many frames before the buttons of a quick-time event are drawn they are "
             "read, from 0 to 8. More leaves more time to react, and 0 reads them as they appear. The default is 0 frames."},
            {settings::UnitSpeechDelay, "Unit Speech Delay", nullptr,
             "A handicap override, unless it is 0: how long time stands still on the map of Chronicles of the Sword when L1 or R1 takes you to one of your units, "
             "so that you can hear about it. Each press of L1 or R1 starts it anew, and the game's other buttons end it. From 0 to 5000 milliseconds, in steps of 250; 0 is off."},
            {settings::SaleStatusFirst, "Sale Status First",
             "In the Shop, an item that can't be bought is read as its name and price, then sold out or not enough gold.",
             "In the Shop, an item that can't be bought is read as Sold out or Not enough gold first, then its name and price."},
        };
        // The same for both fighters: describe() puts in whose it is for #.
        constexpr const char *kAttackWords =
            "A handicap override, unless Action Cue Timing is Active: you hear an attack before it can be seen. "
            "Each attack of # fighter makes a short sound, from where the fighter is on the screen. High, middle and "
            "low notes are high, mid and low attacks. Horizontal attacks are one soft note, vertical ones are one hard, solid note, and kicks are one thump, as of a drum. The same "
            "sound as a chord is an attack that can't be guarded. A grab rises, and a short rush of air is a wind-up, before an attack whose own sound follows. The note bends up at its end when the fighter is further into the screen, "
            "and down when nearer.";
        constexpr const char *kPostureWords =
            "A very short falling sound when # fighter crouches, and a rising one when they stand up from it, from where the fighter is. "
            "Some attacks duck too.";
        constexpr const char *kHealthWords =
            "Bells tell when the health of # fighter falls, from where the fighter is on the screen: one at 75 percent, two at 50, "
            "three at 25, and a fast alarm at 5.";
        constexpr Entry kSounds[] = {
            {settings::UiSounds, "UI Sounds",
             "This menu makes no sounds.",
             "This menu makes the sounds of the game's own Options menu. They follow the game's SE VOLUME, in Sound Settings."},
            {settings::Ambience, "Ambience", nullptr,
             "How loud the sounds of the stages are, such as wind, water and crowds, in fights and at the stage select. 12 is as the game has them."},
            {settings::MySide, "My Side",
             "When two people play, your fighter is player 1's: the options below go by it. Against the computer, your side is known by itself.",
             "When two people play, your fighter is player 2's: the options below go by it. Against the computer, your side is known by itself."},
            {settings::MyAttacks, "My Action Cues", nullptr, kAttackWords},
            {settings::OpponentAttacks, "Opponent Action Cues", nullptr, kAttackWords},
            {settings::AttackTiming, "Action Cue Timing",
             "An attack sounds on its startup, two frames after it begins, so that a grab pressed a little unevenly isn't taken for an attack. That leaves the "
             "most time to react, and is a handicap override: you hear it before it can be clearly seen.",
             "An attack sounds on its first active frame, when it can hit. One that is stopped before that makes no sound."},
            {settings::MyPosture, "My Posture Cues", nullptr, kPostureWords},
            {settings::OpponentPosture, "Opponent Posture Cues", nullptr, kPostureWords},
            {settings::MyHealth, "My Health Monitor", nullptr, kHealthWords},
            {settings::OpponentHealth, "Opponent Health Monitor", nullptr, kHealthWords},
            {settings::Pings, "Player Pings", nullptr,
             "With the health that L3 and R3 say in a match, its sound comes from where the fighter is on the screen: a chord of bells over 75 percent, one bell from 75, two from 50, three from 25, and a fast alarm from 5. "
             "It bends up when the fighter is further into the screen than the other, and down when nearer."},
            {settings::RingEdge, "Ring Edge Cues", nullptr,
             "Wind blows for as long as a fighter, you or your opponent, is near an edge of the ring that can be fallen over. It follows whoever is closer to one, comes from the side the edge is on, "
             "grows louder as they come closer, and is higher when the edge is further into the screen than they are, and lower when it is nearer."},
            {settings::Walls, "Wall Cues", nullptr,
             "A low bass throbs, with soft notes over it, for as long as a fighter, you or your opponent, is near a wall. It follows whoever is closer to one, comes from the side the wall is on, "
             "grows louder as they come closer, and is higher when the wall is further into the screen than they are, and lower when it is nearer. "
             "A low wall counts too, though a fighter thrown high can go over it."},
            {settings::GrabIndicator, "Grab Indicator", nullptr,
             "One tick when a fighter comes within reach of the other's grab, and the same tick backwards when they leave it, from the side of the one whose grab it is. "
             "The pitch says how the fighter within reach is, an octave each: highest in the air, then standing, crouching, and lowest lying down."},
            {settings::GrabView, "Grab View",
             "Grab Indicator ticks when your opponent comes within reach of your grab.",
             "Grab Indicator ticks when you come within reach of your opponent's grab."},
            {settings::Bomb, "Bomb Cues", nullptr,
             "In Blast Chase, a mission of Soul Arena, the bomb ticks from the side of the fighter who has it, faster and brighter as its fuse burns down. "
             "When it changes hands, the ticks go over to the other side. The health bells are silent there, as the fuse is the health."},
            {settings::ContactAlert, "Contact Alert", nullptr,
             "On the map of Chronicles of the Sword, two quick strikes of steel, the second higher, as soon as one of your units and an enemy unit meet, or your unit is at a stronghold of yours that is under attack: BATTLE can now be chosen in that unit's menu. "
             "With the second strike lower than the first, an enemy begins to attack one of your strongholds; with it much higher, one of your units begins to attack an enemy stronghold. One soft tap on wood: one of your units has arrived where you sent it, without attacking. They sound over what is being said."},
        };
        constexpr Entry kAdvanced[] = {
            {settings::UpdateEngine, "Automatically update game engine",
             "Play SC3 Access doesn't look for a newer Soulcalibur III Recomp, the PC version of the game, and never asks to update "
             "it. This counts from the next start.",
             "Each time it starts, Play SC3 Access looks for a newer Soulcalibur III Recomp, the PC version of the game, and asks "
             "before it updates. This counts from the next start."},
            {settings::UpdateAccess, "Automatically update Access",
             "Play SC3 Access doesn't look for a newer Soulcalibur III Access. This counts from the next start.",
             "Each time it starts, Play SC3 Access looks for a newer Soulcalibur III Access, and asks before it updates. This counts from the next start."},
        };
        // A page to hear the fight's sounds on: each plays as it is come to, in its first form; Left and Right go round its forms, from the
        // lowest to the highest, and play each. Nothing is a setting here.
        struct Form
        {
            const char *name;
            tones::Place place;
            int more; // added to the lesson's tone
        };
        constexpr Form kHeights[] = {{"Low", {}, tones::Low}, {"Mid", {}, tones::Mid}, {"High", {}, tones::High}};
        constexpr Form kDepths[] = {{"Nearer", {0.0f, -1.0f}, 0}, {"Level", {}, 0}, {"Further into the screen", {0.0f, 1.0f}, 0}};
        constexpr Form kBends[] = {{"Nearer", {0.0f, -1.0f}, 0}, {"Further into the screen", {0.0f, 1.0f}, 0}}; // (level it would be the attack itself)
        constexpr Form kPostures[] = {{"Lying Down", {}, -2}, {"Crouching", {}, -1}, {"Standing", {}, 0}, {"In the air", {}, 1}};
        constexpr Form kChanges[] = {{"Crouching", {}, 0}, {"Standing Up", {}, tones::Stand - tones::Crouch}};
        constexpr Form kShares[] = {{"5 percent", {}, 3}, {"25 percent", {}, 2}, {"50 percent", {}, 1}, {"75 percent", {}, 0}, {"Over 75 percent", {}, tones::Ping - tones::Health75}}; // (the last: L3 and R3 only)
        constexpr Form kFuses[] = {{"Full", {}, 0}, {"75 percent", {}, 1}, {"50 percent", {}, 2}, {"25 percent", {}, 3}};
        constexpr Form kContacts[] = {{"Your Stronghold", {}, tones::Siege - tones::Contact}, {"Unit", {}, 0}, {"Enemy Stronghold", {}, tones::Assault - tones::Contact}};
        struct Forms
        {
            const Form *all = nullptr; // null: it has one form only
            int count = 0, first = 0;  // first: the one it is come to in
        };
        constexpr Forms kOne, kThreeHeights = {kHeights, 3, 1}, kThreeDepths = {kDepths, 3, 1}, kTwoBends = {kBends, 2, 1}, kFourPostures = {kPostures, 4, 2}, kFiveShares = {kShares, 5, 3}, kTwoChanges = {kChanges, 2, 0}, kFourFuses = {kFuses, 4, 0}, kThreeContacts = {kContacts, 3, 1};
        struct Lesson
        {
            const char *name;
            int tone;
            Forms forms;
            float side;    // where it comes from
            Option volume; // it is as loud as this option's sounds
            const char *about;
        };
        constexpr Lesson kLessons[] = {
            {"Horizontal Attack", tones::Horizontal, kThreeHeights, 0.0f, settings::OpponentAttacks,
             "One soft note: low, middle or high, as the attack is low, mid or high. Stepping to the side doesn't avoid most horizontal attacks."},
            {"Vertical Attack", tones::Vertical, kThreeHeights, 0.0f, settings::OpponentAttacks,
             "One hard, solid note: low, middle or high, as the attack is low, mid or high. Stepping to the side avoids most vertical attacks."},
            {"Kick", tones::Kick, kThreeHeights, 0.0f, settings::OpponentAttacks, "One thump, as of a drum: low, middle or high, as the kick is low, mid or high."},
            {"Unblockable Horizontal", tones::Unblockable + tones::Horizontal, kThreeHeights, 0.0f, settings::OpponentAttacks,
             "The sound of a horizontal attack as a chord: one that can't be guarded. It is heard instead of the single note. A move that can be held may begin with it."},
            {"Unblockable Vertical", tones::Unblockable + tones::Vertical, kThreeHeights, 0.0f, settings::OpponentAttacks,
             "The sound of a vertical attack as a chord: one that can't be guarded. It is heard instead of the single note. A move that can be held may begin with it."},
            {"Unblockable Kick", tones::Unblockable + tones::Kick, kThreeHeights, 0.0f, settings::OpponentAttacks,
             "The sound of a kick as a chord: one that can't be guarded. It is heard instead of the single thump."},
            {"Grab", tones::Grab, kOne, 0.0f, settings::OpponentAttacks, "A rising note: a throw, with A+G or B+G."},
            {"Wind-up", tones::WindUp, kOne, 0.0f, settings::OpponentAttacks,
             "A short rush of air: the fighter winds up for an attack, whose own sound follows as it begins. Only some attacks have one."},
            {"8-Way Position", tones::Horizontal + tones::Mid, kTwoBends, 0.0f, settings::OpponentAttacks,
             "Not a sound of its own: where the attacker stands after moving into the screen or out of it. The note of any attack bends up at its end when they are further into the screen "
             "than the other fighter, and down when nearer. Side by side, it doesn't bend. Here it is a mid horizontal attack, bent as far as it goes."},
            {"Health Monitor", tones::Health75, kFiveShares, 0.0f, settings::OpponentHealth,
             "A fighter's health has fallen: one bell at 75 percent, two falling bells at 50, three at 25, and a fast alarm at 5. "
             "L3 and R3 play the same for the health a fighter has left, and a chord of bells over 75 percent."},
            {"Posture", tones::Crouch, kTwoChanges, 0.0f, settings::OpponentPosture,
             "A very short falling sound as a fighter crouches, and a rising one as they stand up again. It tells nothing of the stances that some characters attack from."},
            {"Grab Range", tones::TickStanding, kFourPostures, 0.0f, settings::GrabIndicator,
             "One tick: a fighter has come within reach of the other's grab. The pitch says how they are, from the lowest: lying down, crouching, standing or in the air."},
            {"Out of Grab Range", tones::OutStanding, kFourPostures, 0.0f, settings::GrabIndicator,
             "The tick backwards: the fighter has left the reach of the other's grab. The pitch says how they are, from the lowest: lying down, crouching, standing or in the air."},
            {"Bomb Fuse", tones::Fuse, kFourFuses, 0.0f, settings::Bomb,
             "One dry tick of the bomb's fuse, as of a clock, in Blast Chase. In the mission it ticks from the side of the fighter who has the bomb, faster and brighter the less is left of the fuse."},
            {"Contact", tones::Contact, kThreeContacts, 0.0f, settings::ContactAlert,
             "Two quick strikes of steel, the second higher, on the map of Chronicles of the Sword: one of your units and an enemy unit have met, or your unit is at a stronghold of yours that is under attack, and BATTLE can be chosen in that unit's menu. "
             "With the second strike an octave lower than the first, an enemy has begun to attack one of your strongholds. With it an octave higher, one of your units has begun to attack an enemy stronghold."},
            {"Arrival", tones::Arrival, kOne, 0.0f, settings::ContactAlert, "One soft tap on wood, on the map of Chronicles of the Sword: one of your units has arrived where you sent it, without attacking."},
            {"Ring Edge", tones::RingEdge, kThreeDepths, 0.0f, settings::RingEdge,
             "Wind: an edge of the ring that can be fallen over is near. In a match it goes on for as long as it is, louder the closer it is, from the side it is on. "
             "It is higher when the edge is further into the screen than the fighter, and lower when nearer."},
            {"Wall", tones::Wall, kThreeDepths, 0.0f, settings::Walls,
             "A low, throbbing bass, with soft notes over it: a wall is near. In a match it goes on for as long as it is, louder the closer it is, from the side it is on. "
             "It is higher when the wall is further into the screen than the fighter, and lower when nearer."},
        };
        struct Page
        {
            const char *name;
            const Entry *entries; // null: the lessons
            int count;
        };
        constexpr Page kPages[] = {
            {"Descriptions", kDescriptions, static_cast<int>(std::size(kDescriptions))},
            {"Verbosity", kVerbosity, static_cast<int>(std::size(kVerbosity))},
            {"Sound Effects", kSounds, static_cast<int>(std::size(kSounds))},
            {"Learn Sounds", nullptr, static_cast<int>(std::size(kLessons))},
            {"Advanced", kAdvanced, static_cast<int>(std::size(kAdvanced))},
        };
        constexpr int kPageCount = static_cast<int>(std::size(kPages));

        int g_page = 0, g_row = 0;
        int g_form = 0; // of the lesson come to, if it has several

        // Whether it is about the opponent's fighter.
        bool second(Option o) { return o == settings::OpponentAttacks || o == settings::OpponentPosture || o == settings::OpponentHealth; }

        // A switch that is on or off, not a description that is Automatic or Manual.
        bool onOff(Option option) { return option == settings::ButtonsInterrupt || option == settings::ButtonHelp || option == settings::SaleStatusFirst ||
                                                   option >= settings::UiSounds; }

        int wrapped(int n, int count) { return ((n % count) + count) % count; }
        const Entry &entry() { return kPages[g_page].entries[g_row]; } // not while learning()

        std::string keyWords(uint32_t button)
        {
            const std::string words = bindings::words(button);
            return words.empty() ? "not assigned" : words;
        }

        std::string frames(int n) { return std::to_string(n) + (n == 1 ? " frame" : " frames"); }

        std::string value(const Entry &e)
        {
            if (e.option == settings::UnitSpeechDelay)
                return std::to_string(settings::value(e.option)) + " milliseconds";
            if (settings::isNumber(e.option))
                return settings::isVolume(e.option) ? std::to_string(settings::value(e.option)) : frames(settings::value(e.option));
            const bool on = settings::on(e.option);
            if (e.option == settings::HealthReport)
                return on ? "Verbose" : "Brief";
            if (e.option == settings::AttackTiming)
                return on ? "Active" : "Startup";
            if (e.option == settings::MySide)
                return on ? "Player 2" : "Player 1";
            if (e.option == settings::GrabView)
                return on ? "Opponent" : "Me";
            return onOff(e.option) ? (on ? "On" : "Off") : on ? "Automatic" : "Manual";
        }

        // Comes to a row of the page, and says it.
        std::string row(int to)
        {
            g_row = to;
            if (learning())
            {
                const Lesson &l = kLessons[g_row];
                g_form = l.forms.first;
                return l.name + (l.forms.all != nullptr ? std::string(": ") + l.forms.all[g_form].name : std::string());
            }
            return std::string(entry().name) + ": " + value(entry());
        }
    }

    bool learning() { return kPages[g_page].entries == nullptr; }

    std::string open()
    {
        bindings::refresh();
        g_page = 0;
        return std::string("SC3 Access Settings. ") + kPages[0].name + ". " + row(0);
    }

    std::string move(int step)
    {
        bindings::refresh();
        return row(wrapped(g_row + step, kPages[g_page].count));
    }

    std::string page(int step)
    {
        bindings::refresh();
        g_page = wrapped(g_page + step, kPageCount);
        return std::string(kPages[g_page].name) + ". " + row(0);
    }

    std::string change(int step)
    {
        if (learning())
        {
            const Forms &f = kLessons[g_row].forms;
            if (f.all == nullptr)
                return {};
            g_form = wrapped(g_form + step, f.count);
            return f.all[g_form].name;
        }
        const Entry &e = entry();
        if (settings::isNumber(e.option))
            settings::set(e.option, settings::value(e.option) + step * settings::step(e.option)); // kept within its range: the end is said again
        else
            settings::set(e.option, settings::on(e.option) ? 0 : 1);
        return value(e);
    }

    Sample sample()
    {
        if (learning())
        {
            const Lesson &l = kLessons[g_row];
            const int volume = settings::value(l.volume); // off: to be heard here all the same
            const Form form = l.forms.all != nullptr ? l.forms.all[g_form] : Form{};
            return {l.tone + form.more, {l.side, form.place.depth}, volume != 0 ? volume : settings::kVolumeDefault};
        }
        const Option o = entry().option;
        if (!settings::isVolume(o) || o == settings::Ambience) // (the game's own: heard as it plays)
            return {};
        if (o == settings::RingEdge || o == settings::Walls)
            return {o == settings::Walls ? tones::Wall : tones::RingEdge, {}, settings::value(o)};
        if (o == settings::GrabIndicator)
            return {tones::TickStanding, {settings::on(settings::GrabView) ? 0.5f : -0.5f, 0.0f}, settings::value(o)}; // whose grab it is
        if (o == settings::Bomb)
            return {tones::Fuse, {}, settings::value(o)};
        if (o == settings::ContactAlert)
            return {tones::Contact, {}, settings::value(o)};
        // The player's from the left and the opponent's from the right, as a match begins for player 1.
        const bool attack = o == settings::MyAttacks || o == settings::OpponentAttacks;
        const bool posture = o == settings::MyPosture || o == settings::OpponentPosture;
        const int tone = attack ? tones::Vertical + tones::Mid : posture ? tones::Crouch : o == settings::Pings ? tones::Ping : tones::Health75;
        return {tone, {second(o) ? 0.5f : -0.5f, 0.0f}, settings::value(o)};
    }

    std::string describe()
    {
        bindings::refresh();
        if (learning())
            return kLessons[g_row].about;
        const Entry &e = entry();
        if (settings::isVolume(e.option))
        {
            std::string words = e.on;
            if (const size_t at = words.find('#'); at != std::string::npos)
                words.replace(at, 1, second(e.option) ? "your opponent's" : "your");
            return words + " A volume from 0 to 15, like the game's own; 0 is off.";
        }
        if (settings::on(e.option) || e.off == nullptr)
            return e.on;
        if (onOff(e.option) || e.option == settings::HealthReport)
            return e.off;
        const bool map = e.option == settings::Surroundings;
        return (map ? "Press " + keyWords(keys::kPositionButton) : "Press the context key, " + keyWords(keys::kContextButton)) + ", to hear " + e.off;
    }

    std::string keysInWords()
    {
        bindings::refresh();
        const auto name = [](const char *before, uint32_t button) {
            const std::string control = bindings::control(button);
            return control.empty() ? std::string("not assigned") : before + control;
        };
        std::string window = bindings::control(bindings::kSettingsWindow);
        if (window == "F2") // the key already named
            window.clear();
        const bool hold = bindings::holdOpensSettings();
        std::string engine = "Press F2";
        if (!window.empty())
            engine += (hold ? ", " : " or ") + window;
        if (hold)
            engine += std::string(window.empty() ? "" : ",") + " or hold SELECT + R3";
        const std::string mine = bindings::control(keys::kHealthButtons[0]), theirs = bindings::control(keys::kHealthButtons[1]);
        return "Engine Settings: " + engine + ". Settings: " + name("Hold ", keys::kSettingsButton) + ". Unit Info: " +
               (mine.empty() || theirs.empty() ? name("", keys::kHealthButtons[mine.empty() ? 1 : 0]) : mine + " and " + theirs) +
               ". Context Key: " + name("Press ", keys::kContextButton) + ".";
    }

    std::string discInWords() { return guest::usaDisc() || !settings::on(settings::RegionWarning) ? "" : "This is not the USA disc: fights have no added sounds, and less is read."; }
}
