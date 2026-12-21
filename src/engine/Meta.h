#pragma once

// What we keep about books, in the save game (co-save record 'META'): a description the player
// writes, and when and where the book was last written in (game time and location, as text).
namespace engine::Meta
{
    struct Info
    {
        std::string description;
        std::string written;  // "8:42 PM, Morndas 17 Last Seed"; empty: never (in this save)
        std::string where;    // "Whiterun"
    };

    [[nodiscard]] Info Get(RE::FormID a_book);
    void               SetDescription(RE::FormID a_book, std::string a_text);
    void               Touch(RE::FormID a_book);  // written in now, here

    [[nodiscard]] std::string NowText();    // the game's time now, same format
    [[nodiscard]] std::string WhereText();  // the player's location now

    void Save(SKSE::SerializationInterface* a_intfc, std::uint32_t a_type);
    void Load(SKSE::SerializationInterface* a_intfc, std::uint32_t a_version, std::uint32_t a_length);
    void Revert();
}
