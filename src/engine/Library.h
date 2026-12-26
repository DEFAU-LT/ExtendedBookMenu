#pragma once

// My library: books kept outside the save, for every character (Documents\My Games\Skyrim Special
// Edition\ExtendedBookMenu\Library, one .ebmbook file per book). A copy in a save remembers which library
// book it is (co-save record 'LIBR'): writing in it updates the library; the library's newer text comes
// back into it (by itself, or with Update from library).
//
// The shelves: in a house the player owns, library books are put on the game's own bookshelves
// (PlayerBookShelfContainerScript containers): AddItem through Papyrus, so the shelf's script places
// them on its book spots as it does the player's. Every library book stays there: one taken off is put
// back (a new copy) the next time the player comes in.
namespace engine::Library
{
    struct Entry
    {
        std::string   id;
        std::string   title;
        std::string   author;   // the character who kept it (or last wrote in it)
        std::string   updated;  // "24 Dec 2026"
        std::int64_t  stamp{ 0 };
    };

    [[nodiscard]] std::vector<Entry> List();  // newest first
    [[nodiscard]] std::string        IdOf(RE::FormID a_book);  // "": not a library copy
    [[nodiscard]] bool               IsNewer(RE::FormID a_book);  // the library has newer text than this copy

    bool Keep(RE::FormID a_book, std::string& a_message);              // into the library (this book is its copy)
    bool Unlink(RE::FormID a_book, std::string& a_message);            // this copy goes its own way (the library keeps the book)
    bool Remove(const std::string& a_id, std::string& a_message);      // the library file goes (copies stay, as ordinary books)
    bool Update(RE::FormID a_book, std::string& a_message);            // UI thread: the library's text into this copy
    void TakeCopy(const std::string& a_id);                            // MAIN THREAD: a copy into the player's inventory (toast)

    void OnChanged(RE::FormID a_book, bool a_drawing = false);   // written in / renamed / described: the library follows
    void OnBookOpened(RE::FormID a_book); // auto update
    void OnGameLoaded();                  // auto update of every copy

    // the shelves
    void Install();                        // kDataLoaded: the cell watcher
    void FillShelvesHere(bool a_verbose);  // MAIN THREAD
    void ListShelvesHere();                // MAIN THREAD: the log

    void Save(SKSE::SerializationInterface* a_intfc, std::uint32_t a_type);
    void Load(SKSE::SerializationInterface* a_intfc, std::uint32_t a_version, std::uint32_t a_length);
    void Revert();
}
