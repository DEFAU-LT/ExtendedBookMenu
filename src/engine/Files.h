#pragma once

// Files on disk: .txt / .md to import (Data/SKSE/Plugins/DynamicBookFramework/Imports), books exported
// to Data/SKSE/Plugins/DynamicBookFramework/Exports, and PNG pictures for the Pictures tab.
namespace engine::Files
{
    struct Entry
    {
        std::string    name;
        std::uintmax_t bytes{ 0 };
    };
    [[nodiscard]] std::vector<Entry> Imports();
    // replace: the book's whole text; else added after its last page. a_message: what to show
    bool Import(RE::FormID a_book, const std::string& a_name, bool a_replace, std::string& a_message);
    bool Export(RE::FormID a_book, const std::string& a_title, bool a_markdown, std::string& a_message);

    struct Picture
    {
        std::string name;  // file name without the folder
        std::string src;   // img://Textures/... as a page's <img> uses it
        int         width{ 0 };
        int         height{ 0 };
    };
    [[nodiscard]] std::vector<Picture> Pictures();
    void Preload(const std::string& a_src);  // UI thread, book open: the game's image loader learns it (img:// works)

    [[nodiscard]] std::string ImportsFolder();
    [[nodiscard]] std::string ExportsFolder();
}
