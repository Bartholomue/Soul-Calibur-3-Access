#include "looks.h"


namespace sc3a::looks
{
    namespace
    {
        struct CharacterLook
        {
            const char *name;
            int costume; // 0: the character has only one, and the screen doesn't name it
            const char *words;
        };
        constexpr CharacterLook kCharacters[] = {
#include "looks_characters.inc"
        };
        struct ColorLook
        {
            const char *name;
            int costume;
            const char *on[3];
        };
        constexpr ColorLook kColors[] = {
#include "looks_colors.inc"
        };
        struct WeaponLook
        {
            const char *who, *name, *words;
        };
        constexpr WeaponLook kWeapons[] = {
#include "looks_weapons.inc"
        };
        struct StageLook
        {
            const char *name, *words;
        };
        constexpr StageLook kStages[] = {
#include "looks_stages.inc"
        };
        struct GalleryLook
        {
            uint32_t category, number;
            const char *words;
        };
        constexpr GalleryLook kGallery[] = {
#include "looks_gallery.inc"
        };

        // The game's numbers for the characters, at the weapon select (USA; docs/GAME.md, "Character select"). The bonus
        // characters' are their disciplines', which custom characters can have too.
        struct Who
        {
            uint32_t number;
            const char *name;
        };
        constexpr Who kWho[] = {
            {0x01, "MITSURUGI"}, {0x02, "SEONG MI-NA"}, {0x03, "TAKI"},      {0x04, "MAXI"},      {0x05, "VOLDO"},
            {0x06, "SOPHITIA"},  {0x07, "SIEGFRIED"},   {0x08, "ROCK"},      {0x0B, "IVY"},       {0x0C, "KILIK"},
            {0x0D, "XIANGHUA"},  {0x0E, "LIZARDMAN"},   {0x0F, "YOSHIMITSU"}, {0x11, "NIGHTMARE"}, {0x12, "ASTAROTH"},
            {0x14, "CERVANTES"}, {0x15, "RAPHAEL"},     {0x16, "TALIM"},     {0x17, "CASSANDRA"}, {0x1A, "YUN-SEONG"},
            {0x22, "SETSUKA"},   {0x23, "TIRA"},        {0x24, "ZASALAMEL"}, {0x25, "OLCADAN"},   {0x26, "ABYSS"},
            {0x30, "AMY"},       {0x41, "MISER"},       {0x42, "GREED"},     {0x43, "ARTHUR"},    {0x44, "HWANG"},
            {0x45, "LUNA"},      {0x46, "VALERIA"},     {0x47, "HUALIN"},    {0x48, "GIRARDOT"},  {0x4A, "DEMUTH"},
            {0x4B, "AURELIA"},   {0x4C, "CHESTER"},     {0x4D, "STRIFE"},    {0x4E, "ABELIA"},    {0x4F, "LYNETTE"},
            {0x51, "LI LONG"},   {0x54, "REVENANT"},
        };

        // The disciplines that aren't a regular character's, by the bonus character who has the same weapons.
        struct Discipline
        {
            const char *name, *who;
        };
        constexpr Discipline kDisciplines[] = {
            {"Katana & Shuriken", "MISER"}, {"Kunai", "GREED"},       {"Katana", "ARTHUR"},        {"Chinese Sword", "HWANG"},
            {"Chinese Blade", "LUNA"},      {"Grieve Edge", "VALERIA"}, {"Greave Edge", "VALERIA"}, {"Staff", "HUALIN"},
            {"Lance", "GIRARDOT"},          {"Steel Fan", "DEMUTH"},  {"Sickle", "AURELIA"},       {"Dagger", "CHESTER"},
            {"Iron Sword", "STRIFE"},       {"Sword & Shield", "ABELIA"}, {"Broadsword & Small Shield", "ABELIA"},
            {"Tambourine", "LYNETTE"},      {"Nunchaku", "LI LONG"},  {"Wave Sword", "REVENANT"},  {"Rapier", "AMY"},
        };
    }

    // looks::weapon by the holder's name, "" when not known.
    static std::string weaponOfWho(const std::string &who, const std::string &name)
    {
        for (const WeaponLook &l : kWeapons)
            if (name == l.name && who == l.who)
                return l.words;
        // Another's weapon (a custom character's): when only one is called that.
        const char *only = nullptr;
        for (const WeaponLook &l : kWeapons)
            if (name == l.name)
            {
                if (only != nullptr)
                    return {};
                only = l.words;
            }
        return only == nullptr ? std::string() : only;
    }

