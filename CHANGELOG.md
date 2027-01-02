# Changelog

Every substantive change and every bug fix of Soulcalibur III Access, newest first. The format follows Keep a
Changelog. Versions are x.y.z (`dll/src/version.h`): the last number goes up with almost every release, the middle one
only for a major change. The first was 0 until 1.0.0. Entries are written for players first: what is
read differently, what was wrong. The cause and the code that changed follow in a short second sentence where it helps
the next person working on it.

Sections: In short (a few lines for players, which become the forum post), Added (new screens or behaviour), Changed, Fixed, Removed. Work not yet in a distributed build goes under
Unreleased; `tools/make_dist.sh` moves nothing by itself and refuses to build while Unreleased has entries.

## [Unreleased]

## [1.0.3] - 2027-01-02

### In short
- Chronicles of the Sword: when L1, R1, L2 or R2 takes you to a fortified stronghold, its level now comes first: "Level 3 enemy west stronghold", "Your level 2 north stronghold". One that isn't fortified (level 1) has its plain name. The level isn't said anywhere else.
- Chronicles of the Sword: fewer words: "East stronghold is lost.", and "main in south" in the list of strongholds as the map opens.
- Chronicles of the Sword, MOVE: after "Too far for one move: go to ... first", Circle sends the unit to that stop, or to the nearer one when two are named. With Button Help on you hear "Circle: Go there."
- Chronicles of the Sword: Contact Alert now also sounds when a unit of yours reaches a stronghold of yours that is under attack, or is there as the attack begins: you can choose BATTLE from then on. Before, it was silent there.
- L3 and R3 in a match: the ping now tells the health too: a chord of bells over 75 percent, one bell from 75, two from 50, three from 25, a fast alarm from 5. It still comes from where the fighter is.
- Chronicles of the Sword: one soft tap on wood tells at once that a unit has arrived where you sent it. Contact Alert on the Sound Effects page is its volume too, and Learn Sounds has it.
- Chronicles of the Sword: the steel sounds now all begin with the same strike, and the second tells which it is: higher as units meet, as before; an octave lower as an enemy begins to attack your stronghold; and, new, an octave higher as your unit begins to attack an enemy stronghold. Learn Sounds has all three, under Contact.
- Learn Sounds is shorter: lying down is now with the other forms of Grab Range and Out of Grab Range, and the pings have no rows of their own, as they are the sounds of Health Monitor.

