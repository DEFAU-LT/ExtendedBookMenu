#include "engine/Library.h"

#include <ctime>
#include <random>

#include "Settings.h"
#include "engine/Catalog.h"
#include "engine/Dbf.h"
#include "engine/ItemCard.h"
#include "engine/Meta.h"
#include "engine/Overlay.h"
#include "engine/Sketch.h"

namespace engine::Library
{
    namespace
    {
        namespace fs = std::filesystem;

        constexpr std::uint32_t kVersion = 1;
        constexpr const char*   kHeader = "Extended Book Menu library book 1";
        constexpr const char*   kExt = ".ebmbook";
        constexpr const char*   kShelfScript = "PlayerBookShelfContainerScript";
        constexpr RE::FormID    kPlayerFaction = 0xDB1;
        constexpr RE::FormID    kPlayerBase = 0x7;

        struct Book  // a library file
        {
            std::string  id, title, author, plugin, model, description, html;
            RE::FormID   local{ 0 };  // the look's book in a_plugin
            std::int64_t stamp{ 0 };
            // Sketching's drawing (bytes); "": none; not set: not known (kept without Sketching, or before 1.2)
            std::optional<std::string> drawing;
        };

        struct Link  // a copy in this save
        {
            std::string  id;
            std::int64_t stamp{ 0 };  // the library version it has
        };

        std::mutex                     g_lock;
        std::map<RE::FormID, Link>     g_links;
        std::set<std::string>          g_shelved;  // "id@cell" (hex cell FormID): put on that house's shelves (the log; a missing one is put back)

        bool Debug() { return Settings::Get().debug; }

        fs::path Folder()
        {
            const auto logs = SKSE::log::log_directory();  // ...\My Games\Skyrim Special Edition\SKSE
            return logs ? logs->parent_path() / "ExtendedBookMenu" / "Library" : fs::path("Data/SKSE/Plugins/ExtendedBookMenu/Library");
        }

        bool SafeId(const std::string& a_id)
        {
            return !a_id.empty() && a_id.size() <= 32 && std::ranges::all_of(a_id, [](char c) { return std::isxdigit(static_cast<unsigned char>(c)) != 0; });
        }

        fs::path PathOf(const std::string& a_id) { return Folder() / (a_id + kExt); }

        std::int64_t Now() { return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count(); }

        std::string NewId()
        {
            std::random_device rd;
            std::mt19937_64    gen((static_cast<std::uint64_t>(rd()) << 32) ^ rd() ^ static_cast<std::uint64_t>(Now()));
            return std::format("{:016x}", gen());
        }

        std::string DateText(std::int64_t a_stamp)
        {
            const std::time_t t = static_cast<std::time_t>(a_stamp);
            std::tm           tm{};
#if defined(_MSC_VER)
            if (localtime_s(&tm, &t) != 0) {
                return {};
            }
#else
            if (!localtime_r(&t, &tm)) {
                return {};
            }
#endif
            char buf[32]{};
            std::strftime(buf, sizeof(buf), "%d %b %Y", &tm);
            return buf;
        }

        // one line values: \ and line breaks escaped
        std::string Escape(const std::string& a_s)
        {
            std::string out;
            for (const char c : a_s) {
                if (c == '\\') {
                    out += "\\\\";
                } else if (c == '\n') {
                    out += "\\n";
                } else if (c != '\r') {
                    out += c;
                }
            }
            return out;
        }

        std::string Unescape(const std::string& a_s)
        {
            std::string out;
            for (std::size_t i = 0; i < a_s.size(); ++i) {
                if (a_s[i] == '\\' && i + 1 < a_s.size()) {
                    out += a_s[i + 1] == 'n' ? '\n' : a_s[i + 1];
                    ++i;
                } else {
                    out += a_s[i];
                }
            }
            return out;
        }

