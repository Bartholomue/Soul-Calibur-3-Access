// Our descriptions of what the select screens show only as pictures: the characters in each costume, the weapons and the
// stages. The words are in looks_characters.inc, looks_weapons.inc and looks_stages.inc (docs/READING.md, "Our
// descriptions"); Character Creation's are in creator.cpp. All of them return nothing for what is not described.
#pragma once

#include <cstdint>
#include <string>

namespace sc3a::looks
{
    // By the names the screen shows: "TAKI" and "COSTUME 1". "EDIT COLOR 1" is costume 1 in the player's own colours.
    std::string character(const std::string &name, const std::string &costume);

    // What a color of Standard Character Color Edit is on: "ZASALAMEL. EDIT COLOR 1", as its page is headed, and 0 to 2 for A to C.
    std::string colored(const std::string &heading, size_t color);

    // What a picture of the Museum's Art Gallery shows (looks_gallery.inc), by its category (museum::State: 0 Hi-Res to 4 Special) and its
    // number in it, from 1.
    std::string galleryPicture(uint32_t category, uint32_t number);

    // The name of a character by the game's number for them ("TAKI" for 3), as the select screen draws it; "" when not known.
    std::string characterName(uint32_t character);

    // A character's kind of weapon, by the same number: "Tira's ring blade"; "" when not known.
    std::string weaponKind(uint32_t character);

    // The weapon's name as it is said ("Kafziel 1P"), and the number the game has for who holds it
    // (select::Player::character): names such as "The Ancient" and "Soul Edge" are many weapons.
    std::string weapon(uint32_t character, const std::string &name);

    // The same where the screen gives the weapon's discipline instead ("Soul of Seong Mi-na", "Chinese Sword"): the Shop, EQUIP.
    std::string weaponOf(const std::string &discipline, const std::string &name);

    // The stage's name, with its variation ("Grand Labyrinth (Darkness)").
    std::string stage(const std::string &name);

    // The Shop's keeper at one of its counters (shop::Counter: 0 armor, 1 weapons, 2 items), the picture beside the Shop's
    // menu: three bonus characters, Lynette, Hualin and Valeria, with their names.
    std::string shopKeeper(int counter);
}