### Added
- **Chronicles of the Sword: Circle goes to the stop suggested** for a place too far for one move, a stronghold or a point of the road, and sends the unit there. Of two it takes the one closer to where you wanted to go. Before, the stop had to be found with the other buttons, or steered to. Cross still closes MOVE without an order. With Button Help on, "Circle: Go there." is said behind the stop (`suggests()`, `goToStop()` in `chronicles.cpp`, `keys::What::Stop`).
- **A sound as a unit arrives**, part of Contact Alert, with a row in Learn Sounds, "Arrival": one soft tap on wood as a unit arrives where you sent it, on the map of Chronicles of the Sword and attacks nobody there (one that attacks an enemy stronghold has the attack's steel instead). It is short and half as loud as the other sounds, as several units may arrive one after the other; those that arrive in the same moment make one. "MEMORY has arrived." is said as before. (`tones::Arrival`.)

### Changed
- **Player Pings are now the health's own sounds**, from where the fighter is on the screen: with L3 and R3 in a match, a chord of bells over 75 percent, one bell from 75, two from 50, three from 25, and the fast alarm from 5. They bend up as they end when the fighter is further into the screen than the other, and down when nearer. Before, they were two notes that told only the place, one pair for each player. In Learn Sounds the two rows of the pings are gone: Health Monitor has the chord too, "Over 75 percent", and 8-Way Position the bend (`tones::Ping`, `pingOf()` in `cues.cpp`).
- **Learn Sounds: lying down is now one of the forms of Grab Range and of Out of Grab Range**, left of crouching. It had two rows of its own.
- **Contact Alert: the second strike tells which of three things has happened**, the first is always the same. As an enemy begins to attack a stronghold of yours, the second strike is an octave lower than the first (before, both were lower than those for units). As one of your units begins to attack an enemy stronghold, which had no sound, it is an octave higher. An enemy attack sounds once, not for each unit that joins it; yours for each unit of yours. Two of them at once are played one behind the other (`tones::Siege`, `tones::Assault`).
- **Chronicles of the Sword: the level of a stronghold is told by the shoulder buttons alone**, as part of its name, "Level 4 enemy main stronghold. Distance 104. Durability 300/300."; "Level 1" comes behind the name. It is no longer said when the cursor is steered to one, on the open map or in MOVE (`baseName()`, `stateOf()`, `withoutLevel()` in `chronicles.cpp`).
- **Chronicles of the Sword: fewer words with strongholds**: "East stronghold is lost." for "The east stronghold is lost.", "main in south" for "the main one in the south".

### Fixed
- **Chronicles of the Sword: Contact Alert was silent for your units at a stronghold of yours that is attacked**, though they can begin the battle there. A unit sent past such a stronghold is stopped in it by the game, so this was also heard as a unit that walks up to the enemy on the map without a sound. It now sounds as your unit gets there, and when the attack begins with a unit of yours there: then first the lower sound, for the stronghold, and this one right behind it (`contact()` in `chronicles.cpp`, after the game's own rule at `0x2C4F58`).

## [1.0.2] - 2027-01-02

### In short
- Character select: the costume is now said with every character: "LIZARDMAN. COSTUME 1." Before, it was left out when the character before had the same one.
- Versus: the two characters it opens on are read in order: "ZASALAMEL. COSTUME 1. TIRA. COSTUME 2."
- Versus: when both players have the list of bonus characters open, or one has it while the other chooses a weapon, each player's moves are now read. Before, player 2's were mostly silent.
- The menu START opens while you choose a weapon is now read row by row, as it is over the characters.
- Shop: L3 says how much gold you have.
- Shop: rows with the same name, such as "Custom Character +1", are now each read as you move to them.
- Colors have precise names in Character Creation and in Standard Character Color Edit: "dark red", "rich red", "pale rose", "very pale pink". Before, many places of the palette had the same name. The descriptions of custom characters use short ones: "very dark royal blue", "rose".
- Color palettes: L3 opens a Color List, every color by name, in groups such as Red or Blue. Up and Down choose the color, Left and Right a darker or lighter shade of it, L1 and R1 jump between the groups, Cross or Circle takes it.
- A new option on the Verbosity page, Sale Status First (off at first): "Sold out. Defender: 11200" in place of "Defender: 11200, sold out".
- Character Creation: a thing with two colors now has both read, each by its number: "Hair 1: black", "Hair 2: red", where 2 is the band of a ponytail. Before, the second was silent, or read as the first.
- Character Creation: G or R3 on a row now tells what the row is for, as "Upper Torso" means the outer layer, not the upper part: "Outer layer of the body: vests, armor and coats." On the Colors page it also names the thing you wear there, and which part of it each color is on: "Ponytail: the band around the ponytail."
- Standard Character Color Edit: many colors were called by a neighbor's name, more so from green to pink. Now they have their own.

### Added
- **The context key tells the layer of each row in Character Creation**, before the description of the thing worn: "Inner layer of the body, next to the skin" (Lower Torso), "Middle layer" (Mid Torso), "Outer layer" (Upper Torso), the same for Lower and Upper Legs, and what goes in Mask, Chin, Arms, Neck, Waist, Shins and Feet; on an empty row too. Head, Hair, Shoulders and Socks say what they are by themselves (`layer()` in `creator.cpp`).
- **The context key on the Colors page** names the thing worn, which the page doesn't show, and for the 91 things with two colors what each is on: "Magician's Coat: the collar and the lining. Outer layer of the body: vests, armor and coats." Before, it said only the alignment and the temperament there (`aboutColour()`, `looks_portions.inc`).
- **L3 in the Shop says the gold**, "Gold: 63750", in its menus, lists and questions, on the USA disc. The game shows no use for L3 there, and doesn't get it (`keys::What::Gold`).
- **The Color List: L3 in the palette of Character Creation and of Standard Character Color Edit** (USA disc). Its 61 colors by our names (36 for the skin, which is named as the body shows it), with the sounds of our settings menu. They are in groups (Red, Orange, Yellow, Green, Cyan, Blue, Purple, Pink, Brown, Gray, for the skin also Skin tones). Up and Down go through the colors, each in its plain shade; L1 and R1 to the
  first color of another group; Left and Right through its shades, from dark to light ("deep red, rich red, strong red, red"). Cross or Circle
  takes the color: the palette's cursor goes there by the game's own step, and Cross keeps it as ever. Triangle or Square cancels. In Standard Character Color Edit L3 hid the menu from the palette too: there it is now held for a second (`colors.cpp`, `creator::take()`).
- **Sale Status First** (Verbosity, off by default): "Sold out." or "Not enough gold." before the item's name and price, and before the Armor Shop's tab when that is said with it (`takeStatus()`).

### Changed
- **Every shade of the palette has a name of its own**, hue and intensity: "very pale pink, 35, 14", "very pale rose, 36, 14", "very pale salmon, 2, 14" were all "pale pink". 948 of the 972 places are told apart by words; the rest, all grays or nearly so, have a letter besides, A the darker: "gray (A)". Skin colors say what they lean to ("slightly golden light tan"), and more of them need a letter, as they look nearly the same on the body (`colors::named()`).
- **The descriptions of custom characters name the same hues, in short**, with "dark", "very dark", "light" or "pale" at most: "In ultramarine blue: Warrior's Robe. In dark ultramarine blue: Leather Pants." Before, both were "dark blue" (`colors::brief()`).

### Fixed
- **Standard Character Color Edit named many colors as a neighbor of theirs**: 432 of the 972 places of its palette. The game keeps the hue as a number from 0 to 6, and it was read as radians (`costumeColour()`).
- **Two descriptions of women's clothes**: the Fur Bustier has a strap, over the left shoulder, and the Prayer Pants aren't plain, but have a stripe and a row of points around the hems.
- **Character Creation, Colors: the second color of a thing with two was never read.** 91 things have two (21 of the men's, 70 of the women's: hairstyles, glasses, hats, clothes, boots and others). Moving to it said nothing, or the first color again under the same name; its palette was silent, and a color taken for it from the Color List would have been put back. Now "Hair 1" and "Hair 2", as the screen has them, each with its own color (`swatch()` in `creator.cpp`).
- **Shop: moving between rows with the same name said nothing**, such as the Items Shop's several "Custom Character +1". They are one item to the game, so the move is now told by the list's own row (`shop::State::row`), and the price and "sold out" are read from the row selected, not from another of the same name. One of them bought no longer makes the next one "sold out" when it is only too dear (`ownedRow()`).
- **Character select: the costume was said with some characters and not with others.** "COSTUME 1" stays on the screen from one character to the next, so it passed for old text; it was only said when it had changed, or after something without a costume (an empty slot, a memory card, a weapon). Now it is said behind every name, in the list of bonus characters too (`newCharacter` in `announce()`).
- **Versus opened with "ZASALAMEL. COSTUME 1 COSTUME 2 TIRA"**: player 2's costume came before their name. Now "ZASALAMEL. COSTUME 1. TIRA. COSTUME 2". START's menu closed again reads them so too.
- **The menu START opens at the character select was sometimes read as "CLOSE" alone**, and nothing was said as it closed: "1P PAUSE" flashes, and the menu could open while it was off. Now it is always "1P PAUSE. CLOSE", or "2P PAUSE", from the game's own record of who opened it (`startMenu()`).
- **The same menu opened while choosing a weapon could not be used by ear:** all its rows were read at once, and then none as you moved, only some of the help. Now it reads like any menu: "BATTLE COUNT 1P: 3. Set number of battles." As it closes, the weapon is said again (`weaponSelect()`).
- **Versus: with both players in the list of bonus characters, player 2's moves said nothing**, or both rows as one ("ARTHUR: REVENANT"), and player 1's came up to a second late. Beside a player who was choosing a weapon, the list was read three names at a time, and only as it scrolled. Now it is whoever moved: "REVENANT. COSTUME 2" (`bonusLists()` in `screen.cpp`).

## [1.0.1] - 2026-12-31

### In short
- The wind at the ring's edge and the bass near a wall now follow whichever fighter is closer to one, so you also hear when your opponent can be knocked out of the ring. Edge Tracking is gone from the settings.
- With Ambience at 0, a match no longer begins with a tiny burst of the stage's wind.
- Command List: the moves of the bonus characters no longer begin with a stray full stop. They have no names in the game, so you hear the command and the levels: "down back A. low."

### Changed
- **The wind at the ring's edge and the bass near a wall follow whichever fighter is closer to one, you or your opponent.** Before, they followed your fighter alone unless Edge Tracking was set to Opponent, so a ring out from across the ring came without any wind. Same sounds, same volumes (`followed()` in `cues.cpp`).

### Removed
- **Edge Tracking**, on the Sound Effects page: there is nothing left to choose. Its line is taken out of `settings.ini` at the next start.

### Fixed
- **With Ambience below 12, the stage's own sound came through at up to its full volume for a moment** as a match began, and more quietly as the stage select closed: at 0, a tiny burst of noise like our wind's, out of silence. The game sets that volume between our correction, once a frame, and its sound driver; it is now corrected there too (`ambience::again()`, from a wrapper of `0x148098` in `plugin.cpp`).
- **Command List: a bonus character's moves began with a full stop** (". down back A. low."), where the name would be. The game has no names for them, on the screen either. Now "down back A. low." (`spokenMove()` in `movelist.cpp`).

## [1.0.0] - 2026-12-31

### In short
- Blast Chase: the sound for the bomb changing hands is gone, as the blow that passes it on drowned it. The other side now ticks at once instead of after half a second.
- Tales of Souls: a page of the story that comes up while the next fight is loading is read at once. Before, it could stand there for up to five seconds first.
- Chronicles of the Sword: L3 and R3 on the map have a new share of the work. L3 (F) says what the cursor is on, where it is and what lies around it: "MEMORY: 18, 1. Up: enemy central stronghold." In MOVE you hear where the roads lead.
- Chronicles of the Sword: R3 (G) now says how a unit or stronghold is doing, then which units of the other side are near it, with their distance: "Health 300/441. Enemy Cavalry 1, distance 10." On an enemy or its stronghold you hear your own units near it.
- Chronicles of the Sword: in the stories, a speech is read a page at a time and no sentence twice, and whoever speaks again is named again.
- Chronicles of the Sword, chronicle 8: the Halteese soldiers you have to save are no longer called enemies, and you hear when one is attacked, reached, rescued or defeated. Where they stand is told as the map opens, and in MOVE they are on L1 and R1.
- Chronicles of the Sword: units of one kind have a number, "enemy Infantry 2", so you know which one you are targeting. It stays theirs when others fall.
- Chronicles of the Sword: the map no longer falls silent after a battle when every enemy left is attacking.
- Chronicles of the Sword: the enemy's main stronghold, once you have taken it, goes by its place ("your east stronghold"), so "your main stronghold" is always the one you must not lose.
- Chronicles of the Sword: a new option, Unit Speech Delay on the Verbosity page, stops time for up to 5 seconds when L1 or R1 takes you to a unit, so that you can hear about it. Off at first.
- Chronicles of the Sword: warnings no longer cut off what is being read. Everything on the map is read in the order it comes.
- Chronicles of the Sword: moving over several empty places of the briefing's units says "NO DATA" for each, and going round from the first place to the last no longer says another unit's name first.
- Chronicles of the Sword: when a battle opens with a voiced scene (chronicle 10), you hear who you are fighting, and nothing of the stories is left out or read half.
- Chronicles of the Sword: when a chronicle is won and units have joined you, the result's other page (L1 or R1) reads who they are, with level and weapon. Before, only its heading was read.
- Chronicles of the Sword: in MOVE, "Through" names every enemy stronghold on the way, not the first three.
- Chronicles of the Sword: before a battle, both fighters are read whole, also when they have the same job, weapon type or side. The names of your fallen units are no longer repeated after each battle.
- Chronicles of the Sword: where two strongholds would have the same name (chronicle 12), they have a number: "enemy middle west 1", "enemy middle west 2".
- Chronicles of the Sword: an enemy that rides through a stronghold of its own on its way is warned of once, not twice; and a unit's menu opened right after L1 or R1 still begins with the unit's name.
- Chronicles of the Sword: in MOVE, L1, R1, L2 and R2 no longer leave out what is too far for one move. You hear that it is, and which stronghold to go to first. In chronicle 12 they could say "Nothing of the enemy's to go to." with the enemy's main stronghold still standing.
- Chronicles of the Sword: a new sound, two quick strikes of steel, tells at once when one of your units and an enemy unit meet and you can choose BATTLE, over whatever is being said. The same an octave lower tells that an enemy begins to attack one of your strongholds. Contact Alert, on the Sound Effects page, sets its volume.
- Chronicles of the Sword: a save state loaded while the map is open (F7) no longer reads out units as defeated and strongholds as lost.
- Chronicles of the Sword, chronicle 15: choosing the starting places no longer adds a stray "1".
- Chronicles of the Sword: a battle under COIN COLLECTOR (chronicle 17) now says so as it starts, and how many coins you ended with after it: "Coins: 76." Before, bare numbers were read out all through the fight.
- Chronicles of the Sword: when an enemy attacks one of your units that is besieging a stronghold, you now hear which: "MEMORY meets enemy Infantry 1." Before, only the sound told. With several enemies on one unit, the one named is the one you will fight first.
- Chronicles of the Sword, chronicle 20: its map has no strongholds, and nothing said where anything is. Starting places, orders, arrivals, units and L3 now tell it by the part of the map and its forks: "HERO: 1, at the south end of the road."
- Chronicles of the Sword: when a place is too far for one move, you also hear the coordinates of a fork to stop at, where that brings you closer than your own stronghold: "go to your left central stronghold first, or closer, to the fork at 53, 46." L3 in MOVE says where the cursor is.
- Chronicles of the Sword: "K.O.!!" is no longer left out in the second battle of a row, or after loading a save state in a fight.
- Chronicles of the Sword: a unit's menu opened quickly after another's says "Unit Menu. MOVE" again. Before, you heard only the unit, not which row you were on.
- START pressed just as a fight begins reads "1P PAUSE" at once, without "FIGHT!!" as its title.
- Tested with Soulcalibur III Recomp 0.9.3, the latest. 0.9.0 still works.

### Added
- **Contact Alert** (Sound Effects, 0 to 15, 12 at first; the user, 2026-12-28), and a row in Learn Sounds: on Chronicles of the Sword's map, two strikes of steel in the frame one of our units and an enemy unit meet, when BATTLE can be chosen. No words with it; "MEMORY meets enemy Infantry 3." still comes in its turn. An octave lower as an enemy begins to attack a stronghold of ours (the user, 2026-12-30), once for an attack, before "Your main stronghold is under attack." Nothing for our own attacks on strongholds, nor for soldiers to be rescued.
  (`chronicles::contact()`, `cues.cpp`, `tones::Contact`, `tones::Siege`.) In Learn Sounds, Left and Right go between the two.
- **Unit Speech Delay** (Verbosity; the user, 2026-12-27): 0 to 5000 milliseconds in steps of 250, 0 (off) at first. On Chronicles of the Sword's running map, L1 or R1 holds time that long, each press anew. Any other button of the game ends it and still does its own work; L3 and R3 can be used meanwhile.
  It is the game's own hold, the one of START's FIELD MAP (`chronicles::hold()`, `keys::hold()`).

### Changed
- **Chronicles of the Sword: L3 and R3 on the map shared out anew** (the user, 2026-12-28). What is nearest in the four directions, and in MOVE where the roads lead, went from the context key to L3, behind the name and the coordinates. The context key says the condition (health and what a unit is at; durability and how many are inside),
  then the units of the other side within 15 along the road, the range of the warnings. Map Surroundings' explanation names L3 now. (`position()`, `condition()`, `readSpot()`, `healthOf()`.)
- **Chronicles of the Sword: units of one kind are told apart by a number,** "enemy Infantry 1", "Halteese Knight 2", in MOVE, the warnings, the battles' news and what is around. It stays theirs for the whole chronicle; the only one of its kind has none. With the cursor on one: "Enemy Knight 2, NOTUS. Level 22. Health...", before "Enemy, NOTUS. Level 22, Knight. Health...". The number in "MEMORY meets enemy Infantry 3." is that of the one you will fight, also when several stand together. (`kindOf()`, `withSide()`, `facing()`; `tests/explore/chronicle_enemies.txt`.)
- **Chronicles of the Sword: warnings wait their turn** ("Enemy Infantry close to MEMORY."; the user, 2026-12-27). A new one cut off all that was waiting, "Your main stronghold is under attack." too, which was then never heard.
- **Blast Chase's ticks go over to the other side in the moment the bomb changes hands,** not half a second later.
- **Chronicles of the Sword: L3 (F on the keyboard) says what is there before the coordinates:** the unit ("MEMORY: 18, 1.", "Enemy Knight 2, NOTUS: 39, 37."), the stronghold ("Your main stronghold: 26, 3."), or "Road". In MOVE it is what stands where the route ends. Off the roads, the numbers alone. (`chronicles::position()`.)
- **For recomp 0.9.3, the latest:** every route played on it, and on 0.9.1 and 0.9.2, says the same as on 0.9.0, which stays the oldest Access takes (`BUILDING.md`, "Recomp versions").
- **Chronicles of the Sword: strongholds that would have the same name have a number** (the user, 2026-12-28), from left to right, or downwards: chronicle 12 has four in the west and four in the south, and two of each were "middle". All others keep their names. (`placeNumbers()`.)

- **Chronicles of the Sword: soldiers to be rescued are listed as the map opens, and are on L1 and R1 in MOVE,** with your own units and strongholds: "Halteese Knight: 1 south-west, 2 west. Halteese Infantry: 1 north, 2 central, 3 south.", between your strongholds and the enemy's. L2 and R2 have the enemy's things alone. (`toRescue()`, `targets()`.)
- **Chronicles of the Sword: "Too far for one move" can name a point of the road to stop at** (the user, 2026-12-30), by the coordinates L3 says: beside the stronghold of yours when it is closer to where you are going, alone on a map without strongholds (chronicle 20: "go to the fork at 18, 63 first"). Not when an enemy stronghold has to fall on the way. (`stopOnRoad()`; `tests/explore/chronicle20_trip.txt`.)
- For developers: chronicles 16 to 20 of Chronicles of the Sword explored, 16 and 19 without a fault, 17 and 20 with one, 18 with two, below (`tests/explore/chronicle16_map.txt`, `chronicle16_meet.txt`, and the same for 17 to 20; what is in them: `GAME.md`).

### Fixed
- **Tales of Souls: a story page was read up to five seconds late** when the game was loading the next fight behind it: "NOW LOADING", which pulses at the bottom, passed for a fade to be waited out. Now some 20 frames after its text is there, like the other pages. While the game still loads, the page ends with "NOW LOADING", as it did before on most of them. (`noteAlphas()`; route `branch`.)
- **"K.O.!!" was left out when it was the last heading said** (a player's logs, 11 of 16): in the second battle at a stronghold when nothing was read between the two, and after a save state loaded in the fight. The same line twice in a row isn't said, and the announcer's words between them didn't count. A round announced now makes the next heading news,
  and so does a save state, on any screen. (`shouts()`, `g_lastFirst`; `tests/explore/chronicle15_rounds.txt`.)
- **Chronicles of the Sword: the Unit Menu, closed and within half a second opened on another unit, said only the unit,** not "Unit Menu. MOVE", nor "Move unit." on coming back to that row: the closed menu was waited for as if its heading were fading in, and its words were kept as flashing ones. A menu of the map that closes now counts at once (not the stories' pages, which have such a blank moment too). A unit's name that the menu cuts off
  in its first third of a second follows behind the row. (`frameEnd()`, `keepFlashing()`, `chronicles::map()`; `tests/explore/chronicle20_menu.txt`.)
- **Chronicles of the Sword: no place was said on a map without strongholds** (chronicle 20; the user, 2026-12-30): "HERO: 1", "EURYDICE sets out.", nothing behind a unit's distance in MOVE, and L3 there without the roads, as every place was told by the strongholds near it. Now "1, at the south end of the road", "At a fork in the center.", "In the west.",
  and L3 in MOVE says what each road comes to: "Up to enemy Knight 6, down to enemy Knight 9". The map opens with "No strongholds." (`wherePoint()`, `partOf()`, `landmark()`, `nextOn()`, `overview()`.)
- **Chronicles of the Sword: nothing said who attacks a unit of ours that is besieging a stronghold** (chronicle 18): Contact Alert rang and BATTLE could be chosen, but "MEMORY meets enemy Infantry 1." never came, as the unit's state doesn't change, and standing close to the stronghold it was still "Attacking". (`attacked()`, `map()`.)
- **Chronicles of the Sword: of two enemies facing one unit, the wrong one could be named:** the first in the game's table, where the game has the unit fight the one it faces itself. (`facing()`.)
- **Chronicles of the Sword: "0", "116", "113", "107"... all through a battle under COIN COLLECTOR** (chronicle 17, "left south"): the count beside the picture of a coin, which goes up with each hit you land and down with each you take. Now "COIN COLLECTOR." behind "FIGHT!!", as for the other missions the picture shows, and "Coins: 76." once behind "BATTLE RESULT", when the count has stopped. (`endText()`, `coins()`, `battleMission()`.)
- **Chronicles of the Sword: a lone "1" after "HERO: 1, near your main stronghold..."** at chronicle 15's starting places: that map has the number a pixel further left (x 339) than the rule for them looked (over 340; now over 300). (`arrange()`.)
- **Chronicles of the Sword: "HERO is defeated. ABELIA is defeated. ... The left central stronghold is lost."** when a save state was loaded with the map open (the user's log of 2026-12-28): what differed between the two moments passed for news. A jump of the game's frame number now tells of the state, and the map is taken as it is found (`chronicles::loaded()`). Nor does Contact Alert sound for units or a siege that the state already has: it was asked before the jump was seen (`screen::frameBegins()`).
- **Chronicles of the Sword: "Enemy Cavalry 3 close to RIESE." twice within a second,** when the enemy rode through a stronghold of its own on the way (chronicle 12): being inside one ended the warning. Now only staying there does (`warn()`).
- **Chronicles of the Sword: "Level 23, Bandit..." without whose it is,** when Cross followed L1 or R1 so fast that the unit's name hadn't been said (the user's log of 2026-12-28): now "GIRARDOT. Level 23, Bandit..." (`map()`, `listed`).
- **"FIGHT!! CLOSE", then "1P PAUSE. CLOSE"** when START was pressed with "FIGHT!!" still on the screen (the same log): the announcer's words are no title of the pause menu (`build()`).
- **Chronicles of the Sword: who has joined you was never said.** On CHRONICLE RESULT's other page the units' rows stand in the menu's columns, and passed for rows of the menu that aren't selected. Now "Units That Have Joined You: ABELIA, level 21, Sword & Shield." (`joinedUnits()`). The page that announces it, two seconds before, was cut off by the heading after a tenth of a second: it waits for it now. Button Help says "L1 or R1: Units That Have Joined You" where the screen shows the two buttons, which is only when somebody has.
- **Chronicles of the Sword: "Through" left out the fourth stronghold on the way** and any after it (chronicle 11), though the unit has to take them all first (`through()`).
- **Chronicles of the Sword: the page about the second fighter before a battle lacked what the first one's had too:** "DALKIA LUPI LEVEL: 40 Weapon: Blazecleaver", without "JOB: KNIGHT" and "Discipline: Lance", or without the side when both had the same. Each page is now read whole, also after a save state loaded just before it (`fighterPage()`).
- **Chronicles of the Sword: the names of your fallen units were said again after each battle and speech,** "HERO GIRARDOT ABELIA": the game lists them in the corner of the map with an empty bar. "ABELIA is retreating." has said it (`arrange()`).
- **A speech came before its speaker's name** when both were drawn at once ("...pass... AEGE"): the box at the top has the name under the words.
- **"HEALDO"** is now "HEAL-DO": the dot in the name was dropped (`clean()`).
- **Chronicles of the Sword: nobody said whom a battle was against when it opens with a voiced scene** instead of the versus screen (chronicle 10). The name at the bottom of the screen now follows "BATTLE 1", and "FIGHT!!" waits for it (`shouts()`, `chronicles::ours()`).
- **A sentence of the narrator's was left out when the page before had it too:** chronicle 10's introduction ended with "once." instead of its first sentence. Lines there now count by their place as well (`narrated()`).
- **Chronicles of the Sword: "Nothing of the enemy's to go to." with the enemy's main stronghold still standing** (chronicle 12; the user's report, 2026-12-28). The game takes at most 63 points of the road in one move, and L1, R1, L2 and R2 left out everything further away without a word, strongholds of yours too.
  Now: "Enemy main stronghold. Distance 145. Too far for one move: go to your left central stronghold first." The cursor goes back to the unit, so that Cross orders nothing. The stop is on the shortest way in moves the game allows, by your own strongholds; the enemy's only when there is no other way (`firstStop()`, `waysFrom()`; `tests/explore/chronicle12_far.txt`).
- **A speech of only "!!" was left out,** so that the speaker seemed to say nothing (chronicle 10). It is sent to the screen reader as "..." is (`silence()`); "?" in a later chronicle too.
- **"*G" was read before "*Gasp*"** (chronicle 10): a first letter behind any sign now waits for the next ones, as behind dots (`holdTyping()`).
- **Chronicles of the Sword: only the first of several "NO DATA" was said** in the briefing's units (the user's report, 2026-12-27): a row with the same words passed for the same row. The game's own number of the row now tells them apart (`movedOn()`).
- **Chronicles of the Sword: a wrong name first when the briefing's units went round,** "XIAOXIN", then "NO DATA" (the user's report, 2026-12-27): for 3 frames the game still draws the page it has left. The list's words now wait for the new page (`Screen::stale`).
- **Chronicles of the Sword: the map went silent after a battle when all the enemies left were attacking** (chronicle 9, at our main stronghold): no unit's name, nothing in MOVE, neither L3 nor the context key. What we took for the map's clock only counts while an enemy is free to move; time is now told by the game's own flag (`timeRuns()`, `g_ran`).
- **Chronicles of the Sword: two "your main stronghold"** once the enemy's was taken and the chronicle went on (chronicle 9), so that "Your main stronghold is under attack." could be either. The taken one is "your east stronghold" now, by its place (`Base::main`); the README says so.
- **Chronicles of the Sword: an enemy attacking a stronghold in a crowd was only "near" it**, as it stands further off: now by the game's own word for what it attacks (`attacked()`).
- **A line in the middle of a speech was read first, as a heading:** "Am I not strong enough to beat." and then "Damn it! Why?! MEMORY?!" (Luna, chronicle 9). It came of a line that begins with your character's name (`spokenLine()`).
- **Chronicles of the Sword: soldiers to be rescued were called enemies** (chronicle 8, lost with 3 Halteese soldiers), "MEMORY meets enemy Infantry." as one was saved and "Enemy Infantry is defeated." after it. Now "Halteese Infantry", with "is under attack" and where, "MEMORY reaches Halteese Infantry.", "is rescued." or "is defeated."; no warning is given of them. The game marks them itself (`Unit::rescue`, `GAME.md`).
- **Someone the story doesn't name yet, "????" on the screen, wasn't announced,** so that Aurelia seemed to answer herself: now "Unknown".
- **A page of a story that shows only "..." was left out,** and the game seemed to have stopped until Cross was pressed (chronicle 8, after "Shall we just leave this place to them?"). Now "..." is sent to the screen reader as it is; whether it is heard is up to its punctuation settings (`silence()`).
- **Half a line read before the speech it belongs to,** "There's something stran.", when Cross completed it while it was typed: the game marks the box finished a frame before it draws the rest (`holdTyping()`).
- **A unit's name was said by itself, and L3 did nothing for a while, after the cursor was nudged on a unit a few times:** its panel closes and opens each time, and the name passed for flashing text (`keepFlashing()`; `tests/explore/chronicle_nudge.txt`).
- **Chronicles of the Sword's stories: the last sentence of a speech was read twice** (chronicle 7: "How can he let Abelia take all the credit?"), and its second page was told before it was shown. Pages are now one at a time in the box at the bottom too, as at the top (`readStoryBoxes()`).
- **A speech that begins with dots was announced as "...T."** and cut the speaker's name (`holdTyping()`).
- **A character who spoke again within ten seconds wasn't named** (`speaker()`).
- **The briefing's Unit Menu, opened a third time, read "EQUIP CREATION UNIT TYPE ERASE CLOSE" as well:** the list behind it, gone and back twice, passed for flashing text (`keepFlashing()`).
- **"Enemy, . Level 1, HALTEESE...", a unit without a name,** on a stronghold that has units in it (`map()`).

- For developers: an audit of the whole project (`AUDIT-2026-12-30.md`). The sound of a stronghold attacked could have come again in the last frames of the map, when its clock begins anew while an attack goes on: seen in a unit test, never in the game (`anotherAttack()`). The fight's phase and the rules in force are each read in one place (`fightPhase()`, `fight::inForce()`).

### Removed
- **Blast Chase's handoff sound,** and Bomb Handoff on Learn Sounds: it always came in the same moment as the blow that passes the bomb on, and couldn't be heard over it, even as three clear notes twice as loud.

## [0.9.17] - 2026-12-25

### In short
- With the Arcade Edition, the warning about the disc comes before the game is built, not after.
- The list of changes in the update question is left out when it couldn't be downloaded whole.
- If our settings menu is open when the memory card check ends, the keys are said once it is closed.
- The settings window's key is no longer named twice when it is bound to F2.
- Chronicles of the Sword: when a chronicle is lost, its result is no longer begun twice.
- Soul Arena's Blast Chase: the bomb ticks (a single dry click, without a note) from the side of the fighter who has it, faster and brighter as its fuse burns down, and four quick notes run across as it changes hands.

### Added
- **Bomb Cues,** on the Sound Effects page (0 to 15, 12 at first), for Blast Chase, Mission 04 of Soul Arena; both sounds are on Learn Sounds, as Bomb Fuse and Bomb Handoff. The health bells are silent in that mission, as the fuse is the health.

### Fixed
- **The Arcade Edition's disc warning came only after the 20-minute first build:** it has the USA disc's serial. `supportedDisc()` now also goes by "fan mod" in the recomp's words for the disc.
- **A changelog download that broke off was shown as all of the changes.** `changesIn()` returns nothing when the download fails.
- **The keys were never said when our menu was open as the memory card check ended.** They now follow "Settings closed" (`tellKeys()`).
- **"Press F2, F2, or hold SELECT + R3"** with `settings_window = key:F2` in `input.ini` (`keysInWords()`).
- **An update of the recomp would have failed if its release came without a `.sha256` file,** though GitHub's own checksum was accepted for it: the recomp's updater reads that file. It is now written from GitHub's (`update()`). No release has been without one so far.
- **Chronicles of the Sword, a chronicle lost:** its result began with "1733010 Gold. Won every battle..." and was cut off by the page read properly: the heading is drawn 5 frames after the rest, and is now waited for (`arrange()`).
- For developers: `tools/chronicle_state.sh` starts any chronicle from the full save; `tests/save_chronicles` is a card further on in it.
- For developers: an audit of the whole project (`AUDIT-2026-12-24.md`). The walk through the game's tasks is written once (`guest::tasks()`, before in 16 places), as are the launcher's text fields (`window::readByLine()`) and its answers in the log. `run_windowed.sh` no longer takes `--behind`, which had become the default. The pad scripts of `tests/explore/` were all replayed on recomp 0.9.0, and `TESTING.md` says what they do now.

## [0.9.16] - 2026-12-23

### In short
- When a newer Soulcalibur III Access is out, the question whether to update has a text field with what has changed since your version.
- The keys are now said once the memory card has been checked, the engine's settings and L3 and R3 among them. With Button Help off they are not said.
- With another disc than the USA one, a warning is shown once, before the game is built or started.

### Added
- **The question about a newer Access shows its changes** in a read-only field of several lines, "Changes", one Shift+Tab from Yes: the short list of every version after the player's. It is read from the changelog on GitHub before anything is downloaded; when it can't be had, the question is as before (`changesBetween()`, `askWithText()`).
- **A warning for another disc than the USA one,** shown by Play SC3 Access.exe until OK is pressed once. `region_warning` in `settings.ini`, under `[advanced]`, is `off` from then on; `on` shows it again. The discs supported are a list in `bootstrap/src/disc.cpp`.

### Changed
- **The keys are said after the memory card check** instead of as the game starts, by the controller's names: "Engine Settings: Press F2, PS, or hold SELECT + R3. Settings: Hold SELECT. Unit Info: L3 and R3. Context Key: Press R3." Not with Button Help off. "Produced by NAMCO" waits behind them (`speak()`).
- "This is not the USA disc" is said as the game starts only until the warning has been shown: when the game was started without Play SC3 Access.exe.

### Fixed
- For developers: the notes of our releases on GitHub had nothing of what the version changed, only how to install it (`notes()` in `github.py`). Those of 0.9.8 to 0.9.15 were filled in on 2026-12-23.
- For developers: `READING.md` put right where it no longer matched the code; `check_docs.py` allows for `REVIEW.md` being away, as each code review writes it anew.

## [0.9.15] - 2026-12-23

### In short
- A vertical attack is now one hard, solid note instead of four quick plucks, and its unblockable a clear chord.
- My Stance Cues and Opponent Stance Cues, the sounds of crouching and standing up, are now My Posture Cues and Opponent Posture Cues. In Learn Sounds they are one row, Posture.

### Changed
- **The sound of a vertical attack is one hard, solid note.** It was plucked four times quickly, which blurred the chord of an unblockable vertical (`tones::make()`).
- **My Posture Cues and Opponent Posture Cues** are the new names of My Stance Cues and Opponent Stance Cues, as some characters have stances of another kind. The volumes chosen are kept.
- **Learn Sounds, Crouching and Standing Up are one row,** Posture, gone through with Left and Right.
- For developers: the log says when a sound of ours was asked for and couldn't be played ("NOT PLAYED", `player::play()`).

## [0.9.14] - 2026-12-23

### In short
- An attack that can't be guarded now says what it is: the sound of a horizontal, a vertical or a kick, low, mid or high, as a chord instead of the single note. The growl is gone.
- In the settings, Cross and Square lower a value, Circle and Triangle raise it. They no longer close the settings: SELECT does.
- Learn Sounds: Left and Right go round all the forms of a sound, and Cross, Square, Circle and Triangle play it again without speech.
- The bend that tells whether an attacker is further into the screen or nearer is easier to hear. In Learn Sounds it is now called 8-Way Position.

### Added
- **Cross, Square, Circle and Triangle in the settings:** Cross and Square do what Left does, Circle and Triangle what Right does. On Learn Sounds each plays the sound again, without a word (`keys::What::Lower`, `Raise`).

### Changed
- **Unblockable attacks have a sound for each kind and height,** nine in all: that of the attack itself as a chord, heard instead of the single note. Before, all of them growled, and nothing told whether to step or to jump (`cues::toneOf()`, `tones::Unblockable`). Learn Sounds has three rows for them.
- **Learn Sounds, Left and Right go from one form to the next,** and past the last to the first. Before, Left always played the low one and Right the high one, and the middle one was heard only on arriving.
- **Learn Sounds, the four health bells are one row,** Health Monitor: 75, 50, 25 and 5 percent.
- **Learn Sounds, "Attack's Depth" is now 8-Way Position,** Nearer or Further into the screen, and plays a horizontal attack. It played a vertical one, first without any bend: the very sound of Vertical Attack.
- **An attack's note bends by up to 5 half tones instead of 3** when the attacker is further into the screen or nearer, in fights too; so do the ticks of the Grab Indicator. 3 could hardly be heard (`kBendSteps`).
- **Grab View is Me or Opponent**, as Edge Tracking is. It was Player or Opponent; the choice is kept.
- The settings are closed with SELECT, START, L2, R2 or L3; Cross, Square, Circle and Triangle did it too.

## [0.9.13] - 2026-12-22

### In short
- Needs Soulcalibur III Recomp 0.9.0, which it offers to install.
- SELECT and R3 held together for a second open the recomp's settings window (new in 0.9.0): Access no longer talks over it.
- With a disc other than the USA one, you are told at the start that fights have no added sounds.
- The sounds of a fight go by your side: the options are now "My" and "Opponent" instead of Player 1 and Player 2, and against the computer your side is found by itself.
- New option My Side: for two people playing, which fighter is yours.
- The settings and the context key work from the second controller too, so single-player modes can be played with it.
- Character Creation: beards, moustaches, the scar and the eye patch described as they look on the face, now that the recomp draws them there.
- Color Edit: what each color of Zasalamel's second costume is on.

### Added
- **On a disc other than the USA one, the start says so:** "This is not the USA disc: fights have no added sounds, and less is read." The menus speak there, so the silence in fights passed for a fault (a player's report). `menu::discInWords()`.
- **My Side**, on the Sound Effects page: Player 1 (at first) or Player 2, for matches between two people, where nothing tells which of them you are. Route `myside`.

### Changed
- **Either controller has all of Access's keys:** SELECT held opens the settings, and whoever opened them works them until they close (of two SELECTs held at once, only the first counts); R3 describes what is selected, in a versus each player's own as before. Player 2's controller can play the single-player modes, and there neither did anything (`keys.cpp`, `aboutSelection()`).
- **The sounds of a fight go by whose fighter it is, not by the player's number:** My Action Cues, Opponent Action Cues, the same for the Stance Cues and Health Monitors, and Edge Tracking is Me or Opponent. Against the computer the side with the controller is yours (`cues.cpp`, `mine()`); before, whoever was player 2 heard their own attacks and not the opponent's. The volumes chosen are kept. L3 and R3 stay player 1's and player 2's.
- **Descriptions of what is painted on the face, from the face itself:** the eye patch (right eye), Scar (left cheek), Edgemaster Beard; Nobleman Moustache, Baron's Beard and Warrior's Beard, never drawn before recomp 0.9.0, are described for the first time from pictures; the women's Tattoo is on the right side, and Long Hair (Type X) has a pair of strands standing up. Zasalamel's second costume in Color Edit: what A, B and C are on, no longer "Nothing visible changes".
- **Soulcalibur III Recomp 0.9.0 is the oldest Access takes** (0.8.0 before): an older one is offered the update at the start (`kOldestRecomp`).

### Fixed
- **Single-player modes played with player 2's controller:** in Chronicles, L1, R1, L2 and R2 didn't jump between units and strongholds in MOVE, as Access watched the first controller only; nor did it know that such a player had just moved or turned a page, or held Cross in a story, which decides what interrupts and what is said again (`guest::held()`). World Competition's bracket didn't say "Next match" and said a stray "2P", and FIELD MAP in Chronicles' pause menu wasn't read: both looked for "1P" alone.
- **SELECT and R3 held together are left to the recomp**, whose settings window they open since 0.9.0. Access took the R3 for its context key: let go within a second it described what was selected, held longer it sent the game an R3, and in a match it said a fighter's health (`keys.cpp`).
- For developers: `tools/hidden.py` runs a test on a Windows desktop that is never shown, `tools/try_update.py` plays both updates through there with GitHub's real releases (one stopped halfway too), and `run_windowed.sh` doesn't take the focus unless told (`--front`).

## [0.9.12] - 2026-12-22

### In short
- Tutorial: a slide is said as one ("slide B A").
- Button Help: how to turn and move the model, in Character Creation and Color Edit, and Color Edit's zoom.
- Grab Indicator: it ticks closer than before, where a grab is all but sure to land, and no more in the middle of a missed grab's lunge.

### Changed
- **Grab Indicator ticks closer**: from where every ordinary grab landed when tried (A+G and B+G, standing and from a crouch, at three moments), no longer from the furthest a standing one reached. Every pair was measured again: 4 centimetres closer in the middle, at most 46. In 156 grabs of 12 pairs, "in range" was followed by a miss 2 times, 21 before; a grab from further away can still land (18 times, 3 before).

### Fixed
- **Tutorial: a slide was said as two presses** ("down forward K B"), in the lesson Slide Input Moves of all things, which Zasalamel, the one we had tested with, doesn't have. Now "down forward slide K B", as in the Command List: the game shows a slide by a smaller picture (`iconWords()`).
- **Button Help left out lines whose buttons are held together:** "Right stick: Rotate Model. L2 + R2 + right stick: Move Model." in Character Creation; and in Standard Character Color Edit this and the zoom, as another function of the game draws its lines.
- **Grab Indicator said that a grab would reach when it wouldn't**, after a missed grab: its lunge carries the grabber within reach for a moment and back out again (Kilik: 1.84, then 2.10, with a reach of 2.05), and the tick sounded on the way. Now nothing is said during the grabber's own moves; where they end counts.
- Grab Indicator: whoever stood up to 15 centimetres out of reach after being within it was still taken to be within it. Now 10, for no longer than a sway lasts, and not at all as the grabber's move ends.
- For developers: `tools/grab_pairs.py` measures from how far every ordinary grab lands (A+G and B+G, standing and from a crouch, at three moments), no longer how far one can reach; `tools/make_dist.sh --local` builds a version without publishing it. The route `slides` plays a Tutorial combo with Kilik, and `ROUTES_DLL=<file>` plays the routes with another build of the DLL.

## [0.9.11] - 2026-12-22

### In short
- Olcadan's weapon is said as each round is announced.
- Grab Indicator: ticks come from the side of whoever is grabbing, and a reversed tick says when the range is left.
- Tutorial: the lesson's name comes first, and the trainer is read sooner.
- Tales of Souls: no more text from a story branch you didn't take, and no page cut short.
- World Competition: the bonus gold is said once, prize included, and no stray name after a match.
- The opponent is named as a fight loads, also when both fighters are the same character.
- F2: the cheats say their names.

### Added
- **The log says when the PC doesn't keep up with the game** ("SPEED: ... the game runs at 75%"), so that a report of late speech shows whether the game itself was slow (`pace.h`).
- For developers: `tools/run_stories.sh` plays whole stories, `tools/story_faults.py` lists what looks wrong in them.
- For developers: every release writes `dist/Forum.txt`, the version's changes in short as a forum post (`tools/forum.py`), from the "In short" list that each version now has here.
- **A fighter who changes weapons says which one.** Olcadan fights with another character's weapon and moves in each round: "OLCADAN: Tira's ring blade." is said as the round is announced, for either player's fighter (`fight::discipline()`, `looks::weaponKind()`; route `disciplines`).
- **Grab Indicator: the tick backwards as they leave the reach**, with the same four pitches, and two rows for it in Learn Sounds (`tones::OutStanding` and its like).

### Changed
- Prism, the speech library, is 1.0.0-rc1 (commit 4f5d359), 0.18.3 before. Among its changes: NVDA is found in more ways, Dolphin's screen reader is supported (experimental, Prism says), and SAPI and OneCore voices play on the default audio device, not the one for communications.
- **F2's cheats say which one they are**: "Infinite health, 2P: Off.", "One-hit KO", "Send back"; before, only "2P: Off" and the engine's explanation (`engine.cpp`, `row()`).
- **Grab Indicator comes from the other side**: from the fighter whose grab it is, no longer from the one who comes within its reach. Grab View on Player: from your own side.
- **The Tutorial's trainer is read a third of a second sooner**, and so is all that the game types in such a box: as soon as its last letter is there, instead of 20 frames later. The typing itself is the game's, a letter every 2 frames (`textbox.cpp`).

### Fixed
- **Tales of Souls: a page could be read from another branch of the story**, and then again as it should be. The game has a version of a page for each way there, and some begin with the same lines (Xianghua's episode 4); the page's own is now read (`textbox::scrolling()`; route `versions`).
- Tales of Souls: a page with blank rows between its paragraphs was read only as far as it was on the screen (Kilik's, after episode 3's fight), and again from the start once you went on (`readStoryBoxes()`; route `paragraphs`).
- Tales of Souls: as Sophitia's introduction left the screen, a piece of it was said again as if it were a heading ("play with your children.".): a line that ends with a quotation mark wasn't known for a finished sentence (`ended()`).
- The credits' "\RYOBI LIMITED" is "©RYOBI LIMITED".
- Tutorial: on coming back from a lesson, its description was sometimes said before its name.
- World Competition: the bonus gold was said twice, first without the prize ("Bonus: 2100 Gold", then "Bonus: 18900 Gold"). Now once, when all of it is counted.
- World Competition: your character's name was sometimes said by itself after a match skipped with START, before "League Chart" or the tournament's name.
- As a fight loads, the opponent's name was left out when both fighters are the same character.
- Versus: when both players' handicap pages opened, or changed, at the same moment, player 1's was cut off by player 2's; now one follows the other.
- Grab Indicator with Grab View on Opponent used the reach of player 1's grab, not of the opponent's: up to 36 centimetres off.
- After Access has updated itself, the new Play SC3 Access.exe could have taken the old one's closing window for a second start and quit. Found in the code, not seen (`window::alreadyOpen()`).

## [0.9.10] - 2026-12-22

### Added
- **Soulcalibur III Access updates itself.** Play SC3 Access.exe looks for a newer version on GitHub as it starts, asks, and puts it in the place of this one, your settings kept. To turn it off: Automatically update Access, in Advanced. (From the version after this one on.)
- **Chronicles of the Sword: the stronghold that loses the chronicle is named.** In chronicle 5 it is "your bridge stronghold", as the loss condition calls it, wherever it is spoken of, and the list as the map opens says where it is:
  "the main one in the lower south, the bridge one in the upper south-east". No other chronicle has one besides the main stronghold: read from the game's own table of what loses each (`bridgeCounts()` in `chronicles.cpp`).
- **The context key on UNIT TYPE** (Chronicles' briefing) says the unit's grades with pauses: "Move: B. Attack: S. Defend: B. Attack Stronghold: B." The line read by itself stays as the game has it (`chronicles::grades()`).
- **The context key in Standard Character Color Edit** says what the color you are on is for: "Hood, gloves, trousers, boots and trim." (`looks_colors.inc`, from pictures).
- **Grab Indicator**, in Sound Effects: a short tick when your opponent comes within reach of your grab, from where they are. Its pitch says how they are: highest in the air, then standing, crouching, and lowest lying down. **Grab View**: Player, or Opponent to hear
  when you come within reach of theirs. Two rows in Learn Sounds. How far each character's grab reaches each other one was measured (`cues.cpp`).
- **Character Creation's Finish page** says the character's sex and job ("FEMALE BARBARIAN"), which its PROFILE panel shows.
- **Battle Theater** says how many matches the winner has won in a row, "CASSANDRA, 2 wins in a row.", which the screen shows as a small number (`winsInARow()`).
- For developers: `tools/shots.py` takes the pictures for Color Edit (`colors`), and `tools/grab_pairs.py` measures the grabs.

### Changed
- **Free Training's attack data is said with its labels**: "Damage 28 (154%), combo 28, total 46." instead of bare numbers. "(100%)", the usual, is left out, and going back to 0 is no longer said (`announce()` in `screen.cpp`).
- **The engine's settings window (F2) opens with fewer words**: "Engine settings. L1, R1: section. Right: enter. Left: back. F2 or PS: close."
- When an update of the game can't be built, Play SC3 Access.exe offers to play the version you had, which is still there.
- When the recomp's folder was renamed or moved and an old Access's changes are taken out of it, Play SC3 Access.exe says that building takes about 15 minutes, not "a minute or two" (`moved()` in `uptodate.cpp`).
- The colours' names in Character Creation are American like the descriptions: "light gray", not "light grey".

### Fixed
- The pause menu in versus and Tales of Souls said "1P PAUSE" after its first row; now before it, as in Free Training.
- Tutorial: some lessons' moves were left out or said apart from their sentence, when a line began with a button ("Try to break my guard with A + K or a similar move!" was said without its "A + K"). In the MASTER course the start of some lines was said twice, "~" was a sign and not "then", and coming back to its list read all of it.
- Tutorial: the lesson Attacks While Rising said the beginning of its first line twice, and Hold Input Moves said "hold B" by itself and counted its last ten seconds aloud.
- **Command List: every sign is read.** What a move is besides its levels was never said: unblockable, attack throw, special movement, guard break, guard impact, switch to stance (some 1000 moves of all the lists, 12 of Zasalamel's). Special mid wasn't known, and a move with one was read without any levels (Astaroth's Ax Crash). "Neutral" was missing from commands ("up or down neutral B, B"). Checked over all 25 characters' lists.
- A created character's disciplines are no longer all read as their list opens, only the one selected. (They are centred, and two rows began too far apart to pass for one list: `choices()`.)
- The title screen's demo fight says "DEMONSTRATION" and "PRESS START BUTTON" once each, not over and over (`demoOnce()`).
- **The credits** are read line by line as they scroll in, each once, none cutting off the one before. They were taken for a menu, and some names even for Controller Settings' buttons ("Circle Cross Triangle...") (`credits()`, `nameButtonRows()`).
- Chronicles: the first unit's name is no longer said by itself just before "CHRONICLE BRIEFING".
- "PREPARE TO DEFEND YOURSELF!!" has no full stop in the middle any more.

## [0.9.9] - 2026-12-20

### Added
- **The wind at the ring's edge and the bass near a wall never sound the same twice.** The wind has gusts that come at their own times, each with its own length and strength, and its texture goes slowly from airy to a little whistling. Over the wall's bass ring soft notes, like a bowl that is struck: four of its own each time a wall is come to, one after the other at uneven moments, and one of the four changes after each round. They tell nothing by themselves, and are kept from passing for an attack or a bell: low, slow to come in, long and much softer. What tells the distance, the side and the depth is as before; the bass, whose loudness rose and fell by itself every second and a half, is steadier (`tones.cpp`).

### Fixed
- For developers, three faults in the tools, none in the mod. `tools/github.py`: a name of this PC at the very end of a string in the zip went unseen (no zip handed out has one: 0.9.7 and 0.9.8 were searched again); and after
  `README.md` was published alone, the next version would have undone a change that somebody else had made to a source on GitHub before that, without a word. `tools/log2pad.py`: L3 and R3 came out as "0001" and "0008", for which the engine
  refuses the whole pad script; any other button without a name now stops it. `docs/REVIEW.md` has the code review that found them, and how to do one.

### Changed
- **Every description of ours is written anew**, from new pictures: the characters in both costumes, the weapons, the stages, the Art Gallery, and the items and faces of Character Creation, which the Armor Shop says too. They say more: two or three sentences instead of one short one, the most telling thing first; only plain things, such as socks, have less. Created characters, which have many parts, are said with the first sentence of each, so they are as long as before. The lists of what a ready-made outfit puts on are as they were.
- For developers: `tools/shots.py` takes the pictures of Character Creation too (`male`, `female`, `malefaces`, `femalefaces`), and `looks_test` and `creator_test` check how long every description is.
- **Ambience is a volume**, from 0 to 15 like the others, instead of on or off: how loud the sounds of the stages are (wind, water, crowds), in fights and at the stage select. 12, the default, is as the game has them, and 0 is off. Who had it off has it at 0 (`ambience.cpp`, `settings.cpp`). For developers: `tests/ambience_test.cpp`, `tests/explore/ruin.txt`.
- **Learn Sounds plays the wind and the wall's bass for 3 seconds**, not 1.2, so that a gust or a note is heard. The piece is made while it plays (`tones::Voice`).
- For developers: `CLAUDE.md` has only what every session needs, and which page to read before which work. Its other rules are in the pages of the work they are about: tests in `docs/TESTING.md` and
  `docs/ROUTES.md`, versions in `docs/BUILDING.md`, and three new pages: `docs/GUIDELINES.md` (what the mod must always be), `docs/COMMANDS.md` and `docs/DOCUMENTING.md`.

## [0.9.8] - 2026-12-20

### Added
- **The buttons that a screen shows are read**: "L1 or R1: Change Costume. SELECT: ICON DATA." In the menus, the character and weapon selects, Soul Arena's missions ("L1: Details. R1: Difficulty."), the Shop, the Museum,
  Character Creation and everywhere else that has them; nothing where the screen shows none. Cross, Circle, Triangle and Square are left out where they only go on or back (Confirm, Next, Back...), and the D-pad where it only moves through a menu, as everywhere. They come last, behind descriptions too, once on each visit to a menu, and again only if a press cut them off, once you rest. **Button Help**, on the Verbosity page, turns them off. (`buttons.cpp`; the
  pictures are no part of the labels drawn, so the line is read from the game's own text, `hintLine()`.)
- **Soulcalibur III Access is on GitHub**: https://github.com/Bartholomue/Soul-Calibur-3-Access has the source to build it, the README, this changelog, and the zip of each version published there, under Releases.
  For developers: `tools/make_dist.sh` publishes each version it builds, with `tools/github.py`, which makes the README there from the zip's, and then pulls the user's own clone.
- For developers: `tools/log2pad.py` makes a pad script of what a player pressed, from their log.

### Changed
- **The sound of a kick is one thump, as of a drum.** It was two in quick succession, which sounded like two sounds rather than one. (`tones.cpp`.)
- The stages with a variation say the buttons for it: "L1 or R1: STAGE VARIATION".
- Buttons that were read as part of a screen's text ("L1 Details R1 Difficulty", "START BUTTON: Briefing Menu") are read as button help now, or not at all ("Cross or Circle Next"), and "SELECT: ICON DATA" at the weapon select is read again.
- The README no longer says that this is a test version, nor that a wrong or early press in a story scene does no harm: that was incorrect.

### Fixed
- **The Command List's demonstrations could sound from the wrong side**, such as Astaroth's Bear Tamer from the right, on stages where the fighters stand along the other axis (Ling-Sheng Su Temple Ruin). The "current" view is not the fight's
  while a move is shown, but one that always looks the same way; the fight's own is read now. 0.9.2's fix for Ax Volcano had only hidden it. (`kView`, `cues.cpp`.)
- The title screen could be read as "SELECT BUTTON: ICON DATA" after a reset from the weapon select.
- The README said that a story scene's buttons are said just before they appear. Since 0.9.7 they are said as they appear, unless Quick Time Handicap is raised.
- For developers: `sh dll/build.sh` without a recomp says what to do (unpack one, or set `RECOMP`), where it named a page that isn't on GitHub.

## [0.9.7] - 2026-12-20

### Added
- **Chronicles of the Sword: L3 (F on the keyboard) says where the cursor is on the map**, as two numbers: "18, 1" is 18 to the east and 1 to the north, from the south-west corner of the roads, in the same measure as distances. On a unit or a stronghold it is where that is, and in MOVE where the route ends.
  It works as the context key does: when you let go, and held for 60 frames it is sent to the game. (`chronicles::position()`, `keys.cpp`.)
- **The Tutorial's timer is said again as it turns red**, at 5.

### Fixed
- **Practice's settings (the opponent's first action, stance, guard...) were late, or not said at all**, when a window opened over another: CROUCH's NORMAL, GUARD, GUARD ALL and RANDOM GUARD were heard only by their explanation, half a second late. The row underneath goes on blinking, and passed for the one selected. The row
  now comes from the game's own list, one frame after the press, in the whole pause menu (`rows.cpp`).
- **Chronicles of the Sword, the Unit Menu's ERASE: its question was never said** ("Removing a character from the unit will delete its character data. Is this OK? No"), nor Yes or No as you moved between them. Both are said now, the answers one frame after the press. The list of units is drawn behind the
  question with its selected row blinking, so the screen never came to rest; it is left out now (`chronicles::arrange()`).
- **Chronicles of the Sword, EQUIP: arrowing between weapons lagged.** The name is said one frame after the press (it was 8), and the effects and the description 6 frames after that (28).
- **The Tutorial: buttons in the trainer's words were said as quick-time prompts**, over the sentence they are in: "A", "A B", "A B K" for "A, B, and K.". They are read in their sentence (`dropNamedIcons()`).
- **The Command List: a move's demonstration (Cross) said its button as a quick-time prompt**, "B", as it began.
- The Tutorial: moving quickly through the lessons read rows that were not selected. The selected one is said one frame after the press.
- **Mode Select, the menus under it, Options, and Chronicles of the Sword's menu and briefing (the units, the Unit Menu, UNIT TYPE) answer faster**: the row is said one frame after the press, where it took 4 to 8, its explanation or details after 4. It comes from the game's own list now, not from the row's blinking.
- The pause menu's heading and its first row are said together as it opens: "1P PAUSE. CLOSE", 11 frames after START. They could be said apart, the row cutting the heading off.

### Changed
- **Quick Time Buffer, in our settings, is named Quick Time Handicap, and is 0 at first** (the user's wish; it was 4): a quick-time event's buttons are read as they appear, unless you give yourself up to 8 frames. A value saved before stays as it is.
- **`settings.ini` is cleaned at each start**: what is no setting (any more), or has no value that can be used, is taken out of it. Nothing you chose is lost: a setting that got a new name keeps its value. (`settings::load()`.)
- A weapon's effects in EQUIP come in the same order as at the weapon select.
- For developers: our licence is in `docs/` (the user moved it), and `make_dist.sh` takes it from there; it ships where it did. The routes `pause`, `tutorial` and `moveunits` play the above, and `tests/explore/tutorial_lessons.txt` plays on into the lessons. How the Tutorial tells whether it listens to the character or the menus is in `docs/GAME.md`.

## [0.9.6] - 2026-12-19

### Fixed
- **F7 on an empty save slot** (the recomp's key that goes back to a saved moment) said "The engine has closed the game.", but the recomp that Access now needs goes on playing. It says "Nothing is saved in slot 3". What was there only to let
  those last words finish is gone (`speech::letFinish()`).
- **The first of our own sounds in a fight was late**, by about three frames and more on a sound device with a high rate: all of them were made as the first was wanted (55 ms at 48000 Hz, 260 at 192000). They are made as the game starts now, on a thread of their own,
  and kept in memory until it closes (`player::start()`); after a change of the sound device, as the new one is opened, if it has another rate.
- **Saving the recomp's video settings or controls (F2)** read out the whole folder of the file. Only the file's name is said now.
- `Play SC3 Access.exe --no-update` without a recomp wrongly blamed the internet connection: 0.9.5 said "Soulcalibur III Recomp is not installed, and GitHub could not be asked for it ()", with nothing in the brackets, though it had never
  asked. It now says that the recomp is not installed, and to start it without `--no-update` to download it.
- `Play SC3 Access.exe --recomp <folder>` with a wrong folder kept it for good, so every later start failed ("The recomp folder ... has no release in it."). It is kept only when a recomp is there, and that message comes with `--no-update` too.
- Every message and question of `Play SC3 Access.exe`, and what was answered, is in its log now, and a build that ends without a game says so instead of closing silently.

### Changed
- The README no longer speaks of an old recomp's loud stages, and Chronicles of the Sword's list of strongholds is spelled as the rest is ("in the center").
- For developers: the titles of the windows and dialogs that a test opens begin with "TEST - " (the user's wish): one had passed for their own. `SC3_ACCESS_TEST_WINDOW` does it for `Play SC3 Access.exe`, and `tools/apply_test_hooks.py` for the game in `work/recomp`; a player never has either. `tools/try_window.py`
  checks the titles and the messages when there is no recomp, and closes whatever a failed check leaves open.
- For developers, from an audit of the whole project: what was written twice is there once (`drawnAs()`, `dropTaken()`, `ownItem()` and `lookAgain()` in `screen.cpp`, the fighters' block in `guest.h`, the menu's words for both players, the two run scripts' options in
  `tools/run_options.sh`, with which `run_windowed.sh` too refuses a `--cards` that isn't a memory card). `tools/unused.py` leaves out what a header marks "for the tests". `tools/press_sounds.py`, which could no longer run, is gone, as is the report of a bug that is fixed. `overlay::kPatched` is the one list of the files that older versions changed. The audit's report is
  `docs/AUDIT-2026-12-19.md`; each audit leaves one from now on.

## [0.9.5] - 2026-12-19

### Changed
- **Soulcalibur III Recomp 0.8.0 or newer is needed**: an older one is asked to update as the game starts, which takes about 15 minutes. It fixes two faults that we reported: the keyboard no longer plays the game behind the F2 settings window (#140), and one
  picture of the Art Gallery is no longer drawn shifted (#141). Our own filter for the first is taken out (`padRead()` in `plugin.cpp`).
- That picture (Illustrations, page 5, the last of the first row: the man with the golden fan) is described again, from the whole picture.
- **Nine things painted on the face in Character Creation are described as they really look**: Japanese Eye Patch, Scar, Moustache, Samurai Moustache, Scruffy and Edgemaster Beards, Swirly Cheeks, Blush and Tattoo. Their descriptions came from their names alone,
  as the game engine doesn't draw them on the face; they now come from the paint itself.
- For developers: `--menu` starts `run_headless.sh`, `run_windowed.sh` and `run_keys.py` on Mode Select, from a save state that `tools/menu_state.sh` makes and keeps up to date; `run_keys.py` has `--cards` too. The route tests start there too, but for `pause` and `select`, which play the boot without and with a save (`.boot`; `check_docs.py` wants one of each).
- For developers: `docs/ROUTES.md` says what each route test is for and what it plays, and `check_docs.py` fails for one without. `tools/which_routes.py` puts bugs into a copy of the source and tells which routes catch them;
  with it, five routes that added nothing were removed (ab, controller, same, mission and missiondetails): 57 are left.

## [0.9.4] - 2026-12-19

### Added
- **The ring's edge and walls are heard.** Near an edge that can be fallen over, wind blows; near a wall, a low bass throbs. Both go on for as long as the fighter is near, louder the closer, from the side the edge or wall is on, higher when it is further into the
  screen and lower when nearer. Ring Edge Cues and Wall Cues, on the Sound Effects page, are their volumes (12 at first, 0 is off). They come from the stage's own collision data, read each frame (`ring.cpp`; `GAME.md`, "The ring's edge and walls").
- **Edge Tracking**, on the same page: whose fighter those two follow, Player 1 (at first) or Player 2.
- Both are on the Learn Sounds page. For developers: the route `edges`, `tools/ring.py` and `tests/explore/ring_outs.txt`.

### Changed
- **The sounds of a fight are softer.** Every one was made anew, in layers, beginning bright and ending round, without the harsh high part they had; what each means is the same. A vertical attack is now a note plucked four times, a kick two thumps, a wind-up a rush of air.
- **Learn Sounds plays a sound as you come to it** with Up or Down, in its middle form, instead of the menu's own sound. Left plays its low form and Right its high one; a sound with one form plays again. The four health bells, and crouching and standing up, have a row each.
- For developers: this changelog is in `docs/` (`check_docs.py` does not check the names in it: it is history; in the other documents it refuses a numbered zip of ours), the licence in `work/`, and `UPSTREAM.md` holds the settled reports as a line each.

## [0.9.3] - 2026-12-18

### Changed
- **On Startup, an attack sounds two frames after it begins**, not at once, and so does a wind-up in either timing. A+G or B+G pressed a frame apart begins as an A or a B: that sounded, then the grab. Now the grab alone does,
  two frames after the first press, as the wait goes on when the game swaps the attack. An attack given up within two frames makes no sound.
- **On Active, an attack sounds two frames before it can hit**, not three.
- For developers: the route `uneven`.

## [0.9.2] - 2026-12-18

### Added
- **Crouching and standing up** make a sound: a very short falling one, and a rising one. Player 1 Stance Cues (0 at first) and Player 2 Stance Cues (12), on the Sound Effects page, are their volumes, from 0 (off) to 15. Attacks that duck make them too.
- **A wind-up has its own sound**, a short burst of noise: some attacks (Astaroth's Hades Cannon) begin with a move that only winds up, and the attack's own note follows as it begins.
- Both are on the Learn Sounds page. For developers: the routes `stance` and `demonstration`.

### Changed
- **Vertical attacks are chopped in four quick pieces**, to be told from the horizontal ones and the kicks' two taps more easily.
- **The attacks' options have new names**: Player 1 Action Cues, Player 2 Action Cues and Action Cue Timing, instead of Attack Vector. What was chosen is kept.

### Fixed
- **Hades Cannon sounded twice**, and some moves that are no attack sounded like one: a move without an attack of its own was given the last attack's (the fighter's pointer still has it). Each move's attack is now looked up in the character's own file.
- **An attack could sound from the wrong side** in the Command List's demonstrations (Ax Volcano): the camera stands still there, and a long lunge goes past the middle of the screen. The side is now the side of the opponent the fighter is on,
  which also follows when the two change sides.

## [0.9.1] - 2026-12-18

### Added
- **Attack Vector Timing**, on the Sound Effects page of our settings: whether an attack sounds on its startup frame, the moment it begins (Startup, as before and at first; a handicap override), or on its first active frame, when it can hit (Active).
  Active is sent three frames early, the time a sound takes to the speaker, so that it is heard as the attack can hit; one stopped before that makes no sound. Missed attacks and grabs sound like the ones that land.
- For developers: the routes `held` and `active`, the pad scripts `held.txt` and `combo.txt`.

### Fixed
- **An attack that can be held sounded twice**, as the button went down and as it came up (Astaroth's A, B and K): the game swaps one move for another then. It is one attack, and sounds once, unless the swap changes
  what it is: an unblockable attack let go early growls, then sounds as what it has become.
- **Some attacks growled as if they couldn't be guarded** (the second A of Astaroth's A, A): they are unblockable for one frame, and stay it only when held. The growl now waits for the attack's third frame; the other sounds still come on the first.
- **Free Training's attack data was misread in a combo**: "28: 26" and "2ND NONE" instead of the damage. The panel's totals are yellow, as a menu's selected row is. A combo is read as it ends: "37 (100%) 37 18 55 37".
- **The same damage twice in a row was silent the second time** in the attack data. Each hit's damage is said now.

## [0.9.0] - 2026-12-18

### Added
- **Sounds for the fight**, each an eighth of a second at most, from where the fighter is on the screen, left to right and by distance:
  - **attacks, as they begin**: high, mid and low attacks are high, middle and low notes; horizontal ones are soft, vertical ones bright, kicks two quick taps; a grab rises, and an attack that can't be guarded growls.
    **This is a handicap override**: you hear an attack before it can be seen. Player 2's are on at first, player 1's off;
  - **health**: one bell at 75 percent, two at 50, three at 25, and a fast alarm at 5;
  - **L3 and R3** also play two notes from where that fighter is. The second is higher when the fighter is further into the screen than the other, lower when nearer. An attack's note bends up or down in the same way.
- **A volume for each of them** in our settings, on the Sound Effects page: Player 1 and Player 2 Attack Vector, Player 1 and Player 2 Health Monitor, Player Pings. They go from 0 (off) to 15, as the game's own volumes, and changing one plays it.
- **Learn Sounds**, a new page of our settings: a row for each of these sounds. Left and Right go through its forms (low, mid, high; 75 to 5 percent; level, further, nearer) and play each, and the context key explains it.
  How it all works: `docs/READING.md`, "The fight's sounds" (`cues.cpp`, `tones.cpp`, `player.cpp`).
- For developers: `tools/try_sounds.sh`, the `cues` route, `tests/cues_test.cpp`, and the new options in the menu's test.

## [0.8.4] - 2026-12-18

**Needs Soulcalibur III Recomp 0.7.0 or newer**: with an older one, `Play SC3 Access.exe` asks to update it first (about 15 minutes).

### Added
- **The engine's settings window (F2, or the controller's PS button) is read again**, all of it this time: the sections, each setting with its value and the
  recomp's own explanation, a new value as it changes, Save states, Memory cards, the quit question. It reads what the recomp itself tells (`on_focus`, `engine::focus()`),
  where 0.8.2 had lines of its own in the engine.
- **While that window is open the game gets no keys**: the recomp held only controllers back, so on the keyboard the arrows also moved the game's menus behind it, and
  Enter started the game (`padRead()`; how to take it out when the recomp does it: `docs/BUILDING.md`).
- **A new page of our settings, Advanced**, with "Automatically update game engine" (on by default). Off, `Play SC3 Access.exe` no longer looks for a newer recomp.
- For developers: a pad script that plays fourteen attacks one by one (`tests/explore/attacks.txt`), and what the game keeps of an attack in memory (`docs/GAME.md`).

### Changed
- **Soulcalibur III Access is now a plugin of the recomp**, and changes nothing of its source. Copying a newer version over the old one no longer has the game
  built again, and updating the recomp from SC3 Launcher.exe keeps the speech. The first start after 0.8.3 or older builds for a minute or two once, to take the old code out.
  The overlay and the tap are gone; `loader/`, `dll/src/plugin.cpp` and, for the tests, `tests/hooks/` take their place.
- **The question about a newer recomp**: No now keeps your version and stops looking for updates (the Advanced page turns it on again); Cancel or Escape asks again
  next time. Up to 0.8.3 Escape skipped that version for good.
- **46 pictures of the Museum's Art Gallery are described anew**, in more detail: recomp 0.7.0 shows them full screen at last, and they had been described from their
  thumbnails. Several were wrong: a jester's "ring blade" is a pair of tambourines, the "figure with green hair" is Tira. One picture (Illustrations, page 5, "a white-haired man
  in a pale green coat") is still drawn shifted by the recomp, and still described from its thumbnail.
- **F10 while the game isn't paused** says nothing (it does nothing). It said "only when paused"; the recomp doesn't tell plugins of it.

### Fixed
- **In the Items Shop the context key repeated what the shopkeeper had just said**: it now says nothing there, as there is nothing to add. Weapons and armor keep their descriptions.
- With recomp 0.6.0 or newer, 0.8.3 took out the recomp's own fix of the F2 window's navigation: it is put back.

## [0.8.3] - 2026-12-18

### Removed
- **The engine's settings window (F2) is no longer read**: 0.8.2's reading was too spotty (the user's call). Opening it says "They can't
  be read yet" again, as in 0.8.1. The overlay's lines in the engine, and its fix of the window's navigation, are taken out of a game
  0.8.2 built, which is built again at the next start. The code is kept, behind one switch in each overlay (`ROWS_ON`, `kRowsOn`), for when
  TheBozos answer the bug and the suggestions sent to them (issues #132 and #135).

## [0.8.2] - 2026-12-18

### Added
- **The engine's settings window (F2, or the controller's PS button) is read**: each setting as the focus reaches it, with its value, the
  part of it chosen (an arrow, a button, a check box) and the engine's own description; the new value as it changes; the section as LB
  or RB changes it; the quit question; Save states' slots and their Save and Load; Controls' "+" as "Add a binding". A number the window keeps counting (the Frame rate's "Game's (108)") is said once, not each time
  it changes. Lines the overlay puts into the engine's widgets (`settings_tabs.cpp`, `panel.cpp`, the recomp's `sc3_settings.cpp`) send
  them through `tap/sc3_access_rows.h`; `engine::row()` chooses the words.

### Fixed
- **In the F2 window a controller or the keyboard reached only the buttons at its foot and the sliders**: the switches, the choices,
  the arrows and the key caps were left out of ImGui's navigation by the engine (its `InvisibleButton`s without
  `ImGuiButtonFlags_EnableNav`, BozoEngine 0.7.64). The overlay adds the flag; it is a bug of theirs, to report.

## [0.8.1] - 2026-12-18

### Changed
- **Holding SELECT opens the settings anywhere, in a fight too** (the user's wish): in 0.8.0 it did nothing in a fight or on Chronicles'
  map while time ran, in silence. The game doesn't pause for it. A fight beginning no longer closes the menu; a quick-time prompt still
  does. In `keys.cpp`, `frame()` is told of the prompt; the `settings` route opens and closes it in Free Training's fight.

## [0.8.0] - 2026-12-18

### Added
- **The fighters' health:** during a match, and in its pause menu, L3 says the health of player 1's fighter and R3 that of player 2's: "TAKI, 200." (a round starts at 240). Either player's L3 and R3 do it, and the game doesn't get them then.
  The health is the game's own (`fight::health()`); the name is the one the versus screen or the bars drew, else the character's by their number (`looks::characterName()`).
- **Settings, Verbosity: Health Report**, Verbose ("TAKI, 200.") or Brief ("200").
- **Settings, Verbosity: Quick Time Buffer**, 0 to 8 frames, 4 by default: how long before a quick-time event's buttons are drawn they are said ("4 frames"). 0 says them as they appear.
- **The Art Gallery's pictures are described:** the context key says what the picture you are on shows, on its page or full screen, and with
  **Settings, Descriptions: Museum Pictures** on Automatic it is said as you move. All 160, written from the full save's pictures
  (`looks_gallery.inc`, by the game's category and number for each, `museum::State`); the movies are left out. The recomp doesn't draw 46 of
  them full screen, and shows the picture before: those are described as the game means them, from their thumbnails (`GAME.md`). For
  developers: `tools/shots.py pad gallery` takes the pictures; the route `gallery` presses the context key on the grid and full screen.
- Our licence: MIT (`LICENSE`), in the zip as `SC3Access\licenses\SC3Access.txt`.
- For recomp 0.5.0, the latest: checked, and every route played on it (`BUILDING.md`, "Recomp versions"). Its new Modern interface wasn't tried.

### Fixed
- **Character Creation and Standard Character Color Edit: L3 hid the menu in silence**, leaving Up and Down doing nothing. Now "Menu hidden. L3
  brings it back." is said, and the page is read again when it comes back. More needed now that L3 always reaches the game there. From the
  game's state (`creator.cpp`, `0x467104` and Color Edit's task: `GAME.md`); the routes `creator` and `coloredit` press it.

### Changed
- **The settings open with SELECT held alone for 90 frames** (a second and a half), Tab on the keyboard, instead of L3. SELECT still reaches the game at once, so the game's own SELECT and START+SELECT work as ever; L3 is the game's everywhere but in a match. SELECT, or any other button, closes them.
- **Removed: Access Keys**, the settings page that chose other buttons for the two keys. A `settings.ini` that still names them is read without trouble, and they are left out of it at the next save.
- The braille display joins a line to the one before it for 30 frames, not half a second: it counts the game's frames (`braille.h`), and `Play SC3 Access.exe`, which has none, the clock's at 60 a second. The README gives our durations in frames.
- `docs/AUDIT.md` brought in line with the project (not an audit): four routes at once, the programs' sizes, our licence, the rules on
  frames and on the recomp, and what `work/` may hold.
- Every pad script that opened our settings with L3 now holds SELECT; the route `sounds` changes one page less (Access Keys gone).
- The README tells Steam users to turn off "Enable Guide Button Chords for controllers", which keeps the PS button from the game.

## [0.7.23] - 2026-12-17

### Added
- **The Shop: the context key in a counter's menu** (Buy weapons, Save...) describes the keeper beside it. They are three of the bonus characters: "HUALIN. A young Chinese woman with black hair in two buns..." at the Weapons Shop, LYNETTE at the Armor Shop, both as in their first costume, and VALERIA at the Items Shop, in a dress of the Shop's own (`looks::shopKeeper()`).
- For developers: the routes `random`, `missionbuttons` and `subtitles`; `context` goes on to the Armor and Items Shops' menus. `tests/save` is the user's card of 2026-12-17; the one of 2026-12-11 is `tests/save_early`, for the routes `shop`, `dear`, `counters` and `missiondetails`, which need things not yet bought or won.

### Fixed
- **Museum, Battle Theater: RANDOM and RANDOM CREATION** at the character select were said 8 to 36 frames after the move, behind other words, and going back to one could say nothing at all; RANDOM CREATION's last words, "at random.", were left out. Now "RANDOM. Regular characters will be selected at random." comes at once on every move.
  The panel is known from its picture in RAM (`select::Player::random`), and the drawn words, which fade in late, are left out (`dropRandom()`).
- **Soul Arena, Mission 06 (WISP SHOOT): "A B K" before its details.** The text names the buttons itself, "Use Soul Charge (A + B + K)", and the game draws their pictures again over it, which were read first. A picture the text has named is no longer read (`Item::buttons`, `joinIcons()`).
- **Options, System Settings: "OFF" cut into "SUBTITLES"** a moment after it when the cursor came back to it. With only two rows, the value had passed for the menu's usual colour for the first frames; now "SUBTITLES: OFF" is said whole, at once. (`valueOf()` leaves the selected row's line out of `usualColour()`.)

## [0.7.22] - 2026-12-16

### Added
- **Braille:** with a screen reader that has a braille display (NVDA, JAWS and others Prism knows), everything said is shown on the display too, from the game and from `Play SC3 Access.exe`. A line that follows another straight away, such as a menu item's description, joins it, so the display begins with the item: "Single Player Modes. Tales of Souls Play through each character's unique story." The README says how to keep NVDA from taking them off the display after a few seconds.
  Our speech thread now calls Prism's speak and braille one by one when the backend has braille (`speech.cpp`, `braille.h`; unit test `braille_test`).

### Fixed
- With a screen reader whose braille half fails (JAWS without a display, say), a line could be spoken twice: Prism's output spoke it, failed on braille, and we spoke it again. Each is now called once, and a braille error is logged once.

## [0.7.21] - 2026-12-14

### Added
- **Museum, Art Gallery: every move is answered.** Moving among the pictures said nothing. The pictures have no names on the screen, so it says what can be seen of them: "Picture" or "Locked" (a blank tile), with the page when it changes: "Page 2/5. Picture".
  A picture opened says "Picture, full screen", as does each next one with R1 or L1. Descriptions of the pictures are for later. (`museum.cpp`, from the game's memory.)
- For developers: the routes `gallery`, `events`, `profiles`, `theater`, `shopagain` and `missiondetails`.

### Changed
- `tools/run_headless.sh` refuses a `--cards` folder without a memory card in it: an empty name copied the whole of "/" into the run.

### Fixed
- **Museum, Event Viewer**: each event was named only the first time, after what was being said. Now its name, "Not yet unlocked." or "Empty slot" is said at once on every move.
- **Museum, Movies**: a movie gone back to, or a locked one, was silent.
- **Museum, the question on leaving the Art Gallery**: Up and Down were silent, because the menu's row goes on blinking behind it. Now "Return to Mode Select Screen. No", then "Yes". (`yesNo()`, `screen.cpp`.)
- **Museum, Character Profiles**: a voice line gone back to was silent (its number, "2/152", comes after it); a profile was read again in pieces while scrolled, and its empty rows were silent (now "blank"); the Camera's help said "button : Rotate" (now "D-pad : Rotate").
- **Museum, Battle Theater**: its START menu was called "BONUS CHARACTER", the name of one of its rows; now "BATTLE THEATER. CLOSE". At the other character selects START says "1P PAUSE. CLOSE" once, not "1P PAUSE" twice, and closing it says the character again. A bare "1" was said as rounds ended.
- **Character select**: its question on leaving is said before the choice, "Return to Mode Select Screen. NO", not after it. Opened on an empty panel, it now says "Empty slot" first. "COSTUME 1." was said as a heading on leaving it.
- **Mode Select**: back from the Shop's menu, all its rows were read.
- **The Shop**: a weapon of the same discipline as the one before it didn't say its discipline, and the shopkeeper's last sentence was sometimes read together with the new one.
- **Mission Select**: the details left out "Best Record" when it was the same as the last mission's.

## [0.7.20] - 2026-12-14

### Added
- **Chronicles of the Sword: a stronghold's mission, while a unit's destination is chosen**: "Enemy main stronghold. Distance 101. MINUS GUARD. Level 4. Durability 300/300. 2 units inside." Missions are the conditions some strongholds' battles are fought
  under (POISON, ICE, ALL UNBLOCKABLE...). They were only said on the open map, with the cursor on the stronghold. A stronghold without one says nothing of it, as before. (`missionName()`, `chronicles.cpp`, from the game's memory.)
- **Chronicles of the Sword: the mission as a stronghold's battle begins**: "FIGHT!! POISON." The game doesn't write it there, but shows it: green flames on the fighters, rings of ice at their feet, lightning on the weapons. A mission with nothing to see in the battle (DEFENSE
  DOWN, MINUS GUARD) is not said there, only on the map. (`battleMission()`, `chronicles.cpp`.)
- For developers: the route `missionbattle`; `--mission N` gives every stronghold a mission (`SC3_ACCESS_TEST_MISSION`), `run_windowed.sh --behind` opens the game without taking the focus.

### Changed
- **A mission is said by its name alone**, "POISON", without the word "Mission", on the open map too.

### Fixed
- The countdown of the missions QUAKE and IMPREGNABLE: the first "3" was said, late, over the game's announcer, who counts aloud each time. Now only the announcer counts. (`shouts()`, `screen.cpp`.)

## [0.7.19] - 2026-12-13

### Added
- **Chronicles of the Sword: an enemy unit that comes close to one of your units or strongholds is announced**: "Enemy Infantry close to your east stronghold. Distance 15." It comes some 3 to 5 seconds before the attack, once for each enemy and each thing
  of yours, until it has gone away again; it is said over what is being read, and nothing cuts it off for a second and a half. Only an enemy out on the roads that moves, as the map shows it. Asked for by a player, who was in the dark until the attack. (`warn()`, `chronicles.cpp`.)
- **The Armor Shop: what each piece looks like**, the same descriptions as in Character Creation, for all it can sell. They follow the option Character Creation Items: by itself on Automatic, with G or R3 on Manual.
- **The Armor Shop: which tab you are on**, when it opens and with L1 and R1: "Men, lower body. Bandit's Belt: 15600." The tabs are only pictures, and nothing said whether a piece was for a man or a woman.
- **The Items Shop: G or R3 says again what the thing is.**

### Fixed
- **The Shop's keeper is read whole, and at once.** The Items Shop often stopped at "Weapon Demonstrations, viewable in", without "Museum Mode.", or said nothing for the next thing with the same words. A keeper types a letter at a time, and the
  reading waited for it: now the sentence is known when it starts (`shop.cpp`). Weapons' effects, descriptions and the buy question come up to a second sooner too.
- **The Shop with its item display on** (R3 held: the thing for sale is shown instead of the list): the price was left out, "not enough gold" was read "sold out", and each move was said half a second late.
- The menu of the Shop opened from Chronicles of the Sword is no longer read whole, "Selected: Buy armor" and all, each time it opens. In the Shop, "L1 R1" is said once, no longer after each purchase.
- Chronicles of the Sword: "HERO sets out for your north stronghold" was cut off by "HERO", as the cursor came back to the unit. And the Briefing Menu no longer opens with "SHOP Sortie with the registered members."

## [0.7.18] - 2026-12-13

### Changed
- **Chronicles of the Sword, MOVE: L1 and R1 now go to your own units and strongholds, L2 and R2 to the enemy's.** It was the other way round. L1 and R1 also go through your units on the open map, where the game does it.

### Added
- **The distance is said with each of them**, after its name: "Enemy Infantry. Distance 50. Attacking your east stronghold." It is how long the road is that the moving unit would take, in the map's own measure: a whole map is some 45 wide and 65 high. (`Target::along`.)

## [0.7.17] - 2026-12-13

### Added
- **Chronicles of the Sword, MOVE: L1, R1, L2 and R2 also go to strongholds**, the enemy's with L1 and R1, yours with L2 and R2, in one list with the units, the nearest along the roads first. Its level, durability and how many units
  it holds are read at once. They were left out, though the cursor can be put on them. Reported by a player. (`targets()`.)
- **A new option under Descriptions, Map Surroundings**, for the map of Chronicles of the Sword: what is nearest in each direction when the cursor stops on an empty spot, and where the roads lead when you stop in MOVE. It is Manual, like
  the others, so **moving the cursor now reads only what is under it**, and G or R3 tells what is around. On Automatic it is as before. Asked for by a player: the texts cut each other off. (`surroundings()`.)

### Changed
- **The context key works on the map of Chronicles of the Sword while time runs.** It was the game's there, which does nothing with it; held for a second it still goes to the game. The settings key is still the game's there.
- **Quick-time buttons are said 4 frames (0.07 s) before they appear on the screen**, no longer 8. (`kAhead`.)
- **Each session has a log of its own**, in the new folder `SC3Access\Log`, with the date and time it started in its name: `SC3Access_2026-12-13_19-36-05.log` for the game, `launch_...log` for `Play SC3 Access.exe`. None is written over, and none
  is deleted. The old ones beside `settings.ini` (`SC3Access.log`, `launch.log` and their `.previous.log`) are no longer used: they can be deleted. (`log::open()`.)

## [0.7.16] - 2026-12-13

### Changed
- **Quick-time buttons are said 8 frames (0.13 s) before they appear on the screen**, for the time it takes to hear a word. Since 0.7.10 it was half a second in the stories and a third in the endings, more than a player who sees them gets.
  Measured in both. The time now comes from the game's own prompt (`quicktime.cpp`), not from the cutscene's script.

### Fixed
- **A quick-time button could be said long before its event:** "G" 20 seconds too soon in one of Astaroth's stories, then again at the right moment. The script, which was read ahead, had been misread.

## [0.7.15] - 2026-12-13

### Changed
- **Mission Select says each mission at once:** a sixtieth of a second after the press ("No mission here": two), where it took 0.18 s. The name is read from the game's memory instead of from the screen, where it appears late
  (`missions.cpp`). While a button is held, only the mission where the cursor stops is said, as before.
- `Play SC3 Access.exe` says "Soulcalibur III Access" and its version when it starts the game, in place of "Starting Soulcalibur III." The game then says only our keys ("Settings: F, L3. Context key: G, R3."). Started without
  `Play SC3 Access.exe`, it says the version too, as before.

### Fixed
- **The game's first message is no longer cut off** by the screen reader reading the window's title, "Soulcalibur III (BozoEngine)". It was sent just before the window came to the front; now it waits for that and comes behind the title
  (`sayOnceInFront()`). Reported by a player.

### Added
- For developers: `tools/try_start.py` starts the game as a player does and shows what reaches the screen reader, and when, beside when the windows come to the front.

## [0.7.14] - 2026-12-13

### Added
- For developers: `--infinite` and `--sendback` for `tools/run_headless.sh` and `run_windowed.sh`, the two cheats of the recomp we didn't use, and in `docs/TESTING.md` ("Cheats") which one is for what. A route can use them (`route_<name>.cheats`).

### Changed
- **The log tells more, for bug reports.** `SC3Access.log` now has the date, the version of the recomp the game was built from, and, after each thing said, why it was said and where: the kind of text ("heading", "selected row",
  "announcer"), the frame, the screen by name and how far a fight is. `CUT?` lines give what was probably cut off by the next thing said, `window:` lines when the game's window comes to the front or leaves it. `launch.log` has the
  date and the window too. Nothing that is said has changed. (`where.cpp`, `heard.h`, `noteFocus()`.)

### Fixed
- **A character's name is no longer said in the middle of a round's last ten seconds.** The timer blinks then, and while it was gone the name under the health bar passed for a heading (`besideTimer`).

## [0.7.13] - 2026-12-13

### Changed
- **Made for Soulcalibur III Recomp 0.4.2**, which mends the extremely loud stage sounds itself, at their cause. Our temporary fix for them is gone: with Ambience on, the game's sound is its own again. **Update the recomp
  to 0.4.2 when Play SC3 Access.exe asks:** with an older one the loud fights are back. The Ambience option stays (`ambience.cpp`).
- For developers: the tests play recomp 0.4.2. Four routes were recorded again, as the game draws its random numbers otherwise there; `tales` holds Left against the Colossus. New: `tests/explore/fast_stages.txt`.
- `Play SC3 Access.exe` no longer says every minute how long a step has taken ("Still converting textures and models, 3 minutes so far."): its window has that, and the progress. Each step, and now and then
  a percentage, is still said.
- `Play SC3 Access.exe` says after an update of the recomp that building "can take about 15 minutes". It said "a minute or two", which is right only for a new version of ours (`sameRelease()`).

## [0.7.12] - 2026-12-13

### Added
- **Chronicles of the Sword, choosing where a unit moves: L1 and R1 put the cursor on each enemy unit, L2 and R2 on each of your own**, nearest along the roads first, and say which it is and where. Only the
  cursor moves, with its route along the roads, as if you had steered it there: Cross still gives the order, Triangle still leaves, and you can steer on by hand. Enemies inside a stronghold aren't among
  them (its count tells). The route goes round enemy strongholds, which no unit can pass, and says "Through" and their names when there is no other way. The game does nothing with these four buttons there,
  and its time stands still (`targets()`, `layRoute()` in `chronicles.cpp`; USA disc only).

### Fixed
- **Chronicles of the Sword: a battle's result is no longer read with the numbers of the battle before** ("EXP 10, wins 1", then the right "EXP 20, wins 2" three seconds later). The page opens with the old ones, which
  were still taken for settled (`battleResult()`).
- **Chronicles of the Sword: pressing Cross while a character's words are being typed reads them whole, at once.** Their last line was read alone first ("annihilation of your forces."), the whole came almost a
  second after the press, and a quick second press left it unread. Words of two lines or more no longer wait half a second as if they were a menu (`holdTyping()`, `storyBox()`).
- The Glossary: holding Down or Up names each term as it passes. Some were silent: "Down" giving its place to "Down Move" passed for text being typed.
- **The Shop: what costs more than your gold is "not enough gold"**, where it was said to be "sold out", though never bought: the game draws both alike (`shopStock()`; USA disc only).
- The Shop: moving off something sold out no longer says its price alone ("12100") before the next thing.
- Chronicles of the Sword: a unit attacking a stronghold was sometimes said to be only "near" it: it can stand a little further off than we looked (`attacked()`).
- Chronicles of the Sword: while choosing a destination, the unit being moved is no longer said to be "here" when the cursor comes back by it.

## [0.7.11] - 2026-12-13

### Added
- **Ambience, on the settings' Sound Effects page**: Off silences the sounds of the stages (wind, water, crowds) in fights and at the stage select, at once. It is on by default (`ambience.cpp`).

### Changed
- For developers: the tests that fight win by an instant K.O. (`--ko 2`, or `--ko 1` to lose: `SC3_ACCESS_TEST_KO`) and no longer depend on landing hits; `tales` now beats the Colossus. Our switch that
  held the opponent's health at 1 is gone: `--onehit` and the new `--noai` use the recomp's own cheats. New: `--wav` and `tools/loudness.py`, to measure how loud the game is.

### Fixed
- **Fights no longer get extremely loud after moving quickly through the stage select.** The stages' ambience was left up to 40 times too loud, until the game was closed. The unmodified recomp 0.4.1 does
  it too: we hold the volume where the game means it to be, **a temporary fix** until the recomp is right by itself (how to take it out: `docs/BUILDING.md`, "The ambience stopgap"). USA disc only.
  Lost Cathedral - Ruin is still louder than the others: that is how the game has it.
- **"FIGHT!!" is said as it appears**, in every round. It came more than a second late, and in some rounds not at all. "VERSUS", "BATTLE 1", "K.O.!!", "PERFECT!!" and "YOU WIN!!" are said sooner as
  well: they no longer wait for their fade (`shouts()`). The names and the time over the health bars aren't read as a round begins any more.

## [0.7.10] - 2026-12-13

### Added
- **Versus: the handicap pages are read for both players**: whose it is as it opens ("ZASALAMEL. HANDICAP SETTINGS 100%"), then each percentage at once, every time. Player 2's
  said nothing, and once both were on theirs a percentage came half a second late, and only the first time. The context key describes the weapon chosen there
  (`takeHandicaps()`, `handicap()`).

### Changed
- **Quick-time events are said half a second sooner**, before their buttons can be seen: 0.5 seconds before the moment from which the game takes the answer, in every story scene and in
  the endings of Tales of Souls, whose clock runs twice as fast. They came with the buttons, which are up for as little as a third of a second. The time is worked out from the cutscene's
  own script (`quicktime.cpp`); `tools/qte_scan.py` lists all 30 on the disc, and 29 can be known so; the other is said a third of a second sooner.
- The README says how to answer them: hold the direction, then press the button.
- Nothing cuts a quick-time event's buttons off any more: a line of the story said at that moment waits behind them.

### Fixed
- **Soul Arena's Mission Select says every move and every change of difficulty at once.** Places with no mission were said 0.35 seconds late, up to a second after R1, and
  only the first of them: moving on to another said nothing. The mission is also said again as its details (L1) close, and "L1 Details" and "R1 Difficulty" are said once, as the
  screen opens, not after every move. The place, the difficulty and whether there is a mission now come from the game's memory (`missions.cpp`).
- A quick-time event answered right could be followed by one of its buttons said again ("A"), from its panel as it closed.
- **Free Training: once your weapon is chosen, only the opponent is said** ("TIRA. COSTUME 2"), not your own character again before them. While the weapon chosen still
  loads the game has the player in state 7, which wasn't known to be "chosen" (`select.cpp`).
- **Going back from the opponent to your own character always says the name.** It could be "COSTUME 1" alone: the same words twice in a row are kept quiet, though
  another player's were meant.
- Versus: moving to the character the other player is on said nothing (since 0.7.9). Each player's name is now followed on their own side (`Screen::names`).
- Versus, the weapon select: only the player who moved is read. The other's weapon was said again when a player came to their weapons or went back to the characters,
  and player 2's moves waited behind what was being said. Each player's weapon is followed on their own side, as their name is (`Screen::weapons`, `weaponsOpened()`).
- The bonus characters' list: a costume changed with L1 or R1 was said 0.25 seconds late (now 0.05, as for the others), and coming back from the weapons could leave out
  "COSTUME 1" (`held` and `costumeLine()` in `frameEnd()`).
- "SELECT WEAPON" was said twice after going back and forth between the characters and the weapons quickly (`keepFlashing()`).
- For developers: the routes `chosen`, `loading`, `same`, `weapons2p`, `handicap`, `bonus`, `stages`, `missiongrid` and `missionempty`; debug.log has the select screens' states ("select 12/0") and the frame of
  each quick-time prompt; `tools/mips.py` reads the game's code in a RAM dump; `quicktime_test`.

## [0.7.9] - 2026-12-13

### Fixed
- **The memory card slots and the bonus characters' panel were said late or not at all** at the character select: 0.6 seconds after the press when coming from a
  character, and nothing when going back to one heard in the last ten seconds. They are now said in 0.15 seconds, every time, and cut off what was being said, as
  characters do. Their headings are titles now (`panelHeading()`); a missing character's name was waited for, and the words passed for blinking text.
- Versus: the other player's character was begun and cut off when player 1 went from a character to one of these panels (`announce()`).
- Going back from a created character's disciplines to the list says which memory card it is. A bonus character's name comes before "COSTUME 1".
- For developers: the route `panels`.

## [0.7.8] - 2026-12-13

### Fixed
- **Some weapons were said up to a second late**, or not at all when the next move came sooner, at the weapon select: those reached about two seconds after it
  opened, while the words "SELECT WEAPON" were fading out. Every weapon is now said within 0.07 seconds. The fade was waited for, and then
  half a second more for a heading to take its place (`noteAlphas()`, `headingGone` in `frameEnd()`).
- **Versus: every character was said half a second late**, for both players. "COSTUME 1" and "COSTUME 2" passed for the rows of a menu, whose selected row was
  waited for (`build()`).
- For developers: the route `weapons`.

## [0.7.7] - 2026-12-13

### Added
- **The Glossary** (Practice) is read like the story pages: a term opens with all of its text ("Advantage. Type: State. Explanation: ..."), Up and
  Down scroll it and read the line that comes into view ("blank" is an empty row), L1 and R1 go to the next term. It was read in pieces, as the yellow
  words in the text passed for selected rows. The text is read from the game's memory (`glossary.cpp`).
- **The recomp's own keys say what they did**: F2 its settings window (which can't be read yet), F3 the frame rate display, F5 and F7 saving and loading a state,
  F6 the slot, F8, F9 and F12 pictures, F10 the next frame, F11 full screen, Pause, and fast forward. F7 with nothing saved in the slot makes
  the recomp close the game: that is said too. The overlay adds three lines to the engine's `panel.cpp` (`tap/sc3_access_window.h`, `engine.cpp`), so the game is built
  again once (a minute or two).
- **Play SC3 Access.exe has a window** while it downloads, unpacks and builds: what it is doing as a text to go through, a progress bar, the
  percentage in its title too, and Cancel (Escape, or closing the window), which asks first and then ends the compiler as well. What was
  done is kept. It gives way to the game's window when that comes. Starting the program again meanwhile brings the window to the front.
  A start with nothing to do shows none (`bootstrap/src/window.cpp`).
- For developers: `tools/latency.py` (how long after a press the speech comes), `tools/try_window.py`, the route `glossary`, the tests `glossary_test` and
  `engine_test`, `SC3_ACCESS_TEST_WIDE`, `--settings` for `tools/run_windowed.sh`, four routes at once instead of three, and F1 to F12, PAUSE and GRAVE in `tools/run_keys.py`.

### Changed
- **The menus answer at once.** In Mode Select and the menus under it the selected row was said 0.4 seconds after the press, as its help was still fading in, and a
  submenu's first row 0.9 seconds after; now it takes about 0.07 and 0.4 (`menuKnown()`).
- Play SC3 Access.exe gives up on GitHub sooner when there is no network, and no compiler is left running if it is ended by force.

### Fixed
- **Some characters were said up to 0.7 seconds late** at the character select: any that were reached while the words "SELECT CHARACTER" were fading in or
  out (`noteAlphas()`, `dropBanner()`).
- Chronicles of the Sword: pausing the map just as a character began to speak read the whole pause menu in one go: their name is drawn between its first rows
  (`listRows()`).
- Versus: "SELECT CHARACTER" is said once as the select opens, as everywhere else.
- "The game is built." was cut off by "Starting Soulcalibur III."

## [0.7.6] - 2026-12-13

### Added
- **The settings menu has sounds**, those of the game's own Options menu: moving up and down, changing a value, opening and closing. Turning a page makes the sound of a
  costume change. They are as loud as SE VOLUME in the game's Sound Settings.
- A new page in the settings, **Sound Effects**, with one option: **UI Sounds**, on or off. It is on at first.
- For developers: the DLL can have a function of the game run (`sc3a_call`, `runCalls()` in the tap), so the game is built again once (a minute or two). New files `sounds.h` and
  `sounds.cpp`, the route `sounds`, and `tools/press_sounds.py`, which tells which sound a press makes in the game.

## [0.7.5] - 2026-12-13

### Added
- **A context key** (the user's design, `Settings.txt`): G on the keyboard, R3 on the controller, or whatever the player assigned to R3 in the engine.
  It reads all our descriptions of what is selected: a character in the costume shown, a created character, a weapon's effects and its
  looks, a stage, an item or a worn part in Character Creation with the alignment and the temperament. Pressing it again starts over. With
  two players choosing at once, each one's key describes their own choice.
- **A settings menu**: F, or L3. Up and Down move, Left and Right change, L1 and R1 turn the page, the context key explains the option. Three pages:
  Descriptions (eight options, Manual or Automatic), Verbosity (Buttons Interrupt Speech) and Access Keys (other buttons for the two keys).
  A change counts at once and is kept in `SC3Access\settings.ini`, which an update leaves alone. Closing it reads the game's screen again.
- Both keys act when let go and don't reach the game. Held for a second, they are sent to the game. During a fight, on Chronicles' map while time
  runs and at a quick-time prompt they are the game's. Only this PC's keyboard and controllers are listened to.
- For developers: the tap passes the pads through the DLL (`sc3a_pad`), so the game is built again once (a minute or two). New files `keys`, `menu`, `settings`,
  `bindings` and `fight` (`docs/READING.md`, "Our keys"), the unit test `settings_test`, the routes `settings`, `context` and `versus`,
  `tests/automatic.ini`, `--settings` and `--pad2` for `run_headless.sh`, `tools/run_keys.py`, which plays with real key messages,
  and three pad scripts in `tests/explore/` (`settings_prompt`, `settings_chronicles`, `settings_demo`).

### Changed
- **Descriptions wait for the context key.** Up to 0.7.4 they were all read by themselves: set them to Automatic in the settings to have that back. This
  goes for characters, costumes, created characters, stages, weapons and their effects (the Shop and EQUIP too), Character Creation's items
  and the two gauges.
- The message at the start names the two keys: "Settings: F, L3. Context key: G, R3."
- In Character Creation's list of saved characters, each can be described as at the character select: with the context key, or by itself with Created
  Characters on Automatic.

### Fixed
- The Shop: a weapon's description was left out of its line after "Sorry, it's sold out!", as the line that names its discipline was gone. It is
  remembered now (`shopEffects()`).

## [0.7.4] - 2026-12-12

### Fixed
- Character Creation: moving between two items that leave the alignment and the temperament the same, such as two strongly
  lively hats, said neither (the user's report). Both are now said for every item of a list, after its description. Only a
  gauge whose words had changed was said before (`speak()` in `creator.cpp`). The README says so too, and the route
  `questions` now walks through WESKER's hats to test it.

## [0.7.3] - 2026-12-12

### Added
- Descriptions of what the select screens show only as pictures, as in Character Creation (the user asked for them): every
  character in both costumes, every weapon and every stage, the 17 bonus characters and their weapons included. Each is said
  after the name, the costume or the weapon's effects, and is cut short by moving on. A custom character's weapons are described
  too. Written from screenshots: 85 characters and costumes, 308 weapons, 30 stages (`looks.cpp` and its `looks_*.inc` files).
- Created characters are described too, in a memory card's list on the character select: "Female Assassin with fair skin. Magenta
  hair: ...". Nothing is written for a character: it is put together as it is read, from what the save says it wears and in which
  colors, with Character Creation's words for each part (`cardCharacter()` in `creator.cpp`, `looks_parts.inc`).
- The Shop and the EQUIP page of Chronicles of the Sword describe each weapon, after its special effects.
- "Empty slot" on the stage select's empty panels, which said nothing.
- For developers only: the routes `looks` and `created`, the unit test `looks_test`, `tools/partids.py`, `tools/shots.py` (pictures of everything on the select
  screens, in contact sheets) and `tools/ramdiff.py tasks`. The routes play three at a time, in under 7 minutes, not one after another in 10;
  every run has its own copy of the DLL, so that runs no longer share a log and a build needn't wait for them.

### Changed
- The stage select says each stage at once as the cursor comes to it; before, the names waited behind one another. "1/3" under a
  stage with variations is no longer said (the name tells which: "Grand Labyrinth (Darkness)").

### Fixed
- Abyss's two weapons are both called Irkalla, and moving between them said nothing. They are "Irkalla 1P" and "Irkalla 2P" now.
- A created character with a discipline such as "Soul of Lizardman" has two weapons with one name, and EQUIP said nothing between
  them. They are "1P" and "2P" there too, as on the weapon select.

## [0.7.2] - 2026-12-12

### Added
- Character Creation's Standard Character Color Edit is read: the menu, the costume's three colors by name ("B: dark brown, 8, 25",
  where only "08,25" was said), the palette, and its questions and memory card messages (`colourEdit()` in `creator.cpp`).
- Coming into the character editor says where its two gauges stand, once.
- The README explains what the two gauges are, and Standard Character Color Edit.
- For developers only: the routes `questions` and `coloredit`.

### Changed
- The two gauges have names: "Alignment", good to evil (it was "Plus and minus gauge"), and "Temperament", lively to quiet (it was
  "Sun and moon gauge"). Both that an item moved are said together: "Alignment: slightly evil. Temperament: lively."

### Fixed
- Character Creation's questions, such as "Character will be deleted. Is this OK?" and the one on leaving, could say nothing while No was
  selected, and nothing as Yes and No were moved between. The row behind the question can blink as the answer does, and the
  rules took turns between the two. The question and its answer now come from the game's own state (`question()`).
- "SAVE", "LOAD" and "EDIT" were said between a question and the memory card's message that followed it.
- A gauge moved by one item was said after the cursor had gone on to the next.

## [0.7.1] - 2026-12-12

### Added
- Chronicles' tutorial boxes: Up and Down read each line that comes into view, as in Tales of Souls. One press goes several lines
  there: all of them are read. "blank" is the empty row between two paragraphs. Once the reading has been cut short, Cross reads
  the page it goes on to.
- Chronicles' EQUIP says which of its pages is open ("SELECT DISCIPLINE. Iron Sword", "SELECT WEAPON. Great Sword") when it
  has only one row, as it does at the start of a new game.

### Changed
- A page turned with L1 or R1 is read at once, no longer after what was being said.
- The headings of Chronicles' tutorial boxes end with a full stop ("Conditions for Victory. If the conditions...").

### Fixed
- L1 and R1 back to something read in the last ten seconds said nothing: costumes on the character select, the pages of a
  unit in Chronicles, and any other page. The rule against text that repeats by itself took it for that (`saidLately()`).
- Soul Arena's Mission Select: R1 pressed quickly through the difficulties said nothing until the screen had settled, and nothing at
  all when it had come round to the same one. Each is said at once, with the mission's number; a mission moved to was said
  twice. L1 Details is no longer cut short by the mission's name, and is read each time it is opened.
- Chronicles' tutorial boxes were read twice in a row, once for each group of paragraphs, and scrolling them said nothing.
  `readStoryBoxes()` took paragraphs a blank row apart for boxes of their own.
- Some of what General Girardot says began with a string of "ÿ": filling found before the message in the game's memory.
- The menu of a stronghold with units in it: a unit's details were said before its name, and cut short by it.
- "Unit Menu" was not said when that menu opened after the tutorial box about it.
- Chronicles' map: the list of what is around was sometimes said twice as the cursor came to rest, and turning a unit's pages
  fast mixed two of them ("Wins 0 106. STR.").
- For developers only: the routes `tutorials`, `costumes` and `missions`.

## [0.7.0] - 2026-12-12

### Added
- Chronicles of the Sword's map is read (`dll/src/chronicles.cpp`, from the game's state):
  - the unit or stronghold under the cursor: whose it is, its details, and where it is ("MEMORY. Level 99, Bandit. Health
    720/720. Weapon Soul Edge. Near your main stronghold, on the road to your south-west stronghold."). Strongholds have
    no name in the game, so they are called by their place on the map;
  - with the cursor on nothing: the nearest stronghold or unit up, right, down and left;
  - MOVE: where the roads from the unit lead, each stronghold the route comes to, and who stands there;
  - what happens meanwhile: a unit setting out, arriving, meeting an enemy or attacking, a unit defeated, and which
    stronghold is under attack, lost or won (the game's own messages don't say which).
- Chronicles' briefing: which units are in the sortie, how many are selected, and where each starting place is.
- Chronicles' EQUIP: what each weapon's special effects do.
- The README explains how to play Chronicles with speech.
- For developers only: the route `chronicles`, `chronicles_test`, save states (`--save-state`, `--load-state`) in
  `run_headless.sh` and `run_windowed.sh`, and `--watch`, which logs when words of the game's memory change.

- Chronicles' result: which of its goals were achieved and which were not (the screen only draws those dim), the gold and the
  time, then its menu.
- Chronicles' saved games: the one selected is read, when loading and when saving (the screen shows it by color alone).

### Changed
- Chronicles' BATTLE RESULT is one sentence, said once its EXP has stopped counting up.

### Fixed
- Chronicles' briefing: the menus over the list of units (Unit Menu, BRIEFING MENU, UNIT TYPE) said nothing when moving in
  them, its messages were mixed with the list, a unit's details were read in pieces, and "START BUTTON: Briefing Menu" was
  repeated all the time. The list behind stays lit, and passed for the selection.
- Chronicles' result: "Save current gameplay data?" didn't say which of Yes and No was selected, nor its menu which row: the rule for
  result screens, which have no selection, took it for one.
- Chronicles' tutorial boxes: turning the page said the last lines again.
- Name Entry: typing a space with R1, or at the end of the name, said nothing. It is now read as a word: "HERO space"
  (`typedName()`, `sayName()` in `creator.cpp`).

## [0.6.0] - 2026-12-12

### Added
- Character Creation is read from start to finish, also when Chronicles of the Sword asks for its main character: the saved
  characters with their gender and job, each part of the body and what is worn there, colors, face, voice, the two
  gauges, Name Entry (each key, and the name so far), saving, loading and deleting (`dll/src/creator.cpp`).
- Character Creation: every hairstyle, piece of clothing and armor (634) and every face (28) has a description, written
  for this mod from pictures of it: "Ponytail (Loop). Tied up behind in a loop, with long strands framing the face." The
  ready-made outfits say what they are made of. Colors have names: "teal, 21, 25", with the two numbers the screen shows.
  About fifteen things painted on the face (eyebrows, moustaches, a scar...) are not drawn by the recomp, so their descriptions
  come from their names.
- For developers only: the route `creator`, `tools/check_looks.py`, and screenshots of a run (`tools/run_windowed.sh`,
  `tools/sheet.py`).
- For developers only: a second memory card for tests, a save with everything unlocked (`tests/save_full`), and pad
  scripts that go through what it opens: the whole roster, the bonus characters, Museum, Character Creation and a
  loaded Chronicles of the Sword game (`tests/explore/`).

### Fixed
- Character Creation: choosing the gender or the job was read only the first time; going back to one said nothing.
- Character Creation: its first page was read in one long run of all its words, and loading asked "Yes No" without its
  question. The general rules took the box and the lists around it for one.
- Chronicles of the Sword, New Game: "Create the main character of this story." was read twice.

## [0.5.5] - 2026-12-12

The same as 0.6.0, under its first number: Character Creation is a major change, so the user raised the middle number.

## [0.5.4] - 2026-12-12

### Added
- The Shop: a weapon's special effects are read after whose it is: "The discipline of this weapon is Soul of Yoshimitsu.
  Health recovers gradually. Some attacks become Counters." The screen shows them only as icons, under "Special
  Effects", whose heading was all that was read (`effects.cpp`, `shopEffects()`).
- For developers only: a pad script down the Weapons Shop's list (`tests/explore/shop_effects.txt`).

## [0.5.3] - 2026-12-11

### Added
- Choosing a weapon: its special effects are read after its name, without pressing SELECT ("Kastane. Health
  recovers gradually. Some attacks become Counters."). One without any says only its name. The screen shows them only as
  icons (`readEffects()`, `dll/src/select.cpp`). The Tutorial and World Competition say "Weapon effects disabled in this
  mode." once.
- Choosing a weapon: a character's first two weapons, which have one name and only look different, are told apart as 1P
  and 2P: "Kulutues 1P" (`ownWeapon()`, `dll/src/select.cpp`).
- For developers only: a Claude Code hook (`.claude/settings.json`, `tools/guard_install.py`) refuses commands that go into
  the user's own game folder, change anything there or start a program there. Reading it stays allowed.
- For developers only: a pad script for a weapon's special effects (`tests/explore/weapon_effects.txt`).

### Changed
- Choosing a weapon: its place among those you have ("1 of 5") is no longer read.
- Tales of Souls: the choices of a branch are read without being counted or numbered, as the screen has no numbers:
  "Stop. Hurry on ahead. Selected: Stop." (it was "2 choices. 1: Stop. 2: Hurry on ahead. Selected: Stop.").
- Choosing a weapon: the count "1/2" over an effect and "SELECT BUTTON: ICON DATA" are no longer read: they told
  nothing more.

### Fixed
- The panel SELECT opens over a weapon: going back up to an effect read within ten seconds said nothing.

## [0.5.2] - 2026-12-11

### Added
- World Competition, the tournament: its bracket is read as matches, yours first: "1st Tournament. Group 1/16. Next
  match: Player against RYDER. SUNNY against INTREPID...". Those who are out are left out, and it says when you go
  through, win the group, or are out. The other groups and the later tournaments (the directional buttons) are read the
  same way, with "No players yet" for an empty one. It was a list of eight names.
- World Competition, the league: "League Chart. Next match, 15/28: Player against DEVISSER", the match after it, and
  who you have won against and lost to. Up and Down read the other matches. Right shows the League Ranking, read a
  player at a time: "1st ONILLE, 1 win, 0 losses, 100.0% of battles won". (Both: `competition.cpp`, with a unit test.)
- World Competition: closing "Return to the World Competition Title Screen" reads your next match again.

### Fixed
- World Competition: which of Tournament and League you are choosing is clear. Both were read one after the other
  ("Tournament. North America 1st Stage League Begin tournament. Exit"). Now it is "Round 1/12, North America 1st
  Stage. Tournament. Begin tournament.", and "League. Begin league." when you move to it.
- World Competition: the rounds and places read on and on while you waited ("Round 5", "Asia 1st Stage") are no longer
  read. They are the game's own: the schedule of the twelve rounds, which scrolls across its menus for ever.
- World Competition: the bonus page reads what each number is, and the gold once, when it has been counted ("Bonus:
  18900 Gold. Total: 18900 Gold"; it said "0 Gold" first). The button bar ("Match Start", "Exit", "Next") is no longer
  read there, as on other screens.

### Changed
- For developers only: `CLAUDE.md` no longer lists the folders and how the mod works, which each source file's opening
  comment and `docs/DESIGN.md` say already. It is loaded into every session, so shorter is better.

## [0.5.1] - 2026-12-11

### Added
- The Shop: your gold is read as "Gold: 63750" (it was a bare number), and again after a purchase. The shopkeeper's
  words, each weapon's and item's description ("The discipline of this weapon is Soul of Taki.") and "Thanks a lot!"
  or "Sorry, it's sold out!" are read. Something you own already is read "sold out" ("Defender: 11200, sold out"). The
  shop draws all its text in its menu's font, and everything but the selected row was taken for the menu
  (`listRows()`, `joinAmounts()`).
- `SC3Access.log` holds much more for bug reports: the whole screen as the mod saw it (each text, where it is, its
  colour) every time something is said, a note when a screen stayed two seconds without being read, and every button
  you press. The log of the game before is kept as `SC3Access.previous.log` (and `launch.previous.log` beside
  `launch.log`), so restarting after a problem no longer loses it.

### Fixed
- The Shop: pressing Triangle to leave, choosing "Leave the shop", buying, and saving all asked Yes or No in silence.
  Now the question is read, then the choice ("Exit this mode and return to Mode Select. All unsaved data will be
  lost. Is this OK? No"), and Left and Right read Yes and No. The menu's row stays yellow behind such a dialog, and the
  selection seemed to flip between the two every frame (`findFocus()`); the question is typed a letter at a time, and
  the choice now waits for it.
- The Shop's memory card messages ("Checking memory card", "Saving to memory card...", "Save complete.") were silent,
  and "Yes" was read "Yes: No".

### Changed
- Coming back to a menu item reads its help again, as moving to it the first time does ("NEUTRAL GUARD: OFF. OFF:
  Neutral Guard disabled."); before, help said in the last ten seconds was skipped. The Return to Title dialog's "No"
  says "Close this window." as it opens. Soul Arena's Mission Select reads "L1 Details".
- For developers: routes are run by what a change touches (a table in `docs/TESTING.md`); all of them once when a
  shared rule changed, and before a release.
- For developers: `tests/route_shop` and `tests/explore/shop.txt` (the Armor and Items Shops), both on the user's
  save.
- For developers: versions go up more slowly. Almost every release, new screens included, raises only the last number
  (the next is 0.5.1); the middle one is kept for major changes, and only the user decides those (`CLAUDE.md`).
- For developers: the documents were tightened. Each fact now has one home, and history that only `CHANGELOG.md`
  should tell was cut from the others.

## [0.5.0] - 2026-12-11

### Added
- Choosing a weapon: each weapon is read as you move to it, with its place among those you have ("Onslaught, 2 of 2").
  A character's first two weapons have the same name and only look different, so nothing was read; and a weapon
  you came back to within ten seconds wasn't read either (`weaponSelect()`, `dll/src/select.cpp`).
- Choosing a character: "Empty slot" on a panel with nobody in it. The game shows nothing there but the panel.

### Changed
- Choosing a character: a memory card slot no longer says "COSTUME 1" first, and the first character's name is read
  once, not again after "SELECT CHARACTER".
- For developers: tests can start with a memory card (`tests/save`, a copy of the user's), and `run_headless.sh` takes
  `--cards`. New: the route `select`, and a pad script that plays all of Astaroth's Tales of Souls
  (`tests/explore/tales_astaroth.txt`).

### Fixed
- Choosing the opponent: an empty panel said the name of the character you had chosen (`dropChosen()`).

## [0.4.3] - 2026-12-11

### Fixed
- Tales of Souls: Up and Down on a story page scroll the text a line at a time, and now say the line that comes into
  view. The whole page is still read when it opens; scrolling cuts that short. The scrolling was ignored, as its lines
  had been read already (`scrolledIn()`).
- Tales of Souls: moving between the choices of a branch said nothing when one of them was long, as in Astaroth's
  episode 2, and which was selected wasn't said when they appeared. A choice that wraps before a capital letter
  ("Place priority on searching for Soul / Edge.") passed for two (`joinChoiceLines()`).

## [0.4.2] - 2026-12-11

### Fixed
- Renaming or moving the game's folder no longer makes the next start build everything again, textures included, for
  half an hour. Play SC3 Access.exe ran the recomp's build on every start, and that starts afresh when the folder's path
  changes; now it runs it only when something to build has changed (`bootstrap/src/uptodate.cpp`). Nor is a rebuild that
  was needless, and that you stopped, taken up again. In a folder that was moved, the next update of the recomp, or of
  the speech code built into the game, still builds everything, once: that is the recomp's own.

### Changed
- For developers: `docs/AUDIT.md` is rewritten as Claude's own checklist for an audit (cleaning up and proofing), run
  only when the user asks for one. It was a guide for a person to follow.

## [0.4.1] - 2026-12-11

An audit of the whole project. It reads the same as 0.4.0, but for the fixes below. (The recomp's own 0.4.1 is another
thing: the numbers only happen to meet.)

### Changed
- The README lists the screens that are read now, and explains Tales of Souls' button prompts.
- The two programs take 1.9 MB instead of 4.5 (the compiler's symbols are left out), and the licences of the compiler's
  libraries are in SC3Access\licenses.
- For developers: the documents hold what a new session needs. `docs/STATUS.md` is the page to resume from;
  CLAUDE.md's details moved to `docs/READING.md`, `GAME.md`, `TESTING.md` and `BUILDING.md`, and `DESIGN.md` keeps only
  the decisions. `tools/check_docs.py` fails when a change isn't written down, or a document or a script names a file
  that isn't there; `make_dist.sh` runs it, and refuses to build a version twice. `tools/mkpad.py` makes pad scripts;
  those that reach other screens are in `tests/explore/`. `docs/AUDIT.md` is a checklist for auditing the project: it is
  optional, and nothing depends on it.
- For developers: the tests play recomp 0.4.1, headless, in `work/recomp` (`tools/recomp.sh`), so the Tutorial's is a
  route like the others. New: `tests/overlay_test.cpp`, and `tools/unused.py`, which lists the functions that nothing
  calls. A game that crashes fails its test, even after its last line. Code written several times is shared (`guest.h`:
  the game's RAM and labels; `utf.cpp`: Windows' strings). Both programs are compiled with more warnings on, and give
  none.
- For developers: `tools/build_prism.cmd` names the version of Prism that it builds, so that an update of the checkout
  can't change the speech library unnoticed. It is the same one as before, 0.18.3. `dll/build.sh` copies it into `out/`.

### Fixed
- Play SC3 Access wrote no launch.log in a folder with an accented letter in its name.
- When the game crashed, Play SC3 Access said that it "could not be started". It says that it stopped unexpectedly, with
  the error's number.
- The 140 MB download is deleted once the recomp is installed from it.
- `prism.dll` held the names of folders on the PC that it was built on.
- A disc image named after the Korean disc's number ("SCKA...") is found.
- A button's picture far along a long line of text could be left out (they were looked for in its first 64 characters).
- Text on one line could be read out of order: the sort's comparison contradicted itself for items a few pixels apart
  (`readingOrder()`).
- Command List: a stray comma in a command that begins with "(except ...)".

## [0.4.0] - 2026-12-11

### Added
- Tales of Souls' story pages are read whole. The box shows five lines of a longer text, and lines that scrolled past
  quickly were never said; the full text is now found in the game's memory and read in one go.
- Branching choices say everything when they appear: "2 choices. 1: Stop. 2: Hurry on ahead. Selected: Stop.", then
  "Make your choice and press Cross or Circle to continue." Before, only the selected one was said.
- Quick-time events: the buttons to press ("right", "right G") are said the moment they appear, over anything else.
  They are up for about half a second. The arrows were not read before, and the letter was said as a title ("G.").
- Soul Arena's Mission Select: the mission selected ("MISSION 01: SOUL SMASH (EASY)"), slots with no mission yet ("No
  mission here, NORMAL"), and a mission again when you come back to it. L1 Details reads the rules and the goal.
- For testing: `SC3_ACCESS_TEST_ONEHIT=1` holds the opponent's health at 1, so one hit wins (USA disc; never on
  unless set). `tools/run_headless.sh` and `tools/logview.py`; route tests `tales` and `mission`.

### Fixed
- The fight's timer was announced every second as a title, cutting off everything else. It is said once, as the
  fight starts. A number is never a title, nor are the names under the health bars.
- The CONTINUE? countdown no longer repeats the screen's title with each number.
- "PREPARE TO DEFEND YOURSELF!!" (an ambush) is read in order. Its words fly in from off screen, and were read in
  the order they passed the top. The battle's condition ("Defeat the enemy before time runs out!") follows.
- "GAME OVER" is read as words, not a letter at a time.
- "DOPPELGÄNGER" keeps its Ä, and other accented letters are read.
- Result screens took the yellow record for a selected menu item, left out the other lines, and went back and forth
  between "MISSION RESULT" and the rank for ever.
- "NOW LOADING" was read as a selected menu item, and a line of a story's scrolling introduction as a title. Titles
  said twice in a row ("FIGHT!!", a character's name) are said once, with no full stop after "!!".

## [0.3.1] - 2026-12-10

### Fixed
- The Tutorial's lessons that name your character's move ("There are some moves that change characteristics when you
  hold a button down. In your case, perhaps ...") said "button or button or button". The game fills in the move's
  command in the move list's pictures; they are now read as there ("back hold back A"), in all text, and a command's
  pictures are said in order, not as alternatives ("or" stays for the button bar's "Triangle or Square").
- No space before a full stop after a button's name ("perhaps back hold back A.").

## [0.3.0] - 2026-12-10

### Added
- Practice → Tutorial is read: the trainer's words once each, whole, when he has finished saying them (they type out
  a letter at a time, and each word used to be said again, cutting off the last); the course and lesson menus with
  the trainer's description of the lesson selected ("Movement", then "Moving around freely is the most basic of
  basics!"); the lesson's explanation, its instruction ("Move around using 8-Way Run!"), its time limit once, and
  "FAILED!". The Tutorial needs Soulcalibur III Recomp 0.3.1 or later (on 0.3.0 it stops at the first "Welcome!").

### Fixed
- A sentence at the top of the screen (the trainer's speech bubble) was taken for the screen's title, and said again
  with every move in the menu below it.
- A message's line that runs on into the next is read as one sentence ("...by pressing the directional buttons.").
- Label menus (the Tutorial's lessons) were read as one run-on line with the other items ("Attack Throws Attacks
  While Rising"). Label lines only join into a paragraph when the next one starts with a small letter.
- A number that counts by one (the lesson timer) is said when it appears, not every second.
- Text above a label menu that changes after the menu opened (the trainer's words about each lesson) was never read.

## [0.2.1] - 2026-12-10

### Fixed
- Controller Settings: after the R1, R2, L1 or L2 buttons were changed, their rows were no longer read when the
  cursor moved onto them. A value changed from the default is drawn white for good, not green, so the old rule (the
  selected row's value is the one not in the others' colour) broke once several rows were changed. The selected row
  is now the one the game draws its arrows around (font 1's 0x94/0x96).
- Controller Settings: a button with no move ("---") broke the whole button list (the row went unread and the
  others lost their names). It is said "none".

## [0.2.0] - 2026-12-10

### Added
- Return to Title's Yes/No dialog in the pause menu: the question, then the selected choice ("Return to the Title
  Screen. No"), then Yes or No as the player moves. The choices are labels stacked in a column; `choices()` finds
  them and the focus search tries them after the menu fonts.
- Memory card messages with button pictures name the button: "Press Square to create new SOULCALIBUR III data."
  The line's own text (`$Q<n>/` icon codes) is read through the `%i` argument; `iconName()` holds the table.
- The memory card's "Create SOULCALIBUR III data on memory card (PS2)?" dialog: the question with the selected
  choice, then Yes or No as the player moves Left and Right. Choices side by side in the question's font
  (`choiceRow()`) are a dialog, not a menu.
- The DLL says and logs its version when it loads ("Soulcalibur III Access 0.2.0 loaded.").
- `CHANGELOG.md`, shipped as `SC3 Access CHANGELOG.txt`; one version header, `dll/src/version.h`.
- The pause menu's Command List (the move list) is read: the tab when it changes ("Sim, simultaneous tab"), then the
  selected move's name, its command and its attack levels: "Sin's Blue Crescent. down back A, A. low, high." On screen
  the commands, levels and selection are pictures; `dll/src/movelist.cpp` reads the game's own list in RAM (USA
  only). Commands: directions by name, a hollow arrow "hold forward", "+" together, "or", "then" for a chain, "slide".
  An empty tab says "no moves". Levels are said only when every one is known (high, mid, low, special low, throw).
- The Command List's HELP page names each button: "A: Horizontal Attack Button, hold A: Hold Horizontal Attack
  Button" (font 1's button characters 05-08, +0x80 the held one, joined with the words on their line).
- Button pictures in a line's own string are named ("$Q19$Q21Back": "Triangle or Square Back"); icons 18-21 (Cross,
  Triangle, Circle, Square) added, and pictures side by side are said with "or".
- For developers: `tests/run_unit.sh` (the move list's wording, no game needed), `tests/route_movelist`,
  `SC3_ACCESS_PROBE_DUMP=<frame>,...` (the probe writes guest RAM to `<log>.<frame>.ram`) and `tools/ramdiff.py`
  (numpy, in `.venv`; `tools/requirements-dev.txt`) to find the game's state by comparing dumps.

### Fixed
- "1P PAUSE" was announced again after moves in the pause menu, and the pause menu's first item was said twice when
  it opened. The heading flashes (16 frames on, 16 off); items that come back after short absences are kept while
  they are off (`keepFlashing`), and a heading not yet announced counts for 20 frames after it was last drawn.
- The stage select repeated "1P SELECT STAGE" / "PLEASE WAIT" over and over (the same flashing).
- "Yes No" was read as one sentence with nothing selected. Label lines only join into a paragraph when they have
  the same colour.
- "SOULCALIBUR III" was read "SOULCALIBUR" (the font's "III" sign, byte 0x02).
- A message with the same line twice ("SOULCALIBUR III data.") dropped the second one.
- The versus screen before a fight was sometimes not read: its logo pulses its alpha, and the one-second fade limit
  restarted at each calm frame. It now restarts after 3 calm frames in a row.
- A stacked text shadow could be read as a second copy of a name ("FREE TRAINING FREE TRAINING"). Copies are
  compared with the last one merged, and black items are never read.

## [0.1.0] - 2026-12-10

First distributed build. It was rebuilt several times under this number on 2026-12-10 while being tested; from 0.2.0
on, every build handed out has its own number.

### Added
- "Play SC3 Access.exe": downloads Soulcalibur III Recomp when missing, offers its updates, applies the Access
  overlay to its source, builds it with the player's disc and starts it. Spoken progress; a build step is announced
  only when it lasts over 2 seconds, and "Still converting textures and models, N minutes so far." every minute of
  silence. Works dropped into an existing recomp folder or in an empty one.
- The tap (compiled into the game) and SC3Access.dll: menus spoken through the screen reader with Prism.
- Mode Select, Single Player Modes and the modes' top menus, PRESS START, the memory card check at boot.
- Options and its submenus, with headings from the top of the screen; settings rows read with their values
  ("BGM VOLUME: 12"); a changed value read alone when Left or Right changes it.
- Controller Settings: the button rows (pictures in the game) named Circle, Cross, Triangle, Square, R1, R2, L1, L2,
  with their A, B, K, G values.
- Help lines said after the selected item.

### Removed
- The F4 / Shift+F4 / Ctrl+F4 keys (read screen, read focus): everything is read automatically as the player moves.

### Fixed
- Submenus were silent: screens left behind a submenu are drawn invisible, and their items were read as present.
- Idling on some menus repeated the selected item: a blinking row passed for the list's usual colour. The usual
  colour now counts only steady items below the heading, and the same line is never said twice in a row.
- The help line could be said before its item when moving.
- The drop-in's README overwrote the recomp's own README.txt; the zip was a tar file.