        std::string ToBase64(std::string_view a_data)
        {
            static constexpr char kChars[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
            std::string           out;
            out.reserve((a_data.size() + 2) / 3 * 4);
            for (std::size_t i = 0; i < a_data.size(); i += 3) {
                std::uint32_t v = 0;
                for (std::size_t k = 0; k < 3; ++k) {
                    v = (v << 8) | (i + k < a_data.size() ? static_cast<unsigned char>(a_data[i + k]) : 0u);
                }
                out += kChars[v >> 18];
                out += kChars[(v >> 12) & 63];
                out += i + 1 < a_data.size() ? kChars[(v >> 6) & 63] : '=';
                out += i + 2 < a_data.size() ? kChars[v & 63] : '=';
            }
            return out;
        }

        std::string FromBase64(std::string_view a_text)
        {
            std::string   out;
            std::uint32_t v = 0;
            int           bits = 0;
            out.reserve(a_text.size() / 4 * 3);
            for (const char c : a_text) {
                const int d = c >= 'A' && c <= 'Z' ? c - 'A' : c >= 'a' && c <= 'z' ? c - 'a' + 26 : c >= '0' && c <= '9' ? c - '0' + 52 : c == '+' ? 62 : c == '/' ? 63 : -1;
                if (d < 0) {
                    break;  // '=': the end
                }
                v = (v << 6) | static_cast<std::uint32_t>(d);
                bits += 6;
                if (bits >= 8) {
                    bits -= 8;
                    out += static_cast<char>((v >> bits) & 0xFF);
                }
            }
            return out;
        }

        // the file: a header line, key=value lines, a line "---", then the book's HTML as it is
        std::optional<Book> Read(const fs::path& a_path)
        {
            std::ifstream in(a_path, std::ios::binary);
            if (!in) {
                return std::nullopt;
            }
            std::string line;
            if (!std::getline(in, line) || !line.starts_with(kHeader)) {
                logger::warn("Library: {} is not a library book", a_path.filename().string());
                return std::nullopt;
            }
            Book book;
            while (std::getline(in, line)) {
                if (!line.empty() && line.back() == '\r') {
                    line.pop_back();
                }
                if (line == "---") {
                    book.html.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
                    break;
                }
                const auto eq = line.find('=');
                if (eq == std::string::npos) {
                    continue;
                }
                const auto key = line.substr(0, eq);
                const auto value = Unescape(line.substr(eq + 1));
                if (key == "id") {
                    book.id = value;
                } else if (key == "title") {
                    book.title = value;
                } else if (key == "author") {
                    book.author = value;
                } else if (key == "plugin") {
                    book.plugin = value;
                } else if (key == "form") {
                    book.local = static_cast<RE::FormID>(std::strtoul(value.c_str(), nullptr, 16));
                } else if (key == "model") {
                    book.model = value;
                } else if (key == "updated") {
                    book.stamp = std::strtoll(value.c_str(), nullptr, 10);
                } else if (key == "description") {
                    book.description = value;
                } else if (key == "drawing") {
                    book.drawing = FromBase64(value);
                }
            }
            if (!SafeId(book.id)) {
                logger::warn("Library: {} has no id", a_path.filename().string());
                return std::nullopt;
            }
            return book;
        }

        std::optional<Book> ReadId(const std::string& a_id)
        {
            return SafeId(a_id) ? Read(PathOf(a_id)) : std::nullopt;
        }

        bool Write(const Book& a_book)
        {
            std::error_code ec;
            fs::create_directories(Folder(), ec);
            const auto    path = PathOf(a_book.id);
            const auto    temp = fs::path(path).concat(".tmp");
            std::ofstream out(temp, std::ios::binary | std::ios::trunc);
            out << kHeader << "\n";
            out << "id=" << a_book.id << "\n";
            out << "title=" << Escape(a_book.title) << "\n";
            out << "author=" << Escape(a_book.author) << "\n";
            out << "plugin=" << Escape(a_book.plugin) << "\n";
            out << std::format("form={:06X}\n", a_book.local);
            out << "model=" << Escape(a_book.model) << "\n";
            out << "updated=" << a_book.stamp << "\n";
            out << "description=" << Escape(a_book.description) << "\n";
            if (a_book.drawing) {
                out << "drawing=" << ToBase64(*a_book.drawing) << "\n";
            }
            out << "---\n";
            out << a_book.html;
            out.close();
            if (!out) {
                logger::error("Library: could not write {}", temp.string());
                return false;
            }
            fs::rename(temp, path, ec);  // whole or not at all
            if (ec) {
                logger::error("Library: could not replace {}: {}", path.string(), ec.message());
                return false;
            }
            return true;
        }

        std::string PlayerName()
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            return player && player->GetName() ? player->GetName() : "";
        }

