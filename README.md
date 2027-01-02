# Soulcalibur III Access

Soulcalibur III Access makes the menus of [Soulcalibur III Recomp](https://github.com/TheBozos/SoulCaliburIII_Recomp) (the PC version made by The Bozos) speak through
your screen reader (NVDA, JAWS and others, through the [Prism](https://github.com/ethindp/prism) speech library), or through Windows speech when no
screen reader is running. With a braille display, what is said is shown on it too. NVDA takes such messages off
the display after a few seconds: to keep them, set "Show messages" to "Show indefinitely" in NVDA's Braille settings.

It is for the USA disc. With another (European, Korean, or a modified one) the menus speak, but fights have none of the sounds
below, and less is read; Play SC3 Access.exe warns you of it once. It reads:

- the menus, Options and all its settings, memory card messages, the pause menu;
- choosing a character, a weapon and a stage, with a description of each;
- the Command List (your character's moves), the Tutorial and the Glossary;
- Tales of Souls: the story, the choices, and the buttons to press when the game asks for one quickly;
- Soul Arena, with the missions' rules, and the announcer's words in fights;
- World Competition: the tournament's matches, the league's matches and ranking, and the bonus;
- the Shop: what is for sale, its price and description, your gold, and buying and saving;
- Character Creation, with a description of every hairstyle, face and piece of clothing;
- the Museum: events, character profiles and voices, movies, and the Art Gallery's pictures: which are unlocked, and what they show (with the context key, or as you move with Museum Pictures on Automatic);
- Chronicles of the Sword: the story, the briefing, the map and the battles' results (see below);
- fights: a sound for each attack, its height and its kind, from where the fighter is; bells as health falls;
  L3 and R3 for the fighters' health and place; and wind near the ring's edge, a low bass near a wall (see "The sounds of a fight").

## Installing

Download the newest `SoulCalibur3Access` zip from [Releases](https://github.com/Bartholomue/Soul-Calibur-3-Access/releases/latest) and unpack it. It holds one folder, which
"this folder" means below.

You need your own Soulcalibur III disc image (.iso, or .bin with .cue).

### Option 1, you already have Soulcalibur III Recomp

Copy everything in this folder (Play SC3 Access.exe, SC3 Access README.txt and the SC3Access folder) into your
SoulCaliburIII_Recomp folder, the one with "SC3 Launcher.exe" in it.

### Option 2, you do not have it yet

Put this folder anywhere, for example in Documents. The first start downloads Soulcalibur III Recomp from its
GitHub page into a SoulCaliburIII_Recomp folder beside Play SC3 Access.exe, after asking you.

## Playing

Start "Play SC3 Access.exe". Every start it:

1. checks GitHub for a newer Soulcalibur III Access, and asks before updating. Shift+Tab goes from Yes to a text with what has
   changed since your version. Yes puts it in the place of this one, keeps your
   settings, and starts it. Then the same for a newer Soulcalibur III Recomp. Soulcalibur III Access needs version 0.9.0 or
   newer. Yes updates, No keeps the version you have and stops looking for updates, and Cancel or Escape asks again next time.
   To turn the looking on or off, see Advanced in the settings (below);
2. finds your disc image (it looks in this folder, Downloads, Desktop and Documents, and asks you to choose
   the file if it cannot find it);
3. builds the game. The first build takes about 20 minutes, and one after an update of the recomp about 15; it speaks
   each step. Later starts take seconds, even after you rename or move the folder, or copy a newer Soulcalibur III Access over
   this one. (The first start after version 0.8.3 or older builds for a minute or two, to take its old code out of the game.)
4. puts speech into the game's plugins folder, and starts the game.

While it downloads or builds it has a window, "Soulcalibur III Access". Tab goes between a text with the step it is at, its
percentage, which the window's title has too, and the minutes it has taken, and Cancel. Cancel, Escape or closing the window stops the work, after asking you;
the steps that are done are kept for the next start. You can use other programs meanwhile. The window goes away by itself
when the game's comes.

After the first start, the game speaks from SC3 Launcher.exe too, also after you update the recomp with it. After copying a newer
Soulcalibur III Access over this one, start Play SC3 Access.exe once.

## In the game

There are two keys to know: holding Tab, or SELECT on the controller, for 90 frames (a second and a half) opens the settings
of Soulcalibur III Access, and G, or R3, describes what is selected. See "The two keys" below. Everything else needs no key: as you move through a menu,
the selected item is read, then the game's own help for it. A setting is read
with its value ("BGM VOLUME: 12"), and the new value is read when you change it with Left or Right. Entering a
menu reads its name first ("Sound Settings. SPEAKER TYPE: STEREO").

Choosing a character says "Empty slot" on a panel with nobody in it. After the character comes the weapon: Left and
Right change it, and it is read ("Onslaught 2P"). A character's first two weapons, 1P and 2P, only look different.
L1 and R1 change a character's costume, and the variation of a few stages ("L1 or R1: STAGE VARIATION" is read on those).

Press G or R3 to hear what the game shows only as a picture: what a character looks like in that costume, a weapon's
special effects ("Health recovers gradually. Some attacks become Counters.") and its shape, the place you fight in. This
goes for the bonus characters too, and for the characters you have created: theirs is put together from what they wear, as
saved on the memory card, so it follows any change you make to them. The descriptions are ours. If you would rather
hear any of them as you move, without a key, set them to Automatic in the settings. Where special effects don't count, such
as World Competition, you hear "Weapon effects disabled in this mode."

In the Shop, each thing for sale is read with its price, then what the shopkeeper says of it. On a weapon, G or R3 reads its
special effects and what it looks like, so you know what you are buying; on armor, what it looks like. In the Items Shop they say nothing,
as the shopkeeper has told all there is. In a shop's menu (Buy weapons, Save...), G or R3 describes that shop's keeper. To hear armor described as you move, set Character Creation Items to Automatic. Armor's effect on alignment and
temperament isn't shown in the Shop, only in the editor. Something you own already is read
"sold out", and what you can't pay for is "not enough gold". Your gold is read when you enter and after each purchase ("Gold: 52550"), and L3 (F) says it at any time in the Shop. With Sale Status First, in the settings, "Sold out." or "Not enough gold." comes before the item's name. L1 and R1 change the tab:
in the Armor Shop you hear whose it is, men's or women's, upper body, lower body or head.

In Character Creation, the editor has four pages, changed with L1 and R1: Equipment, Colors, Face and voice, and
Finish. Up and Down move through the rows ("Hair: Crew Cut"), and Cross opens the list for one: each thing in it is read
with its name, and G or R3 describes it. The descriptions are ours, as the game shows only a picture. A color is read with a name and
its two numbers in the palette ("dark peacock blue, 21, 25"): the first is the column, the second the row.
Some things have two colors, numbered: "Hair 1" is the hair, "Hair 2" the band of a ponytail.
The names of the rows can mislead: Lower, Mid and Upper Torso are the inner, middle and outer layer of the body, and Lower Legs goes
under Upper Legs. G or R3 on a row tells this, then what you wear there. On the Colors page it names the thing you are coloring, and when
it has two colors, what this one is on ("Ponytail: the band around the ponytail."). Choosing a ready-made outfit in
the All row reads what it is made of. L3 hides the menu to show your character alone ("Menu hidden. L3 brings it back."),
and pressing it again brings the menu back, read again. Standard Character Color Edit does the same.

In the palette, Left and Right change the color itself, Up and Down how light and how strong it is. The name says both: "dark red", "rich red", "red",
"light red", "pale pink". "Muted" is a grayish one. Only where there is no word for the difference, a letter tells two apart, A the darker: "gray (A)", "gray (B)".
That is so for some grays, and for many skin colors, which look nearly the same on the body.
On the USA disc, L3 (F) in the palette opens the Color List: all its colors by name, in groups. Up and Down choose a color, Left and Right a darker or lighter shade of
it ("deep red, red, light red"). L1 and R1 (Q and E) jump to another group: Red, Orange, Yellow, Green, Cyan, Blue, Purple, Pink, Brown, Gray, and for the
skin Skin tones, where Left and Right choose what the tone leans to ("reddish tan, golden tan"). Cross or
Circle takes the color: you are back in the palette, on that color, and Cross keeps it as always. Triangle or Square closes the list and changes nothing.
In Standard Character Color Edit, hold L3 for a second in the palette to hide the menu; elsewhere a press does, as before.

Everything a character wears also shapes their personality, which two gauges show as pictures. "Alignment" goes from
good (a plus on the screen) to evil (a minus), and "Temperament" from lively (a sun) to quiet (a moon). G or R3 reads both
in the editor, after the description of what you are on. They change what the character says in fights and who
they meet in the Destined Battle of Soul Arena's Quick Play.

On the Finish page are FINISH, CANCEL and NAME ENTRY.
In Name Entry the arrows move over the keys, Cross types one, R1 types a space, L1 erases, and START ends. The game has
capital letters only. Afterwards choose SAVE in the first menu.

Standard Character Color Edit changes the colors of the game's own characters. After the character and the weapon, A, B and C
are three colors of the costume, read by name with their place in the palette. Cross opens the palette, the arrows move in it, and
Cross again keeps the color. L3 in the palette opens the Color List here too (see above). DEFAULT, FINISH and CANCEL are below. In its questions, Left goes to Yes.

In World Competition, Up and Down choose between Tournament and League. A tournament reads your next match, then the
others of your group; Up and Down read the other groups, Left and Right the later tournaments. A league reads your next
match, and who you have won against and lost to; Up and Down read the other matches, and Right the League Ranking (Left
goes back). In both, Cross starts your match and Triangle leaves.

In Chronicles of the Sword, Cross skips the opening film. In the briefing, each unit is read with its details; Cross opens its
menu (SORTIE SETTING puts it in the battle, and it is then read "in the sortie"), and START opens the Briefing Menu. Next you
choose where each unit starts: Left and Right change the place. On the map:

- the game explains itself in text boxes now and then. Each is read when it opens; Up and Down scroll it and read the lines
  that come into view ("blank" is an empty row), and Cross goes on;
- the arrows or the left stick move the cursor. A unit or a stronghold under it is read: whose it is, its details, and
  where it is. Strongholds have no names in the game, so they are called by where they lie: "enemy north-west
  stronghold";
- F or L3 tells what the cursor is on (a unit, a stronghold or "Road"), where that is, and what is nearest up, right, down and
  left. The place is two numbers: "MEMORY: 18, 1." is 18 to the east and 1 to the north, counted from the south-west corner of
  the roads, in the same measure as distances. Off the roads you hear the numbers alone. In MOVE it is where the route ends, and
  where the roads lead from there. Like the context key it acts when you let go, and held for 60 frames (a second) it is sent
  to the game;
- G or R3 tells the condition of what the cursor is on: "Health 300/441. Facing enemy Infantry 2.", or "Durability 100/100.
  Empty." Then come the units of the other side near it: "Enemy Cavalry 1, distance 10." On something of the enemy's you hear
  your own units near it. On an empty road, or where a route ends in MOVE, you hear the enemies near that place. Near is 15 or less
  along the road, as in the warnings. Enemies inside a stronghold are not named;
- L1 and R1 jump from one of your units to the next. Cross opens its menu;
- MOVE lets you choose where a unit goes. Hold a direction to follow a road: each stronghold you come to is read, and when you
  stop, what is there. F or L3 tells where the roads lead from there. Cross sends the unit to that place;
- to hear what is around, or where the roads lead, each time you stop, without a key, set Map Surroundings to Automatic in the settings;
- in MOVE, L1 and R1 also put the cursor on one of your own units or strongholds, the nearest first, and L2 and R2 on one of the
  enemy's. You hear which it is, its distance, and where a unit is or how strong a stronghold is. A fortified
  stronghold has its level in front, "Level 3 enemy west stronghold": only these buttons tell it. The distance is how long the road
  to it is for the unit you are moving: a whole map is some 45 wide and 65 high. Nothing is ordered until you press Cross, and Triangle goes back. Time stands still meanwhile. Enemies
  inside a stronghold are not among the units: the stronghold tells how many it holds;
- on a large map a place can be too far for one move, as the game limits how long a route may be. You hear so, and which stronghold
  to go to first: "Too far for one move: go to your left central stronghold first." Where a fork of the road brings you closer, you hear
  its coordinates too: "or closer, to the fork at 53, 46." L3 (F) says where the cursor is as you steer there. The cursor is first back on your unit.
  Circle then sends the unit to that stop at once: to the nearer of the two when there are two ("Circle: Go there.", with Button Help on). Cross closes MOVE without an order;
- units of the same kind have a number, "enemy Infantry 2", so that you know which one you are targeting. It stays theirs when others
  fall. A number you never hear may be a unit inside a stronghold. Strongholds have one only where two would have the same
  name: "enemy middle west 1 stronghold", "enemy middle west 2 stronghold";
- soldiers you have to save (chronicle 8) are called by their army, "Halteese Infantry 1". You hear when one is attacked and where,
  when a unit of yours reaches it, and whether it is rescued or defeated. As the map opens you
  hear where they stand, after your strongholds. In MOVE they are on L1 and R1, with your own;
- some strongholds have a mission, a condition their battles are fought under, such as "POISON". It is read with the stronghold,
  on the map and in MOVE, and as a battle there begins, when the game shows it on the fighters (flames, ice, lightning).
  Under COIN COLLECTOR each hit knocks out coins: how many you ended with is read after the battle;
- time goes on while you look around. START stops it, and FIELD MAP in its menu lets you look at the map with time
  stopped. MISSION reads what to do to win. Time can also stop for a moment each time L1 or R1 takes you to a unit: Unit Speech
  Delay, on the Verbosity page of the settings;
- you are warned when an enemy unit on the move comes close to one of your units or strongholds, a few seconds before it attacks:
  "Enemy Infantry close to your north stronghold. Distance 15." Warnings and events are read in the order they come;
- "your main stronghold" is always the one you must not lose. The enemy's, once you have taken it, is called by its place,
  "your east stronghold";
- when a chronicle is won and units have joined you, L1 or R1 on CHRONICLE RESULT turns to a page with who they are, and back;
- you hear when a unit sets out, arrives or meets an enemy, and when a stronghold is attacked, lost or won. After a
  message such as "Allied stronghold has fallen!" the game waits for Cross;
- a unit facing an enemy has BATTLE in its menu: you then fight yourself. Otherwise they fight on their own. Two quick strikes
  of steel, the second higher, tell at once when they meet, or when your unit is at a stronghold of yours that is under attack, over whatever is
  being said (Contact Alert, on the Sound Effects page). With the second strike an octave lower than the first, an enemy
  begins to attack one of your strongholds; with it an octave higher, one of your units begins to attack an enemy stronghold.
  The enemy's attack sounds once, yours for each unit that begins or joins it. One soft tap on wood tells that a unit has
  arrived where you sent it, without attacking (Contact Alert too).

In Practice's Glossary, a term is read whole when you open it. Up and Down scroll it and read the line that comes into view; L1 and
R1 go to the next term, or to the next kind of term in the list.

When the game asks for buttons quickly in a story scene ("right G"), they are said as they appear, or a little before
with Quick Time Handicap (in the settings): press as soon as you have heard them. With a direction and a button, hold the direction, then press the button; if
nothing happens, press it again.

In Tales of Souls, each page of the story is read when it opens. Up and Down scroll it, and read the line that comes
into view. A word such as "right" or "right G" spoken over a scene is a button to press at once. The letters are the
game's own: A, B, K and G, which are Square, Triangle, Circle and Cross unless you changed them.

## The two keys

The first key opens the settings, the second describes what is selected:

- Tab on the keyboard, SELECT (Create on a DualSense, Back or View on others) on the controller, held alone for 90 frames (a
  second and a half): the settings of Soulcalibur III Access. SELECT still does what it does in the game, at once, and so do
  START and SELECT pressed together; only holding it alone, with nothing else pressed, opens the settings;
- G on the keyboard, R3 (press the right stick) on the controller: the context key. It acts when you let go. The game doesn't get
  it, but if you need it in the game, hold it for 60 frames (a second) and let go: it is then sent to the game.

SELECT and R3 held together are the recomp's: see "The recomp's own keys". Neither does anything of ours then.
If you give SELECT or R3 other keys in the recomp's own settings, those work instead.
A second controller has the same keys. Only the controller that opened the settings can use them, until they are closed; when both
hold SELECT, only the first one counts.
During a fight, and when the game asks for a button quickly, the context key belongs to the game; on the map of Chronicles of the
Sword while time is running, it works. Holding SELECT opens the settings anywhere, in a fight too, where the game doesn't stop: pause
first if you don't want to be hit meanwhile. If the game asks for a button quickly while they are open, they close.

During a match, and in its pause menu, L3 says the health of player 1's fighter and R3 that of player 2's: "TAKI, 200." A
fighter starts a round with 240, unless a handicap or a mode changes it. Health Report, in the settings, can make it the number alone.

With the health, its sound comes from where that fighter is (see "The sounds of a fight").

The context key reads all there is to say about the character, costume, weapon, stage or item you are on, how a unit or
stronghold is doing and which opponents are near it on the map of Chronicles of the Sword, a unit type's grades in its briefing, what a color is on in Standard Character Color Edit, or the picture of the Art Gallery you are on. Press it again to
start over. It says nothing where there is nothing to describe. When two players choose at the same time, each one's
R3 describes their own choice.

In the settings, Up and Down move, Left and Right change the value, L1 and R1 (Q and E) change the page, and the context key
explains the option you are on. Cross and Square lower a value as Left does, Circle and Triangle raise it as Right does. SELECT (or
Tab) closes them, and so does any other button of the game (START, L2, R2, L3), without doing anything in the game. "Settings closed" is followed by what the game shows now. A change counts at once and is saved.

- Descriptions: Characters, Costumes, Created Characters, Stages, Weapons, Weapon Effects, Character Creation Items, Alignment
  and Temperament, Map Surroundings (Chronicles of the Sword) and Museum Pictures (the Art Gallery). Each is Manual (you press the context key to hear it) or Automatic (it is read as you move);
- Verbosity: Buttons Interrupt Speech. Off lets speech finish unless something new is read. On stops it whenever you press
  a button;

  Button Help. On, as at first, the buttons that a screen shows are read once, after the rest ("L1 or R1: Change Costume").
  Those that only move, confirm or go back are left out. The keys of this program are also said once, after the memory card
  check as the game starts. Off, none of these are read;

  Health Report. Verbose says the fighter's name with their health ("TAKI, 200."), Brief the number alone ("200");

  Sale Status First. Off, as at first, the Shop reads an item you can't buy as "Defender: 11200, sold out"; on, as "Sold out. Defender: 11200";

  Quick Time Handicap, from 0 to 8 frames, 0 at first: how long before the buttons of a quick-time event appear they are read.
  More gives you more time to react; 0 reads them as they appear, as a sighted player sees them;

  Unit Speech Delay, from 0 to 5000 milliseconds in steps of 250, 0 (off) at first: how long time stands still on the map of
  Chronicles of the Sword when L1 or R1 takes you to one of your units, so that you can hear about it. Each press of L1 or R1
  starts it anew. Any other button of the game ends it, and does what it always does. It is a handicap override;
- Sound Effects: UI Sounds. On, this menu makes the sounds of the game's own Options menu, as loud as SE VOLUME is in the
  game's Sound Settings. Off, it makes none;

  Ambience, from 0 to 15: how loud the sounds of the stages (wind, water, crowds) are, in fights and at the stage select.
  12, as at first, is as the game has them, and 0 is off;

  My Side. Player 1, as at first, or Player 2: which fighter is yours when two people play. The options below go by it.
  Against the computer your side is known by itself, and this doesn't count;

  My Action Cues and My Posture Cues (0 at first), Opponent Action Cues, Opponent Posture Cues, My Health Monitor, Opponent
  Health Monitor and Player Pings (12 at first): how loud the sounds of a fight are, from 0 to 15 as the
  game's own volumes. 0 turns one off. Left and Right play it at its new volume;

  Action Cue Timing. Startup, an attack sounds as it begins; Active, as it can first hit;

  Ring Edge Cues and Wall Cues, 0 to 15 and 12 at first: how loud the sounds near the ring's edge and near a wall are;

  Grab Indicator, 0 to 15 and 12 at first: how loud the ticks of a fighter who comes within reach of a grab, or leaves it, are;

  Grab View. Me, as at first, ticks when your opponent comes within reach of your grab; Opponent, when you come within
  reach of theirs;

  Bomb Cues, 0 to 15 and 12 at first: how loud the bomb of Soul Arena's Blast Chase is;

  Contact Alert, 0 to 15 and 12 at first: how loud the sounds of units that meet, and of attacks on
  strongholds, yours and the enemy's, in Chronicles of the Sword are, and the tap as a unit of yours arrives;
- Learn Sounds: each of our sounds, to get to know them. Up and Down play each as you come to it, in its middle form if
  it has several. Left and Right go round its forms (an attack low, mid or high; a fighter nearer or further into the screen;
  health at 5, 25, 50 or 75 percent, or over it; crouching or standing up; how much of a fuse is left;
  a fighter in a grab's reach lying down, crouching, standing or in the air; units that meet, or a stronghold
  of yours or the enemy's attacked) and play each. Cross, Square, Circle and Triangle play the sound again without speech.
  The context key explains it. Nothing is changed here;
- Advanced: Automatically update game engine. On, Play SC3 Access.exe looks for a newer Soulcalibur III Recomp each time you start it,
  and asks before it updates. Off, it doesn't look. Automatically update Access: the same for a newer Soulcalibur III Access.
  These count from the next start.

They are kept in SC3Access\settings.ini, which stays when you copy a newer version over this one. Delete it to go back to the
original settings.

## The sounds of a fight

Soulcalibur III Access adds short sounds of its own to fights. Each comes from the side the fighter is on: the further
apart the two are, the further to the left and right. It follows when they change sides. Headphones help. Learn Sounds, in the
settings, plays each of them.

Attacks (Opponent Action Cues; My Action Cues for your own, off at first):

- the note is the height: high for a high attack, middle for a mid, low for a low;
- the sound is the kind: one soft note for a horizontal attack, one hard, solid note for a vertical one, one thump
  as of a drum for a kick;
- the same sound as a chord, three notes at once, is an attack that can't be guarded: horizontal, vertical or a kick, and high,
  mid or low, as the others. A move that can be held may begin so, then sound as what it becomes;
- a rising sound is a grab;
- a short rush of air is a wind-up: an attack is coming, and its own sound follows as it begins. Only some attacks have one;
- the note bends up at its end when the fighter is further into the screen than the other, as after a step with Up, and
  down when nearer (8-Way Position, in Learn Sounds).

Missed attacks sound too. With Action Cue Timing on Startup, as it is at first, this is a handicap override: you hear an attack
two frames after it begins, before it can be clearly seen. On Active, you hear it as it can first hit, and an attack stopped before that
makes no sound. Set the volume to 0 to play without.

Posture (Opponent Posture Cues; My Posture Cues for your own, off at first): a very short falling sound when a fighter crouches, and
a rising one when they stand up from it. Attacks that duck make them too.

Health (My Health Monitor, Opponent Health Monitor): one bell when a fighter's health falls to 75 percent, two at 50, three at
25, and a fast alarm at 5. Each is heard once a round.

L3 and R3 (Player Pings): with the health, its sound comes from where that fighter is: L3 player 1's, R3 player 2's. A chord of bells
is over 75 percent, one bell 75 or less, two 50, three 25, and a fast alarm 5. It bends up as it ends when the fighter is further into
the screen than the other, down when nearer, and not at all when they are level.

The ring's edge and walls (Ring Edge Cues, Wall Cues): two sounds that go on for as long as a fighter is near one, about three
steps away or less:

- wind is an edge of the ring that can be fallen over. Knocked over it, a fighter is out of the ring and loses the round;
- a low, throbbing bass is a wall. A low wall counts too, though a fighter thrown high can go over it.

Neither ever sounds quite the same: the wind has gusts, and soft notes like a ringing bowl come and go over the bass, different ones each
time. Gusts and notes tell nothing by themselves.
Each comes from the side the edge or the wall is on, and grows louder as the fighter comes closer. It is higher when the edge is
further into the screen than the fighter, and lower when it is nearer. In a corner you can hear both. Each
follows whichever of you is closer to one, you or your opponent: so you hear when you are in danger, and when a ring out is within your reach.

Grab range (Grab Indicator): one short tick, as of wood, when your opponent comes within reach of your grab (A+G or B+G), and the
same tick backwards when they leave it. Both come from your own side, as the grab is yours. They sound whatever your opponent is
doing, and the pitch says how they are, an octave each: highest in the air, then standing, crouching, and lowest lying down. A grab
mostly catches only a standing fighter. The tick bends up when you are further into the screen than your opponent, and down when
nearer. Characters sway as they stand: at the very end of the reach it can tick in and out by itself, and a grab
may miss there. With Grab View on Opponent it tells instead when you come within reach of your opponent's grab, and leave it, from their
side.

The bomb (Bomb Cues), in Blast Chase, Mission 04 of Soul Arena: a dry tick, as of a clock, comes from the side of the fighter who has the bomb, and
follows them. It ticks faster and brighter as the fuse burns down. Hit your opponent to pass the bomb on: when it changes hands, the ticks go over
to the other side at once. Passed on, it has its whole fuse again. The health bells are silent there, as the fuse is the health.

## The recomp's own keys

Soulcalibur III Recomp has keys of its own. Each now says what it did:

- F2, or the controller's PS button (Guide, Home): its settings window (picture, controls, cheats, save states, memory cards). Up and Down
  move through its sections, Right goes into one and Left comes back; L1 and R1 change the section on a controller. In a section the arrows
  move and Cross, Enter or Space chooses. Each setting is read with its value and the recomp's own explanation. A value with "previous" or "next"
  after it has two arrows: Left and Right go from one to the other, and Cross or Enter changes the value. Video's changes need Apply, or Apply
  and save, below them. The game gets no buttons while the window is open. F2 or PS closes it.
  SELECT and R3 held together for a second open and close it too, for when Steam keeps the PS button for itself. To turn that off, see
  Controls there;
- F3: shows how many pictures a second the game makes;
- F5 saves the game as it is at this moment, F7 goes back to it, F6 and Shift+F6 choose one of its slots. With nothing saved
  in the slot, F7 does nothing but say so;
- F8, F9 and F12 take pictures of the screen;
- F11, or Alt+Enter: full screen, or a window;
- Pause stops the game at once and goes on; F10 goes one picture further while it is paused, and does nothing otherwise;
- the key left of 1 (`` ` ``), or a click of the touchpad: fast forward while you hold it.

If you use Steam, turn off Steam > Settings > Controller > Advanced Settings > "Enable Guide Button Chords for controllers":
otherwise Steam takes the controller's PS button for itself. Or hold SELECT and R3 instead.

## If something goes wrong

The folder SC3Access\Log has two new files each time you play. Their names end with the date and time you started:

- `launch_2026-12-13_19-36-05.log`: what Play SC3 Access.exe did (download, update, build)
- `SC3Access_2026-12-13_19-36-09.log`: everything the game said, with times, what was on the screen, and the buttons you
  pressed. It also has the version of the recomp, and when the game's window came to the front

Send the two of the time the problem happened. None is ever deleted: delete old ones whenever you like. Both name the version of Soulcalibur III Access (you also hear it as the game starts:
"Soulcalibur III Access 1.0.3"). Please send these files, and say the version, with a bug report. What each version changed is
in [the changelog](CHANGELOG.md). Problems with the game itself (graphics, sound, crashes that also happen without
Soulcalibur III Access) belong to Soulcalibur III Recomp's own GitHub page.

Options for Play SC3 Access.exe (from a command prompt):

- `--no-update`: do not ask GitHub for updates this time (the recomp must be there already)
- `--build-only`: build, but do not start the game
- `--rebuild`: build the game again (about 15 minutes)
- `--recomp <folder>`: use the SoulCaliburIII_Recomp release in that folder

## Licences

Soulcalibur III Access contains no part of the game or the recomp, and changes nothing of the recomp: it is a plugin of it. It uses Prism (MPL-2.0); its licence and
notices, and those of the compiler's libraries, are in SC3Access\licenses. Our own licence is [MIT](LICENSE).

## Building from source

You need Windows, [Git for Windows](https://gitforwindows.org) for its Git Bash, and the newest release of
[SoulCaliburIII_Recomp](https://github.com/TheBozos/SoulCaliburIII_Recomp/releases/latest) for Windows, unpacked: the compiler is in
its `kit` folder, and the plugin interface in its source. The game doesn't have to be built. If Play SC3 Access.exe has downloaded
the recomp for you, that folder will do.

1. In Git Bash, in the folder of this repository, with the recomp's folder written as Git Bash does (`/c/Games`, not `C:\Games`):

   ```sh
   export RECOMP=/c/Games/SoulCaliburIII_Recomp
   sh dll/build.sh
   sh bootstrap/build.sh
   ```

2. Copy `prism.dll` from the `SC3Access` folder of a release's zip into `out/SC3Access`. It is [Prism](https://github.com/ethindp/prism),
   commit 4f5d359, unchanged, if you would rather build it.
3. `out` now holds the mod, laid out as in the zip. Install it as above.

What is where:

- `dll/src`: SC3Access.dll, which decides what to say and makes the sounds. `plugin.cpp` is where the game calls it.
- `loader`: sc3_access.dll, the small plugin the game loads. It finds SC3Access.dll.
- `bootstrap/src`: Play SC3 Access.exe, which downloads, updates and builds the recomp, and starts the game.

Comments and the changelog name pages of `docs/` and files of `tests/` and `tools/` that are not here: working notes and tests.
