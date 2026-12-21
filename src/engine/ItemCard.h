#pragma once

// A book's description from the menu shows on its item card (inventory, containers, barter): the game
// reads an item card's description with TESDescription::GetDescription(out, book, 'CNAM'); that call
// is hooked and gives the book's description when it has one (Meta). The menu shows the same text.
namespace engine::ItemCard
{
    void Install();  // at plugin load (SKSE trampoline)

    // MAIN THREAD: the inventory (open under the book) shows a_changed as it is now: its list is rebuilt
    // (a new book is in it) and the item card of the selected item is filled again (a new description)
    void RefreshInventory(const RE::TESBoundObject* a_changed);

    // what the item card shows for a_book (ours, else the book's own CNAM); "" if none
    [[nodiscard]] std::string Description(RE::FormID a_book);
}