        // the book's look as a book of a plugin (load-order free), and its model as a fallback
        void LookOf(RE::FormID a_book, Book& a_out)
        {
            const auto* form = RE::TESForm::LookupByID<RE::TESObjectBOOK>(a_book);
            const int   look = form ? Catalog::IndexOfBook(form) : -1;
            if (look < 0) {
                return;
            }
            const auto& entry = Catalog::Looks()[look];
            a_out.model = entry.model;
            if (auto* tmpl = RE::TESForm::LookupByID(entry.templateID); tmpl && tmpl->GetFile(0)) {
                a_out.plugin = std::string(tmpl->GetFile(0)->GetFilename());
                a_out.local = tmpl->GetLocalFormID();
            }
        }

        int LookIndex(const Book& a_book)
        {
            if (!a_book.plugin.empty()) {
                if (auto* data = RE::TESDataHandler::GetSingleton()) {
                    if (const auto* tmpl = data->LookupForm<RE::TESObjectBOOK>(a_book.local, a_book.plugin); tmpl) {
                        if (const int look = Catalog::IndexOfBook(tmpl); look >= 0) {
                            return look;
                        }
                    }
                }
            }
            const int look = a_book.model.empty() ? -1 : Catalog::IndexOfModel(a_book.model);
            return look >= 0 ? look : (Catalog::Looks().empty() ? -1 : 0);
        }

        // the library's book into a copy (text, title, description, drawing)
        bool Fill(RE::FormID a_copy, const Book& a_book)
        {
            auto* api = Dbf::Api();
            if (!api || !a_copy) {
                return false;
            }
            const bool ok = api->SetText(a_copy, a_book.html.c_str());
            if (api->IsCreatedBook(a_copy) && !a_book.title.empty()) {
                SKSE::GetTaskInterface()->AddTask([a_copy, title = a_book.title] {  // renaming: main thread
                    auto* form = RE::TESForm::LookupByID<RE::TESObjectBOOK>(a_copy);
                    if (auto* framework = Dbf::Api(); framework && form && (!form->GetName() || title != form->GetName())) {
                        framework->SetBookTitle(a_copy, title.c_str());
                    }
                });
            }
            Meta::SetDescription(a_copy, a_book.description);
            if (a_book.drawing) {
                Sketch::Set(a_copy, *a_book.drawing);
            }
            std::scoped_lock lock(g_lock);
            g_links[a_copy] = { a_book.id, a_book.stamp };
            return ok;
        }

        // --- the shelves ------------------------------------------------------------------------------
        struct Shelf
        {
            RE::TESObjectREFR* ref{ nullptr };
            int                spots{ 0 };  // book spots it is linked to
            int                books{ 0 };  // books in it now
            std::vector<RE::FormID> ids;    // the books in it
        };

        bool HasShelfScript(RE::TESObjectREFR* a_ref)
        {
            auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
            auto* policy = vm ? vm->GetObjectHandlePolicy() : nullptr;
            if (!policy) {
                return false;
            }
            const auto handle = policy->GetHandleForObject(a_ref->GetFormType(), a_ref);
            if (handle == policy->EmptyHandle()) {
                return false;
            }
            RE::BSTSmartPointer<RE::BSScript::Object> object;
            return vm->FindBoundObject(handle, kShelfScript, object) && object;
        }