    std::string colored(const std::string &heading, size_t color)
    {
        for (const ColorLook &l : kColors)
            if (color < 3 && heading == std::string(l.name) + ". EDIT COLOR " + std::to_string(l.costume))
                return l.on[color];
        return {};
    }

    std::string character(const std::string &name, const std::string &costume)
    {
        int number = 0;
        const bool edited = costume.compare(0, 11, "EDIT COLOR ") == 0;
        if (edited || costume.compare(0, 8, "COSTUME ") == 0)
            number = costume.back() - '0';
        for (const CharacterLook &c : kCharacters)
            if (name == c.name && number == c.costume)
                return edited ? "Costume " + std::to_string(number) + " in edited colors." : c.words;
        return {};
    }

    std::string galleryPicture(uint32_t category, uint32_t number)
    {
        for (const GalleryLook &g : kGallery)
            if (g.category == category && g.number == number)
                return g.words;
        return {};
    }

    std::string characterName(uint32_t character)
    {
        for (const Who &w : kWho)
            if (w.number == character)
                return w.name;
        return {};
    }

    std::string weaponKind(uint32_t character)
    {
        constexpr struct { uint32_t number; const char *words; } kKinds[] = {
            {0x01, "Mitsurugi's katana"},        {0x02, "Seong Mi-na's polearm"},     {0x03, "Taki's two short swords"}, {0x04, "Maxi's nunchaku"},
            {0x05, "Voldo's katars"},            {0x06, "Sophitia's sword and shield"}, {0x07, "Siegfried's great sword"}, {0x08, "Rock's giant mace"},
            {0x0B, "Ivy's whip sword"},          {0x0C, "Kilik's staff"},             {0x0D, "Xianghua's slim sword"},   {0x0E, "Lizardman's axe and shield"},
            {0x0F, "Yoshimitsu's katana"},       {0x11, "Nightmare's great sword"},   {0x12, "Astaroth's giant axe"},    {0x14, "Cervantes' two swords"},
            {0x15, "Raphael's rapier"},          {0x16, "Talim's elbow blades"},      {0x17, "Cassandra's sword and shield"}, {0x1A, "Yun-seong's saber"},
            {0x22, "Setsuka's umbrella"},        {0x23, "Tira's ring blade"},         {0x24, "Zasalamel's scythe"},      {0x26, "Abyss' scythe"}};
        for (const auto &k : kKinds)
            if (k.number == character)
                return k.words;
        return {};
    }

    std::string weapon(uint32_t character, const std::string &name)
    {
        for (const Who &w : kWho)
            if (w.number == character)
                return weaponOfWho(w.name, name);
        return weaponOfWho({}, name);
    }

    std::string weaponOf(const std::string &discipline, const std::string &name)
    {
        if (discipline.compare(0, 8, "Soul of ") == 0)
        {
            std::string who = discipline.substr(8);
            for (char &c : who)
                c = c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c;
            return weaponOfWho(who, name);
        }
        for (const Discipline &d : kDisciplines)
            if (discipline == d.name)
                return weaponOfWho(d.who, name);
        return weaponOfWho({}, name);
    }

    std::string stage(const std::string &name)
    {
        for (const StageLook &s : kStages)
            if (name == s.name)
                return s.words;
        return {};
    }

    // The keepers are three of the bonus characters (compared with their pictures, 2026-12-17): two in their first costume, whose
    // words are reused, and Valeria in a dress of the Shop's own.
    std::string shopKeeper(int counter)
    {
        switch (counter)
        {
        case 0: return "LYNETTE. " + character("LYNETTE", "COSTUME 1"); // the Armor Shop
        case 1: return "HUALIN. " + character("HUALIN", "COSTUME 1");   // the Weapons Shop
        case 2: // the Items Shop
            return "VALERIA. A woman with dark red hair cut at the jaw, in a black dress that leaves the shoulders bare, under a white "
                   "apron with frills. Gold bands hold her long, loose sleeves, and she wears a black choker with a small pendant. She "
                   "leans toward you among old books and rolled-up maps.";
        }
        return {};
    }
}
