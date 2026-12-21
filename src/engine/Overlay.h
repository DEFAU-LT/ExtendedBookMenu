#pragma once

#include "DynamicBookFrameworkAPI.h"

// Our interface on the Book Menu: Interface/ExtendedBookMenu/ExtendedBookMenu.swf, loaded into the
// menu's own movie (whatever bookmenu.swf a UI overhaul has) when a book opens. It talks to us through
// skse.plugins.ExtendedBookMenu.Call(command, ...); we call its functions on _root.ebm_holder.
namespace engine::Overlay
{
    void Install();  // kDataLoaded: the menu watcher and the Scaleform functions

    void Tick(float a_seconds);  // every frame of the open book (UI thread)
    void OnBookOpened();         // UI thread
    void OnBookClosed();
    void OnDbfEvent(DBF_API::Event a_event, RE::FormID a_book);

    [[nodiscard]] bool IsOver();         // ANY THREAD: the cursor is over our interface
    [[nodiscard]] bool IsShown();        // ANY THREAD: the menu is up
    [[nodiscard]] bool FieldFocused();   // ANY THREAD: one of our text fields takes the keys
    [[nodiscard]] bool LooksMode();      // ANY THREAD: the New book tab (A / D change the look)

    // UI thread: keys for our text field or the New book tab (a_char: the character typed, 0: a key)
    void SendKey(std::uint32_t a_scanCode, std::uint32_t a_char);
    void Toggle();  // show / hide (UI thread)
    void Refresh(); // the state again (UI thread)
    void Toast(const std::string& a_message);  // a short line on our interface (UI thread)
}