        std::vector<Shelf> ShelvesIn(RE::TESObjectCELL* a_cell)
        {
            std::vector<Shelf> out;
            a_cell->ForEachReference([&](RE::TESObjectREFR* a_ref) {
                auto* base = a_ref ? a_ref->GetBaseObject() : nullptr;
                if (!base || base->GetFormType() != RE::FormType::Container || a_ref->IsDisabled() || !HasShelfScript(a_ref)) {
                    return RE::BSContainer::ForEachResult::kContinue;
                }
                Shelf shelf{ a_ref };
                // its book spots: the markers it links to (the shelf's own triggers are activators)
                if (const auto* links = a_ref->extraList.GetByType<RE::ExtraLinkedRef>()) {
                    for (const auto& link : links->linkedRefs) {
                        const auto* target = link.refr ? link.refr->GetBaseObject() : nullptr;
                        if (link.keyword && target && target->GetFormType() != RE::FormType::Activator) {
                            ++shelf.spots;
                        }
                    }
                }
                for (const auto& [item, count] : a_ref->GetInventoryCounts([](RE::TESBoundObject& a_item) { return a_item.GetFormType() == RE::FormType::Book; })) {
                    shelf.books += std::max(0, count);
                    if (item && count > 0) {
                        shelf.ids.push_back(item->GetFormID());
                    }
                }
                out.push_back(shelf);
                return RE::BSContainer::ForEachResult::kContinue;
            });
            return out;
        }

        // the player owns this interior: owned by the player or the player faction, or a player house
        bool OwnedHouse(RE::TESObjectCELL* a_cell, std::string& a_why)
        {
            if (!a_cell || !a_cell->IsInteriorCell()) {
                a_why = "not an interior";
                return false;
            }
            if (Settings::Get().libraryAnyHouse) {
                a_why = "the debug setting 'Treat any house as mine'";
                return true;
            }
            if (const auto* owner = a_cell->GetOwner(); owner) {
                if (owner->GetFormID() == kPlayerBase) {
                    a_why = "the cell is owned by the player";
                    return true;
                }
                if (owner->GetFormID() == kPlayerFaction) {
                    a_why = "the cell is owned by the player faction";
                    return true;
                }
            }
            for (auto* location = a_cell->GetLocation(); location; location = location->parentLoc) {
                if (location->HasKeywordString("LocTypePlayerHouse")) {
                    a_why = std::format("its location '{}' is a player house", location->GetName() ? location->GetName() : "");
                    return true;
                }
            }
            a_why = "not owned by the player, and not a player house";
            return false;
        }

        RE::VMHandle HandleOf(RE::TESObjectREFR* a_ref)
        {
            auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
            auto* policy = vm ? vm->GetObjectHandlePolicy() : nullptr;
            return policy ? policy->GetHandleForObject(a_ref->GetFormType(), a_ref) : 0;
        }

        // the shelf's script lays its books out on its spots in UpdateBooks (run when its menu closes)
        bool UpdateShelf(RE::VMHandle a_shelf)
        {
            auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
            if (!vm || !a_shelf) {
                return false;
            }
            RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> none;
            std::unique_ptr<RE::BSScript::IFunctionArguments>          args(RE::MakeFunctionArguments());
            return vm->DispatchMethodCall(a_shelf, kShelfScript, "UpdateBooks", args.get(), none);
        }

        // after the last AddItem of a shelf has run: UpdateBooks
        class ThenUpdate final : public RE::BSScript::IStackCallbackFunctor
        {
        public:
            explicit ThenUpdate(RE::VMHandle a_shelf) : _shelf(a_shelf) {}
            void operator()(RE::BSScript::Variable) override
            {
                const bool ok = UpdateShelf(_shelf);
                if (Debug()) {
                    logger::info("Shelves: books added, the shelf lays them out: {}", ok ? "sent" : "REFUSED");
                }
            }
            void SetObject(const RE::BSTSmartPointer<RE::BSScript::Object>&) override {}

        private:
            RE::VMHandle _shelf;
        };

        // Papyrus AddItem on the shelf (the book goes in its inventory); a_last: then the shelf lays its books out
        bool AddToShelf(RE::TESObjectREFR* a_shelf, RE::TESObjectBOOK* a_book, bool a_last)
        {
            auto*      vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
            const auto handle = HandleOf(a_shelf);
            if (!vm || !handle) {
                return false;
            }
            RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> then;
            if (a_last) {
                then.reset(new ThenUpdate(handle));
            }
            // the arguments are copied onto the new call's stack at once: ours to free
            std::unique_ptr<RE::BSScript::IFunctionArguments> args(
                RE::MakeFunctionArguments(static_cast<RE::TESForm*>(a_book), static_cast<std::int32_t>(1), true));
            return vm->DispatchMethodCall(handle, "ObjectReference", "AddItem", args.get(), then);
        }

