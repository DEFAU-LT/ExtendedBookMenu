#pragma once

// Extended Book Menu - tabs from other mods. A plain C interface: an add-on finds the functions with
// GetProcAddress(GetModuleHandleW(L"ExtendedBookMenu.dll"), "EBM_RegisterTab"), at kDataLoaded or later.
// Copy this header into your project (it has no dependencies).
//
// A tab is a row in the menu's left column. Opened, the side panel shows the add-on's own swf (loaded
// into the panel: lay it out 360 wide, from y 0, about 630 high). The swf finds the menu's drawing kit in
// _global.EbmKit (buttons, labels, icons, toasts, footer hints: see ExtendedBookMenu's swf/src/EbmAddons.as)
// and talks to its own plugin with skse.plugins.<YourPlugin>.

#include <cstdint>

extern "C"
{
    struct EBM_TabInfo
    {
        std::uint32_t size;      // sizeof(EBM_TabInfo)
        const char*   id;        // unique, e.g. "sketch"
        const char*   title;     // the row's title, e.g. "Sketch"
        const char*   subtitle;  // the line under it, e.g. "Draw on the pages"
        const char*   icon;      // a menu icon's name ("brush", "pen", "pic"...) or your own: polylines in a
                                 // 24x24 box, "x,y x,y|x,y x,y" (a | starts a new line)
        const char*   swf;       // your panel, under Data/Interface, e.g. "Sketching/SketchPanel.swf"
        // the tab is open with the menu showing (true), or not any more (false). UI thread.
        void (*onActive)(bool a_active, void* a_user);
        void* user;
    };

    // true: added (shown from the next book opened). The strings are copied.
    using EBM_RegisterTab_t = bool (*)(const EBM_TabInfo* a_info);
    // a short message on the menu (UTF-8). ANY THREAD.
    using EBM_Toast_t = void (*)(const char* a_text);
    // the player is typing in one of the menu's fields (keys are text then, not shortcuts). ANY THREAD.
    using EBM_IsTyping_t = bool (*)();
    // the cursor is over the menu (its bars and panels). ANY THREAD.
    using EBM_IsOverMenu_t = bool (*)();
}
