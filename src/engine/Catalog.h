#pragma once

// The looks a new book can have: one per book model the game's books use (Skyrim.esm and every
// plugin), named after a book that has it. Built at kDataLoaded.
namespace engine::Catalog
{
    // a texture swap of the book's record (MODS): one shape of the model wears another texture set.
    // Cover mods (Book Covers Skyrim) give hundreds of books their own cover this way on a few models.
    struct Swap
    {
        std::string name3D;      // the shape it is for
        RE::FormID  textureSet;  // BGSTextureSet
    };

    struct Look
    {
        RE::FormID  templateID{ 0 };  // a book with this model (the new book copies it)
        std::string name;             // shown in the list: the model's kind and a book that uses it
        std::string model;            // its model path (under Meshes)
        bool        note{ false };    // a note (one page)
        std::vector<Swap> swaps;      // its texture swaps (part of what makes the look)
        std::string reading;          // a note's reading model (the book's INAM; "": none) - what the menu shows
    };

    // the model the menu shows for a_look: a note's reading model, else its world model
    [[nodiscard]] const std::string& ShownModel(int a_look);

    void                                   Build();
    [[nodiscard]] const std::vector<Look>& Looks();
    [[nodiscard]] int                      IndexOfModel(std::string_view a_model);  // -1: none
    [[nodiscard]] int                      IndexOfBook(const RE::TESObjectBOOK* a_book);  // its look (model and swaps); -1: none

    // the texture set a_look puts on the shape named a_shape of its world model (nullptr: none)
    [[nodiscard]] RE::BGSTextureSet* SwapFor(int a_look, std::string_view a_shape);
    // a_look's texture swaps put on a copy of its model (its shapes get their own materials); count done
    int ApplySwaps(int a_look, RE::NiAVObject* a_root);

    // MAIN THREAD: a new empty book with look a_look, titled a_title, into the player's inventory
    RE::FormID Create(int a_look, const std::string& a_title);
}