        // the player comes into a cell: when it is loaded for the first time (its shelves' scripts are
        // bound then), and every time they go in (a cell still in memory is not loaded again)
        void Arrived()
        {
            if (!Settings::Get().libraryShelves) {
                return;
            }
            SKSE::GetTaskInterface()->AddTask([] {  // a frame later: the player is in the cell
                static RE::FormID                            last = 0;
                static std::chrono::steady_clock::time_point when{};
                auto*      player = RE::PlayerCharacter::GetSingleton();
                auto*      cell = player ? player->GetParentCell() : nullptr;
                const auto now = std::chrono::steady_clock::now();
                if (!cell || !cell->IsInteriorCell() || (cell->GetFormID() == last && now - when < std::chrono::seconds(3))) {
                    return;  // both events of one arrival: once (the shelves' AddItems are not done yet)
                }
                last = cell->GetFormID();
                when = now;
                FillShelvesHere(false);
            });
        }

        class CellWatcher final : public RE::BSTEventSink<RE::TESCellFullyLoadedEvent>, public RE::BSTEventSink<RE::BGSActorCellEvent>
        {
        public:
            RE::BSEventNotifyControl ProcessEvent(const RE::TESCellFullyLoadedEvent* a_event, RE::BSTEventSource<RE::TESCellFullyLoadedEvent>*) override
            {
                auto* player = RE::PlayerCharacter::GetSingleton();
                if (a_event && a_event->cell && player && a_event->cell == player->GetParentCell()) {
                    Arrived();
                }
                return RE::BSEventNotifyControl::kContinue;
            }
            RE::BSEventNotifyControl ProcessEvent(const RE::BGSActorCellEvent* a_event, RE::BSTEventSource<RE::BGSActorCellEvent>*) override
            {
                if (a_event && a_event->flags.get() == RE::BGSActorCellEvent::CellFlag::kEnter) {
                    Arrived();
                }
                return RE::BSEventNotifyControl::kContinue;
            }
        };

        CellWatcher g_watcher;
    }

    std::vector<Entry> List()
    {
        std::vector<Entry> out;
        std::error_code    ec;
        for (const auto& file : fs::directory_iterator(Folder(), ec)) {
            if (file.path().extension() != kExt) {
                continue;
            }
            if (const auto book = Read(file.path())) {
                out.push_back({ book->id, book->title.empty() ? std::string("Untitled") : book->title, book->author, DateText(book->stamp), book->stamp });
            }
        }
        std::ranges::sort(out, [](const Entry& a, const Entry& b) { return a.stamp > b.stamp; });
        return out;
    }

    std::string IdOf(RE::FormID a_book)
    {
        std::scoped_lock lock(g_lock);
        const auto       it = g_links.find(a_book);
        return it != g_links.end() ? it->second.id : std::string();
    }

    bool IsNewer(RE::FormID a_book)
    {
        Link link;
        {
            std::scoped_lock lock(g_lock);
            const auto       it = g_links.find(a_book);
            if (it == g_links.end()) {
                return false;
            }
            link = it->second;
        }
        const auto book = ReadId(link.id);
        return book && book->stamp > link.stamp;
    }

    bool Keep(RE::FormID a_book, std::string& a_message)
    {
        const auto* form = a_book ? RE::TESForm::LookupByID<RE::TESObjectBOOK>(a_book) : nullptr;
        if (!form || !Dbf::Api()) {
            a_message = "No book is open";
            return false;
        }
        if (!IdOf(a_book).empty()) {
            a_message = "Already in your library";
            return true;
        }
        Book book;
        book.id = NewId();
        book.title = form->GetName() ? form->GetName() : "";
        book.author = PlayerName();
        book.description = Meta::Get(a_book).description;
        book.html = Dbf::GetHtml(a_book);
        if (Sketch::Available()) {
            book.drawing = Sketch::Get(a_book);
        }
        book.stamp = Now();
        LookOf(a_book, book);
        if (!Write(book)) {
            a_message = "Could not write to the library";
            return false;
        }
        {
            std::scoped_lock lock(g_lock);
            g_links[a_book] = { book.id, book.stamp };
        }
        logger::info("Library: '{}' ({:08X}) kept as {} (look {} {:06X}, {} bytes, drawing {} bytes)", book.title, a_book, book.id, book.plugin, book.local,
            book.html.size(), book.drawing ? book.drawing->size() : 0);
        a_message = "Kept in your library";
        return true;
    }

