#pragma once

#include "ExtendedBookMenuAPI.h"

// Tabs from other mods (ExtendedBookMenuAPI.h): kept here, listed in the swf's state, told when they
// are open.
namespace engine::Tabs
{
    void ToState(RE::GFxMovie* a_movie, RE::GFxValue& a_state);  // "addonTabs": [{ id, title, sub, icon, swf }]
    void SetTab(const std::string& a_id);                         // UI thread: the swf opened a tab
    void SetShown(bool a_shown);                                  // UI thread: the menu shows / hides
    void OnClosed();                                              // the book closed
}
