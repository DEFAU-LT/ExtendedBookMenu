#include "engine/Files.h"

#include <utility>

#include "Settings.h"
#include "core/Html.h"
#include "core/Markdown.h"
#include "core/Utf.h"
#include "engine/Dbf.h"

namespace engine::Files
{
    namespace
    {
        namespace fs = std::filesystem;

        std::string Lower(std::string a_s)
        {
            std::ranges::transform(a_s, a_s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            return a_s;
        }

        std::optional<std::string> ReadFile(const fs::path& a_path)
        {
            std::ifstream in(a_path, std::ios::binary);
            if (!in) {
                return std::nullopt;
            }
            std::string data((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            if (data.starts_with("\xEF\xBB\xBF")) {
                data.erase(0, 3);  // UTF-8 byte order mark
            }
            return data;
        }

        // PNG: width and height from the IHDR chunk
        std::pair<int, int> PngSize(const fs::path& a_path)
        {
            std::ifstream in(a_path, std::ios::binary);
            unsigned char head[24]{};
            if (!in.read(reinterpret_cast<char*>(head), sizeof(head)) || head[1] != 'P' || head[2] != 'N' || head[3] != 'G') {
                return { 0, 0 };
            }
            const auto be = [&](int o) { return (head[o] << 24) | (head[o + 1] << 16) | (head[o + 2] << 8) | head[o + 3]; };
            return { be(16), be(20) };
        }
    }

    std::string ImportsFolder() { return "Data/SKSE/Plugins/DynamicBookFramework/Imports"; }
    std::string ExportsFolder() { return "Data/SKSE/Plugins/DynamicBookFramework/Exports"; }

    std::vector<Entry> Imports()
    {
        std::vector<Entry> out;
        std::error_code    ec;
        fs::create_directories(ImportsFolder(), ec);
        for (const auto& entry : fs::directory_iterator(ImportsFolder(), ec)) {
            if (!entry.is_regular_file(ec)) {
                continue;
            }
            const auto ext = Lower(entry.path().extension().string());
            if (ext == ".txt" || ext == ".md") {
                out.push_back({ entry.path().filename().string(), entry.file_size(ec) });
            }
        }
        std::ranges::sort(out, [](const Entry& a, const Entry& b) { return Lower(a.name) < Lower(b.name); });
        logger::info("Imports: {} files in {}{}", out.size(), ImportsFolder(), ec ? std::format(" (error: {})", ec.message()) : "");
        return out;
    }

    bool Import(RE::FormID a_book, const std::string& a_name, bool a_replace, std::string& a_message)
    {
        auto* api = Dbf::Api();
        if (!api || !a_book) {
            a_message = "No book is open";
            return false;
        }
        if (a_name.find_first_of("\\/") != std::string::npos || a_name.find("..") != std::string::npos) {
            a_message = "Not a file of the Imports folder";
            logger::warn("Import: refused '{}' (a path)", a_name);
            return false;
        }
        const fs::path path = fs::path(ImportsFolder()) / fs::u8path(a_name);
        const auto     data = ReadFile(path);
        if (!data) {
            a_message = "Could not read " + a_name;
            logger::error("Import: could not read {}", path.string());
            return false;
        }
        const bool markdown = Lower(path.extension().string()) == ".md";
        const auto html = markdown ? ebm::md::MarkdownToBookHtml(*data) : ebm::md::TextToBookHtml(*data);
        const bool ok = a_replace ? api->SetText(a_book, html.c_str()) : api->AppendText(a_book, html.c_str());
        logger::info("Import: {} ({} bytes, {}) {} book {:08X}: {} ({} bytes of book HTML)", a_name, data->size(), markdown ? "Markdown" : "text",
            a_replace ? "replaced the text of" : "added to the end of", a_book, ok ? "done" : "the framework refused it", html.size());
        if (Settings::Get().debug) {
            logger::info("Import: HTML starts '{}'", html.substr(0, 300));
        }
        a_message = ok ? (a_replace ? "Imported " : "Added ") + a_name : "The book refused the text";
        return ok;
    }

    bool Export(RE::FormID a_book, const std::string& a_title, bool a_markdown, std::string& a_message)
    {
        if (!Dbf::Api() || !a_book) {
            a_message = "No book is open";
            return false;
        }
        const auto html = Dbf::GetHtml(a_book);
        const auto doc = core::ImportHtml(core::ToUtf16(html), false);
        const auto text = a_markdown ? ebm::md::RichTextToMarkdown(doc) : ebm::md::RichTextToText(doc);

        std::error_code ec;
        fs::create_directories(ExportsFolder(), ec);
        const auto base = ebm::md::SafeFileName(a_title);
        const auto ext = a_markdown ? ".md" : ".txt";
        fs::path   path = fs::path(ExportsFolder()) / fs::u8path(base + ext);
        for (int n = 2; fs::exists(path, ec) && n < 1000; ++n) {
            path = fs::path(ExportsFolder()) / fs::u8path(std::format("{} ({}){}", base, n, ext));
        }
        std::ofstream out(path, std::ios::binary);
        out << text;
        const bool ok = static_cast<bool>(out);
        logger::info("Export: book {:08X} as {} to {} ({} bytes; book HTML {} bytes, {} characters): {}", a_book, a_markdown ? "Markdown" : "text",
            path.string(), text.size(), html.size(), doc.Size(), ok ? "written" : "COULD NOT WRITE");
        a_message = ok ? "Saved " + path.filename().string() : "Could not write the file";
        return ok;
    }

    // Pictures dropped in the inbox (Documents\My Games\Skyrim Special Edition\ExtendedBookMenu\Pictures)
    // are copied into the Pictures folder. With Mod Organizer the game sees a mod's files as they were
    // when it started: a file added to a mod's folder while it runs is not seen, one the game writes is.
    fs::path Inbox()
    {
        const auto logs = SKSE::log::log_directory();
        return logs ? logs->parent_path() / "ExtendedBookMenu" / "Pictures" : fs::path();
    }

    void TakeFromInbox(const fs::path& a_root)
    {
        const auto inbox = Inbox();
        if (inbox.empty()) {
            return;
        }
        std::error_code ec;
        fs::create_directories(inbox, ec);
        int copied = 0;
        for (const auto& entry : fs::directory_iterator(inbox, ec)) {
            if (!entry.is_regular_file(ec) || Lower(entry.path().extension().string()) != ".png") {
                continue;
            }
            const auto to = a_root / entry.path().filename();
            std::error_code e2;
            if (fs::exists(to, e2) && fs::file_size(to, e2) == entry.file_size(e2)) {
                continue;  // already there
            }
            if (fs::copy_file(entry.path(), to, fs::copy_options::overwrite_existing, e2)) {
                ++copied;
                logger::info("Pictures: '{}' taken from the inbox", entry.path().filename().string());
            } else {
                logger::warn("Pictures: '{}' could not be copied from the inbox: {}", entry.path().filename().string(), e2.message());
            }
        }
        static bool told = false;
        if (!std::exchange(told, true) || copied > 0) {
            logger::info("Pictures: inbox for pictures added while the game runs: {} ({} new)", inbox.string(), copied);
        }
    }

    std::vector<Picture> Pictures()
    {
        std::vector<Picture> out;
        const auto&          folder = Settings::Get().picturesFolder;
        const fs::path       root = fs::path("Data") / fs::u8path(folder);
        std::error_code      ec;
        fs::create_directories(root, ec);
        TakeFromInbox(root);
        std::size_t others = 0;
        for (auto it = fs::recursive_directory_iterator(root, ec); it != fs::recursive_directory_iterator(); it.increment(ec)) {
            const auto& entry = *it;
            if (!entry.is_regular_file(ec)) {
                continue;
            }
            if (Lower(entry.path().extension().string()) != ".png") {
                ++others;
                continue;
            }
            Picture p;
            p.name = entry.path().stem().string();
            // its path under our folder, from the folders walked: with Mod Organizer the listing can name the
            // file by a real location elsewhere, so that path is used for nothing
            std::vector<fs::path> parts;
            auto                  at = entry.path();
            for (int d = 0; d <= it.depth(); ++d) {
                parts.push_back(at.filename());
                at = at.parent_path();
            }
            fs::path rel = fs::path(folder);
            for (auto part = parts.rbegin(); part != parts.rend(); ++part) {
                rel /= *part;
            }
            std::tie(p.width, p.height) = PngSize(fs::path("Data") / rel);
            if (p.width <= 0 || p.height <= 0) {
                logger::warn("Pictures: '{}' could not be read as a PNG (listed at '{}'): skipped", (fs::path("Data") / rel).string(), entry.path().string());
                continue;
            }
            auto text = rel.generic_string();
            std::ranges::replace(text, '/', '\\');
            p.src = "img://" + Lower(text);  // the game's image loader keys PNGs by the lower-cased path with '\'
            out.push_back(std::move(p));
        }
        std::ranges::sort(out, [](const Picture& a, const Picture& b) { return Lower(a.name) < Lower(b.name); });
        logger::info("Pictures: {} PNG in Data/{}{}{}", out.size(), folder, others ? std::format(" ({} other files skipped: only PNG works)", others) : "",
            ec ? std::format(" (error: {})", ec.message()) : "");
        if (Settings::Get().debug) {
            for (const auto& p : out) {
                logger::info("  picture {} {}x{} {}", p.name, p.width, p.height, p.src);
            }
        }
        return out;
    }

    void Preload(const std::string& a_src)
    {
        // as the framework does (Flash::PreloadImage): BookMenu::PreloadImagesFromText (AE 51055, SE 50124)
        // registers the image with the game's image loader for as long as the book is open
        auto* ui = RE::UI::GetSingleton();
        if (!ui) {
            return;
        }
        const auto menu = ui->GetMenu<RE::BookMenu>();
        if (!menu || REL::Module::IsVR()) {
            return;
        }
        static const REL::Relocation<std::uintptr_t> fn{ REL::ID(REL::Module::IsAE() ? 51055u : 50124u) };
        static const bool looksRight = [] {
            const auto* code = reinterpret_cast<const std::uint8_t*>(fn.address());
            const bool  ok = code[0] == 0x45 && code[1] == 0x85 && code[2] == 0xC0;  // test r8d, r8d
            if (!ok) {
                logger::warn("Pictures: the game's image preloader was not recognised in this game version; thumbnails are off");
            }
            return ok;
        }();
        if (!looksRight) {
            return;
        }
        // a name with an apostrophe (Journal J'zhar) would end a '...' value early: "..." then
        std::string tag = a_src.find('\'') == std::string::npos ? "<img src='" + a_src + "'>" : "<img src=\"" + a_src + "\">";
        using func_t = void(RE::BookMenu*, char*, std::uint32_t);
        static REL::Relocation<func_t> preload{ fn.address() };
        preload(menu.get(), tag.data(), static_cast<std::uint32_t>(tag.size()));
    }
}