    bool Unlink(RE::FormID a_book, std::string& a_message)
    {
        std::scoped_lock lock(g_lock);
        const bool       ok = g_links.erase(a_book) > 0;
        a_message = ok ? "This copy no longer follows the library" : "Not a library book";
        return ok;
    }

    bool Remove(const std::string& a_id, std::string& a_message)
    {
        std::error_code ec;
        const bool      ok = SafeId(a_id) && fs::remove(PathOf(a_id), ec);
        if (ok) {
            std::scoped_lock lock(g_lock);
            std::erase_if(g_links, [&](const auto& a_pair) { return a_pair.second.id == a_id; });
        }
        logger::info("Library: {} removed: {}", a_id, ok ? "done" : ec ? ec.message() : "no such file");
        a_message = ok ? "Removed from your library" : "Could not remove it";
        return ok;
    }

    bool Update(RE::FormID a_book, std::string& a_message)
    {
        const auto id = IdOf(a_book);
        const auto book = id.empty() ? std::nullopt : ReadId(id);
        if (!book) {
            a_message = id.empty() ? "Not a library book" : "The library no longer has this book";
            return false;
        }
        const bool ok = Fill(a_book, *book);
        logger::info("Library: {:08X} updated from {} ({} bytes): {}", a_book, id, book->html.size(), ok ? "done" : "refused");
        a_message = ok ? "Updated from your library" : "The book refused the text";
        return ok;
    }

    void TakeCopy(const std::string& a_id)
    {
        const auto  book = ReadId(a_id);
        const int   look = book ? LookIndex(*book) : -1;
        const auto  id = look >= 0 ? Catalog::Create(look, book->title) : 0;
        const bool  ok = id && Fill(id, *book);
        logger::info("Library: copy of {} ('{}'), look {}: {:08X} {}", a_id, book ? book->title : "", look, id, ok ? "filled" : "FAILED");
        const auto message = !book ? std::string("The library no longer has this book") : ok ? std::format("'{}' is in your inventory", book->title) :
                                                                                                 std::string("The copy could not be made");
        SKSE::GetTaskInterface()->AddUITask([message] { Overlay::Toast(message); });
    }

    void OnChanged(RE::FormID a_book, bool a_drawing)
    {
        const auto id = IdOf(a_book);
        if (id.empty()) {
            return;
        }
        auto book = ReadId(id);
        if (!book) {
            return;  // removed from the library: this copy is an ordinary book now
        }
        const auto* form = RE::TESForm::LookupByID<RE::TESObjectBOOK>(a_book);
        book->title = form && form->GetName() ? form->GetName() : book->title;
        book->author = PlayerName();
        book->description = Meta::Get(a_book).description;
        book->html = Dbf::GetHtml(a_book);
        if (a_drawing && Sketch::Available()) {
            book->drawing = Sketch::Get(a_book);
        }
        book->stamp = std::max(Now(), book->stamp + 1);
        if (Write(*book)) {
            std::scoped_lock lock(g_lock);
            g_links[a_book].stamp = book->stamp;
        }
        if (Debug()) {
            logger::info("Library: {} written from {:08X} ({} bytes{})", id, a_book, book->html.size(),
                a_drawing && book->drawing ? std::format(", drawing {} bytes", book->drawing->size()) : std::string());
        }
    }

    // kept before drawings were (or without Sketching): this copy's drawing goes in the library now
    void AddMissingDrawing(RE::FormID a_book)
    {
        const auto id = IdOf(a_book);
        if (id.empty() || !Sketch::Available() || IsNewer(a_book)) {
            return;
        }
        if (const auto book = ReadId(id); book && !book->drawing && !Sketch::Get(a_book).empty()) {
            OnChanged(a_book, true);
        }
    }

    void OnBookOpened(RE::FormID a_book)
    {
        AddMissingDrawing(a_book);
        if (Settings::Get().libraryAutoUpdate && IsNewer(a_book)) {
            SKSE::GetTaskInterface()->AddUITask([a_book] {
                std::string message;
                if (Update(a_book, message)) {
                    Overlay::Toast(message);
                }
            });
        }
    }

