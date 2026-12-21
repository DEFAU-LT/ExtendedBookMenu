#include "engine/Tabs.h"

#include "engine/Overlay.h"

namespace engine::Tabs
{
    namespace
    {
        struct Tab
        {
            std::string id, title, subtitle, icon, swf;
            void (*onActive)(bool, void*){ nullptr };
            void* user{ nullptr };
            bool  active{ false };  // what it was last told
        };

        std::mutex       g_lock;
        std::vector<Tab> g_tabs;
        std::string      g_tab;      // the swf's open tab
        bool             g_shown{ false };

        std::string Text(const char* a_s) { return a_s ? a_s : ""; }

        // tells each tab whether it is open now (UI thread)
        void Notify()
        {
            std::vector<std::pair<Tab*, bool>> changed;
            {
                std::scoped_lock lock(g_lock);
                for (auto& tab : g_tabs) {
                    const bool active = g_shown && tab.id == g_tab;
                    if (tab.active != active) {
                        tab.active = active;
                        changed.emplace_back(&tab, active);
                    }
                }
            }
            for (auto& [tab, active] : changed) {
                logger::info("Tabs: '{}' {}", tab->id, active ? "open" : "closed");
                if (tab->onActive) {
                    tab->onActive(active, tab->user);
                }
            }
        }
    }

    void ToState(RE::GFxMovie* a_movie, RE::GFxValue& a_state)
    {
        RE::GFxValue list;
        a_movie->CreateArray(&list);
        std::scoped_lock lock(g_lock);
        for (const auto& tab : g_tabs) {
            RE::GFxValue item, value;
            a_movie->CreateObject(&item);
            const std::pair<const char*, const std::string*> fields[] = { { "id", &tab.id }, { "title", &tab.title }, { "sub", &tab.subtitle },
                { "icon", &tab.icon }, { "swf", &tab.swf } };
            for (const auto& [name, text] : fields) {
                a_movie->CreateString(&value, text->c_str());
                item.SetMember(name, value);
            }
            list.PushBack(item);
        }
        a_state.SetMember("addonTabs", list);
    }

    void SetTab(const std::string& a_id)
    {
        {
            std::scoped_lock lock(g_lock);
            g_tab = a_id;
        }
        Notify();
    }

    void SetShown(bool a_shown)
    {
        {
            std::scoped_lock lock(g_lock);
            g_shown = a_shown;
        }
        Notify();
    }

    void OnClosed()
    {
        {
            std::scoped_lock lock(g_lock);
            g_shown = false;
            g_tab.clear();
        }
        Notify();
    }
}

extern "C" __declspec(dllexport) bool EBM_RegisterTab(const EBM_TabInfo* a_info)
{
    using namespace engine::Tabs;
    if (!a_info || a_info->size < sizeof(EBM_TabInfo) || !a_info->id || !*a_info->id || !a_info->swf || !*a_info->swf) {
        logger::warn("Tabs: a tab was refused (no id or swf, or an older EBM_TabInfo)");
        return false;
    }
    std::scoped_lock lock(g_lock);
    const std::string id = a_info->id;
    if (std::ranges::any_of(g_tabs, [&](const Tab& t) { return t.id == id; }) || id == "write" || id == "marks" || id == "pics" || id == "new" ||
        id == "import" || id == "export") {
        logger::warn("Tabs: tab '{}' is taken", id);
        return false;
    }
    Tab tab;
    tab.id = id;
    tab.title = Text(a_info->title);
    tab.subtitle = Text(a_info->subtitle);
    tab.icon = Text(a_info->icon);
    tab.swf = a_info->swf;
    tab.onActive = a_info->onActive;
    tab.user = a_info->user;
    g_tabs.push_back(std::move(tab));
    logger::info("Tabs: '{}' added ({}, Interface/{})", id, a_info->title ? a_info->title : "", a_info->swf);
    return true;
}

extern "C" __declspec(dllexport) void EBM_Toast(const char* a_text)
{
    if (!a_text) {
        return;
    }
    std::string text = a_text;
    SKSE::GetTaskInterface()->AddUITask([text] { engine::Overlay::Toast(text); });
}

extern "C" __declspec(dllexport) bool EBM_IsTyping() { return engine::Overlay::FieldFocused(); }

extern "C" __declspec(dllexport) bool EBM_IsOverMenu() { return engine::Overlay::IsOver(); }