    void OnGameLoaded()
    {
        std::vector<RE::FormID> books;
        {
            std::scoped_lock lock(g_lock);
            for (const auto& [id, link] : g_links) {
                books.push_back(id);
            }
        }
        int updated = 0;
        for (const auto id : books) {
            if (Settings::Get().libraryAutoUpdate && IsNewer(id)) {
                std::string message;
                updated += Update(id, message) ? 1 : 0;
            } else {
                AddMissingDrawing(id);
            }
        }
        logger::info("Library: {} copies in this save, {} updated from the library", books.size(), updated);
    }

    void Install()
    {
        if (auto* events = RE::ScriptEventSourceHolder::GetSingleton()) {
            events->AddEventSink<RE::TESCellFullyLoadedEvent>(&g_watcher);
        }
        if (auto* player = RE::PlayerCharacter::GetSingleton()) {
            player->AsBGSActorCellEventSource()->AddEventSink(static_cast<RE::BSTEventSink<RE::BGSActorCellEvent>*>(&g_watcher));
        }
    }

    void FillShelvesHere(bool a_verbose)
    {
        auto*       player = RE::PlayerCharacter::GetSingleton();
        auto*       cell = player ? player->GetParentCell() : nullptr;
        std::string why;
        if (!OwnedHouse(cell, why)) {
            if (a_verbose || Debug()) {
                logger::info("Shelves: not here ({})", why);
            }
            return;
        }
        auto       shelves = ShelvesIn(cell);
        const auto books = List();
        int        placed = 0;
        std::vector<std::vector<RE::TESObjectBOOK*>> plan(shelves.size());  // the copies each shelf gets
        // every library book stays on this house's shelves: one taken off is put back (a new copy) next time
        std::set<std::string> here;
        for (const auto& shelf : shelves) {
            for (const auto id : shelf.ids) {
                if (auto lib = IdOf(id); !lib.empty()) {
                    here.insert(std::move(lib));
                }
            }
        }
        for (const auto& entry : books) {
            const auto key = std::format("{}@{:08X}", entry.id, cell->GetFormID());
            if (here.contains(entry.id)) {
                continue;  // already on a shelf here
            }
            auto it = std::ranges::find_if(shelves, [](const Shelf& s) { return s.books < s.spots; });
            if (it == shelves.end()) {
                break;  // every spot taken
            }
            const auto book = ReadId(entry.id);
            const int  look = book ? LookIndex(*book) : -1;
            auto*      api = Dbf::Api();
            if (!book || look < 0 || !api) {
                continue;
            }
            const auto id = api->CreateBook(Catalog::Looks()[look].templateID, book->title.c_str());
            auto*      form = id ? RE::TESForm::LookupByID<RE::TESObjectBOOK>(id) : nullptr;
            if (!form) {
                logger::warn("Shelves: could not make a copy of '{}'", book->title);
                continue;
            }
            Fill(id, *book);
            plan[static_cast<std::size_t>(it - shelves.begin())].push_back(form);
            ++it->books;
            std::scoped_lock lock(g_lock);
            g_shelved.insert(key);
        }
        for (std::size_t i = 0; i < shelves.size(); ++i) {
            const auto& list = plan[i];
            for (std::size_t k = 0; k < list.size(); ++k) {
                const bool ok = AddToShelf(shelves[i].ref, list[k], k + 1 == list.size());
                placed += ok ? 1 : 0;
                logger::info("Shelves: '{}' ({:08X}) onto shelf {:08X}: {}", list[k]->GetName() ? list[k]->GetName() : "", list[k]->GetFormID(),
                    shelves[i].ref->GetFormID(), ok ? "sent" : "REFUSED");
            }
            // asked for (the debug button): shelves with books in them but none new lay theirs out too
            if (list.empty() && a_verbose && shelves[i].books > 0) {
                const bool ok = UpdateShelf(HandleOf(shelves[i].ref));
                logger::info("Shelves: shelf {:08X} ({} books in it) asked to lay them out: {}", shelves[i].ref->GetFormID(), shelves[i].books, ok ? "sent" : "REFUSED");
            }
        }
        if (a_verbose || Debug() || placed > 0) {
            logger::info("Shelves: {} ({}): {} shelves, {} library books, {} placed now", cell->GetName() ? cell->GetName() : "", why, shelves.size(),
                books.size(), placed);
        }
    }

    void ListShelvesHere()
    {
        auto*       player = RE::PlayerCharacter::GetSingleton();
        auto*       cell = player ? player->GetParentCell() : nullptr;
        std::string why;
        const bool  owned = OwnedHouse(cell, why);
        logger::info("Shelves: cell '{}' {:08X}: {} ({})", cell && cell->GetName() ? cell->GetName() : "", cell ? cell->GetFormID() : 0,
            owned ? "counts as yours" : "does not count as yours", why);
        if (!cell) {
            return;
        }
        int containers = 0;
        cell->ForEachReference([&](RE::TESObjectREFR* a_ref) {
            auto* base = a_ref ? a_ref->GetBaseObject() : nullptr;
            if (base && base->GetFormType() == RE::FormType::Container) {
                ++containers;
            }
            return RE::BSContainer::ForEachResult::kContinue;
        });
        const auto shelves = ShelvesIn(cell);
        logger::info("Shelves: {} containers here, {} of them bookshelves", containers, shelves.size());
        for (const auto& s : shelves) {
            logger::info("Shelves:   {:08X}: {} book spots, {} books in it", s.ref->GetFormID(), s.spots, s.books);
        }
        std::scoped_lock lock(g_lock);
        logger::info("Shelves: this save has put {} library books on shelves; {} copies follow the library", g_shelved.size(), g_links.size());
    }

    void Save(SKSE::SerializationInterface* a_intfc, std::uint32_t a_type)
    {
        std::scoped_lock lock(g_lock);
        if (!a_intfc->OpenRecord(a_type, kVersion)) {
            logger::error("Save: could not open the library record");
            return;
        }
        const auto writeString = [&](const std::string& a_s) {
            const auto size = static_cast<std::uint32_t>(a_s.size());
            a_intfc->WriteRecordData(size);
            if (size) {
                a_intfc->WriteRecordData(a_s.data(), size);
            }
        };
        a_intfc->WriteRecordData(static_cast<std::uint32_t>(g_links.size()));
        for (const auto& [id, link] : g_links) {
            a_intfc->WriteRecordData(id);
            writeString(link.id);
            a_intfc->WriteRecordData(link.stamp);
        }
        a_intfc->WriteRecordData(static_cast<std::uint32_t>(g_shelved.size()));
        for (const auto& key : g_shelved) {
            writeString(key);
        }
    }

    void Load(SKSE::SerializationInterface* a_intfc, std::uint32_t a_version, std::uint32_t)
    {
        std::scoped_lock lock(g_lock);
        g_links.clear();
        g_shelved.clear();
        if (a_version != kVersion) {
            logger::warn("Load: library record version {} unknown", a_version);
            return;
        }
        const auto readString = [&](std::string& a_s) {
            std::uint32_t size = 0;
            if (!a_intfc->ReadRecordData(size) || size > 256) {
                return false;
            }
            a_s.resize(size);
            return size == 0 || a_intfc->ReadRecordData(a_s.data(), size) == size;
        };
        std::uint32_t count = 0;
        a_intfc->ReadRecordData(count);
        for (std::uint32_t i = 0; i < count; ++i) {
            RE::FormID old = 0, id = 0;
            Link       link;
            if (!a_intfc->ReadRecordData(old) || !readString(link.id) || !a_intfc->ReadRecordData(link.stamp)) {
                logger::error("Load: library record cut short");
                return;
            }
            if (a_intfc->ResolveFormID(old, id)) {
                g_links[id] = link;
            }
        }
        count = 0;
        a_intfc->ReadRecordData(count);
        for (std::uint32_t i = 0; i < count; ++i) {
            std::string key;
            if (!readString(key)) {
                break;
            }
            g_shelved.insert(key);
        }
        logger::info("Load: {} library copies, {} books shelved", g_links.size(), g_shelved.size());
    }

    void Revert()
    {
        std::scoped_lock lock(g_lock);
        g_links.clear();
        g_shelved.clear();
    }
}
