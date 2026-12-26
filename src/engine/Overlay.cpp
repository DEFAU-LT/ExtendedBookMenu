#include "engine/Overlay.h"

#include "Settings.h"
#include "Version.h"
#include "engine/Book3D.h"
#include "engine/Catalog.h"
#include "engine/Covers.h"
#include "engine/Dbf.h"
#include "engine/Tabs.h"
#include "engine/Files.h"
#include "engine/Input.h"
#include "engine/ItemCard.h"
#include "engine/Library.h"
#include "engine/Meta.h"

namespace engine::Overlay
{
    namespace
    {
        constexpr const char* kSwf = "ExtendedBookMenu/ExtendedBookMenu.swf";  // under Data/Interface
        constexpr const char* kHolder = "_root.ebm_holder";
        constexpr int         kHolderDepth = 16000;  // over everything bookmenu.swf draws
        constexpr float       kReadyTimeout = 4.0f;

        std::atomic<bool> g_over{ false };
        std::atomic<bool> g_shown{ false };
        std::atomic<bool> g_field{ false };
        std::atomic<bool> g_looks{ false };

        bool  g_injected{ false };  // UI thread
        bool  g_ready{ false };
        bool  g_timeoutLogged{ false };
        float g_waited{ 0.0f };
        float g_clock{ 0.0f };
        int   g_look{ 0 };
        std::atomic<RE::FormID> g_descChanged{ 0 };  // a book whose description changed while open  // the look picked on the New book tab

        bool Debug() { return Settings::Get().debug; }

        RE::GFxMovieView* Movie()
        {
            auto* ui = RE::UI::GetSingleton();
            if (!ui) {
                return nullptr;
            }
            const auto menu = ui->GetMenu<RE::BookMenu>();
            return menu ? menu->uiMovie.get() : nullptr;
        }

        bool Holder(RE::GFxValue& a_holder)
        {
            auto* movie = Movie();
            return movie && movie->GetVariable(&a_holder, kHolder) && a_holder.IsObject();
        }

        // a function our swf put on its timeline
        bool InvokeSwf(const char* a_name, RE::GFxValue* a_args = nullptr, std::uint32_t a_count = 0)
        {
            RE::GFxValue holder;
            if (!g_ready || !Holder(holder)) {
                return false;
            }
            RE::GFxValue result;
            const bool   ok = holder.Invoke(a_name, &result, a_args, a_count);
            if (!ok && Debug()) {
                logger::warn("Interface: calling {} failed", a_name);
            }
            return ok;
        }

        void UpdateKeyCapture()
        {
            if (auto* api = Dbf::Api(); api && Dbf::HasV9()) {
                api->SetKeyCapture(g_field.load() || g_looks.load());
            }
        }

        // --- values for the swf -------------------------------------------------------------------
        void Set(RE::GFxMovie* a_movie, RE::GFxValue& a_obj, const char* a_name, const std::string& a_value)
        {
            RE::GFxValue v;
            a_movie->CreateString(&v, a_value.c_str());
            a_obj.SetMember(a_name, v);
        }
        void Set(RE::GFxValue& a_obj, const char* a_name, double a_value) { a_obj.SetMember(a_name, RE::GFxValue(a_value)); }
        void SetBool(RE::GFxValue& a_obj, const char* a_name, bool a_value) { a_obj.SetMember(a_name, RE::GFxValue(a_value)); }

        std::string BookTitle(RE::FormID a_book)
        {
            const auto* book = a_book ? RE::TESForm::LookupByID<RE::TESObjectBOOK>(a_book) : nullptr;
            return book && book->GetName() ? book->GetName() : "";
        }

        std::string PagesText()
        {
            auto* api = Dbf::Api();
            const int page = api ? api->GetPage() : -1;
            const int count = api ? api->GetPageCount() : -1;
            if (page < 0 || count <= 0) {
                return "-";
            }
            if (api->IsNoteOpen() || page + 1 >= count) {
                return std::format("{} of {}", page + 1, count);
            }
            return std::format("{}-{} of {}", page + 1, page + 2, count);
        }

        void BuildState(RE::GFxMovie* a_movie, RE::GFxValue& a_state)
        {
            a_movie->CreateObject(&a_state);
            auto*       api = Dbf::Api();
            const auto  book = Dbf::OpenBook();
            const auto  info = Meta::Get(book);
            const auto& s = Settings::Get();
            Set(a_movie, a_state, "title", BookTitle(book));
            Set(a_movie, a_state, "desc", ItemCard::Description(book));  // the item card's text (ours when set)
            SetBool(a_state, "canRename", api && book && api->IsCreatedBook(book));
            Set(a_movie, a_state, "pages", PagesText());
            Set(a_state, "bookmarks", api && book ? api->GetBookmarkCount(book) : 0);
            Set(a_movie, a_state, "now", Meta::NowText());
            Set(a_movie, a_state, "written", info.written.empty() ? std::string("Not written in yet") : "Last written " + info.written);
            Set(a_movie, a_state, "where", Meta::WhereText());  // where the player is now
            SetBool(a_state, "writing", Dbf::IsWriting());
            SetBool(a_state, "note", api && api->IsNoteOpen());
            SetBool(a_state, "v9", Dbf::HasV9());
            SetBool(a_state, "debug", s.debug);
            SetBool(a_state, "startVisible", s.startVisible);
            Set(a_state, "textScale", s.textScale);
            Set(a_movie, a_state, "keyToggle", Input::KeyName(s.toggleKey));
            Set(a_movie, a_state, "keyClose", Input::KeyName(s.closeKey));
            Set(a_movie, a_state, "keySeeThrough", Input::KeyName(s.seeThroughKey));
            Set(a_movie, a_state, "keyPrev", Input::KeyName(s.prevLookKey));
            Set(a_movie, a_state, "keyNext", Input::KeyName(s.nextLookKey));
            Set(a_movie, a_state, "keyWrite", Input::KeyName(api ? api->GetEditKey() : 0x1C));
            Set(a_state, "look", g_look);
            Set(a_movie, a_state, "version", std::format("{}.{}.{}", Version::MAJOR, Version::MINOR, Version::PATCH));
            Tabs::ToState(a_movie, a_state);  // other mods' tabs
        }

        void PushState()
        {
            auto* movie = Movie();
            if (!movie || !g_ready) {
                return;
            }
            RE::GFxValue state;
            BuildState(movie, state);
            InvokeSwf("OnState", &state, 1);
        }

        // --- commands from the swf ------------------------------------------------------------------
        std::string Arg(const RE::GFxFunctionHandler::Params& a_params, std::uint32_t a_i)
        {
            if (a_i >= a_params.argCount) {
                return {};
            }
            const auto& v = a_params.args[a_i];
            if (v.IsString()) {
                return v.GetString();
            }
            if (v.IsNumber()) {
                return std::format("{}", v.GetNumber());
            }
            if (v.IsBool()) {
                return v.GetBool() ? "true" : "false";
            }
            return {};
        }
        double ArgNum(const RE::GFxFunctionHandler::Params& a_params, std::uint32_t a_i, double a_default = 0)
        {
            if (a_i >= a_params.argCount) {
                return a_default;
            }
            const auto& v = a_params.args[a_i];
            if (v.IsNumber()) {
                return v.GetNumber();
            }
            if (v.IsString()) {
                return std::atof(v.GetString());
            }
            if (v.IsBool()) {
                return v.GetBool() ? 1.0 : 0.0;
            }
            return a_default;
        }
        bool ArgBool(const RE::GFxFunctionHandler::Params& a_params, std::uint32_t a_i) { return ArgNum(a_params, a_i) != 0.0 || Arg(a_params, a_i) == "true"; }

        void Reply(RE::GFxFunctionHandler::Params& a_params, bool a_ok, const std::string& a_message)
        {
            RE::GFxValue result;
            a_params.movie->CreateObject(&result);
            SetBool(result, "ok", a_ok);
            Set(a_params.movie, result, "message", a_message);
            *a_params.retVal = result;
        }

        void ListBookmarks(RE::GFxFunctionHandler::Params& a_params)
        {
            auto*        api = Dbf::Api();
            const auto   book = Dbf::OpenBook();
            RE::GFxValue list;
            a_params.movie->CreateArray(&list);
            const int count = api && book ? api->GetBookmarkCount(book) : 0;
            for (int i = 0; i < count; ++i) {
                char          label[256]{};
                std::int32_t  page = -1;
                std::uint32_t color = 0;
                api->GetBookmark(book, i, label, sizeof(label), &page, &color);
                RE::GFxValue item;
                a_params.movie->CreateObject(&item);
                Set(a_params.movie, item, "label", *label ? std::string(label) : std::format("Bookmark {}", i + 1));
                Set(item, "page", page >= 0 ? page + 1 : -1);
                Set(item, "color", color ? color : 0xA33A2E);
                Set(item, "index", i);
                list.PushBack(item);
            }
            if (Debug()) {
                logger::info("Interface: {} bookmarks listed", count);
            }
            *a_params.retVal = list;
        }

        void ListImports(RE::GFxFunctionHandler::Params& a_params)
        {
            RE::GFxValue list;
            a_params.movie->CreateArray(&list);
            for (const auto& entry : Files::Imports()) {
                RE::GFxValue item;
                a_params.movie->CreateObject(&item);
                Set(a_params.movie, item, "name", entry.name);
                Set(a_params.movie, item, "size", entry.bytes < 1024 ? std::format("{} B", entry.bytes) : std::format("{} KB", (entry.bytes + 1023) / 1024));
                list.PushBack(item);
            }
            *a_params.retVal = list;
        }

        std::vector<Files::Picture> g_pictures;

        void ListPictures(RE::GFxFunctionHandler::Params& a_params)
        {
            g_pictures = Files::Pictures();
            RE::GFxValue list;
            a_params.movie->CreateArray(&list);
            for (const auto& p : g_pictures) {
                Files::Preload(p.src);  // so the thumbnail (and the page) finds it
                RE::GFxValue item;
                a_params.movie->CreateObject(&item);
                Set(a_params.movie, item, "name", p.name);
                Set(a_params.movie, item, "src", p.src);
                Set(item, "width", p.width);
                Set(item, "height", p.height);
                list.PushBack(item);
            }
            *a_params.retVal = list;
        }

        void ListLooks(RE::GFxFunctionHandler::Params& a_params)
        {
            RE::GFxValue list;
            a_params.movie->CreateArray(&list);
            for (const auto& look : Catalog::Looks()) {
                RE::GFxValue item;
                a_params.movie->CreateObject(&item);
                Set(a_params.movie, item, "name", look.name);
                SetBool(item, "note", look.note);
                list.PushBack(item);
            }
            *a_params.retVal = list;
        }

        // My library: { books: [{ id, title, author, updated }], linked, newer, auto }
        void ListLibrary(RE::GFxFunctionHandler::Params& a_params, RE::FormID a_book)
        {
            RE::GFxValue out, list;
            a_params.movie->CreateObject(&out);
            a_params.movie->CreateArray(&list);
            const auto books = Library::List();
            for (const auto& e : books) {
                RE::GFxValue item;
                a_params.movie->CreateObject(&item);
                Set(a_params.movie, item, "id", e.id);
                Set(a_params.movie, item, "title", e.title);
                Set(a_params.movie, item, "author", e.author);
                Set(a_params.movie, item, "updated", e.updated);
                list.PushBack(item);
            }
            out.SetMember("books", list);
            const auto id = Library::IdOf(a_book);
            Set(a_params.movie, out, "thisId", id);
            SetBool(out, "linked", !id.empty() && std::ranges::any_of(books, [&](const Library::Entry& e) { return e.id == id; }));
            SetBool(out, "newer", !id.empty() && Library::IsNewer(a_book));
            SetBool(out, "auto", Settings::Get().libraryAutoUpdate);
            *a_params.retVal = out;
        }

        std::string FormatRefusal(const std::string& a_kind)
        {
            if (!Dbf::HasV9()) {
                return "Needs Dynamic Book Framework 2.1 or later";
            }
            if (!Dbf::IsWriting()) {
                return "Start writing first (" + Input::KeyName(Dbf::Api() ? Dbf::Api()->GetEditKey() : 0x1C) + ")";
            }
            return "Could not apply " + a_kind;
        }

        void Command(RE::GFxFunctionHandler::Params& a_params)
        {
            const auto cmd = Arg(a_params, 0);
            auto*      api = Dbf::Api();
            const auto book = Dbf::OpenBook();
            if (Debug() && cmd != "log" && cmd != "over" && cmd != "cover") {  // covers: nine per page, logged by Covers
                logger::info("Interface: {}({}{}{})", cmd, Arg(a_params, 1), a_params.argCount > 2 ? ", " : "", Arg(a_params, 2));
            }

            if (cmd == "log") {
                logger::info("swf: {}", Arg(a_params, 1));
            } else if (cmd == "ready") {
                g_ready = true;
                logger::info("Interface: loaded ({}) after {:.2f} s; {}", Arg(a_params, 1), g_waited, Arg(a_params, 2));
                RE::GFxValue state;
                BuildState(a_params.movie, state);
                *a_params.retVal = state;
            } else if (cmd == "state") {
                RE::GFxValue state;
                BuildState(a_params.movie, state);
                *a_params.retVal = state;
            } else if (cmd == "over") {
                const bool over = ArgBool(a_params, 1);
                if (g_over.exchange(over) != over && Debug()) {
                    logger::info("Interface: cursor {} the menu", over ? "over" : "off");
                }
            } else if (cmd == "shown") {
                g_shown = ArgBool(a_params, 1);
                Book3D::SetMenuShown(g_shown);
                Tabs::SetShown(g_shown);
                if (!g_shown) {
                    g_over = false;
                }
                logger::info("Interface: {}", g_shown ? "shown" : "hidden");
            } else if (cmd == "focus") {
                g_field = ArgBool(a_params, 1);
                UpdateKeyCapture();
            } else if (cmd == "tab") {
                const auto tab = Arg(a_params, 1);
                Tabs::SetTab(tab);
                const bool looks = tab == "new";
                if (g_looks.exchange(looks) != looks) {
                    UpdateKeyCapture();
                    if (looks) {
                        // the list starts on the open book's own look (the book itself is shown, closed)
                        g_look = -1;
                        if (auto* form = book ? RE::TESForm::LookupByID<RE::TESObjectBOOK>(book) : nullptr; form && form->GetModel()) {
                            g_look = Catalog::IndexOfBook(form);
                        }
                        logger::info("Interface: New book: the open book is look {}", g_look);
                        Book3D::EnterLooks();
                    } else {
                        Book3D::LeaveLooks();
                    }
                }
                RE::GFxValue look(static_cast<double>(g_look));
                *a_params.retVal = look;
            } else if (cmd == "title") {
                const auto title = Arg(a_params, 1);
                if (!api || !book || !api->IsCreatedBook(book)) {
                    Reply(a_params, false, "Only books you made can be renamed");
                } else {
                    const bool ok = api->SetBookTitle(book, title.c_str());
                    logger::info("Interface: book {:08X} renamed to '{}': {}", book, title, ok ? "done" : "refused");
                    if (ok) {
                        Library::OnChanged(book);
                    }
                    Reply(a_params, ok, ok ? "Renamed" : "The book could not be renamed");
                }
            } else if (cmd == "desc") {
                Meta::SetDescription(book, Arg(a_params, 1));
                g_descChanged = book;  // the inventory's item card is refreshed when the book closes
                Library::OnChanged(book);
                Reply(a_params, true, "Description saved");
            } else if (cmd == "format") {
                const auto kind = Arg(a_params, 1);
                const auto value = Arg(a_params, 2);
                const bool ok = api && Dbf::HasV9() && api->ApplyFormat(kind.c_str(), value.c_str());
                Reply(a_params, ok, ok ? "" : FormatRefusal(kind));
            } else if (cmd == "pagebreak") {
                const bool ok = api && Dbf::HasV9() && api->InsertHtml("[pagebreak]");
                Reply(a_params, ok, ok ? "New page" : FormatRefusal("a page break"));
            } else if (cmd == "undo" || cmd == "redo") {
                const bool ok = api && Dbf::HasV9() && (cmd == "undo" ? api->Undo() : api->Redo());
                Reply(a_params, ok, ok ? "" : FormatRefusal(cmd));
            } else if (cmd == "pageNext" || cmd == "pagePrev") {
                const int page = api ? api->GetPage() : -1;
                const int step = api && api->IsNoteOpen() ? 1 : 2;
                const int to = page + (cmd == "pageNext" ? step : -step);
                const bool ok = api && page >= 0 && to >= 0 && to < api->GetPageCount() && api->TurnToPage(to);
                Reply(a_params, ok, ok ? "" : "No more pages");
            } else if (cmd == "bookmarks") {
                ListBookmarks(a_params);
            } else if (cmd == "bookmarkAdd") {
                const auto label = Arg(a_params, 1);
                const int  index = api && book ? api->AddBookmark(book, -1, label.c_str(), 0) : -1;
                logger::info("Interface: bookmark '{}' added: index {}", label, index);
                Reply(a_params, index >= 0, index >= 0 ? "Bookmarked" : "Could not add a bookmark");
            } else if (cmd == "bookmarkRemove") {
                const bool ok = api && book && api->RemoveBookmark(book, static_cast<std::int32_t>(ArgNum(a_params, 1)));
                Reply(a_params, ok, ok ? "Bookmark removed" : "Could not remove it");
            } else if (cmd == "bookmarkGo") {
                const bool ok = api && api->GoToBookmark(static_cast<std::int32_t>(ArgNum(a_params, 1)));
                Reply(a_params, ok, ok ? "" : "Could not turn there");
            } else if (cmd == "imports") {
                ListImports(a_params);
            } else if (cmd == "import") {
                std::string message;
                const bool  ok = Files::Import(book, Arg(a_params, 1), ArgBool(a_params, 2), message);
                Reply(a_params, ok, message);
            } else if (cmd == "export") {
                std::string message;
                const bool  ok = Files::Export(book, BookTitle(book), message);
                Reply(a_params, ok, message);
            } else if (cmd == "pictures") {
                ListPictures(a_params);
            } else if (cmd == "picture") {
                const auto i = static_cast<std::size_t>(ArgNum(a_params, 1, -1));
                const int  size = static_cast<int>(ArgNum(a_params, 2, 1));
                if (i >= g_pictures.size()) {
                    Reply(a_params, false, "Pick a picture first");
                } else {
                    const auto& p = g_pictures[i];
                    const auto& s = Settings::Get();
                    const int   w = size <= 0 ? s.pictureSmall : size == 1 ? s.pictureHalf : s.pictureFull;
                    const int   h = p.width > 0 ? std::max(1, w * p.height / p.width) : w;
                    Files::Preload(p.src);
                    const auto html = std::format("<img src={0}{1}{0} width='{2}' height='{3}'>", p.src.find('\'') == std::string::npos ? '\'' : '"', p.src, w, h);
                    const bool ok = api && Dbf::HasV9() && api->InsertHtml(html.c_str());
                    logger::info("Interface: picture {} placed {}x{}: {}", p.src, w, h, ok ? "done" : "refused");
                    Reply(a_params, ok, ok ? "Picture placed" : FormatRefusal("the picture"));
                }
            } else if (cmd == "library") {
                ListLibrary(a_params, book);
            } else if (cmd == "libKeep" || cmd == "libUnlink" || cmd == "libRemove" || cmd == "libUpdate") {
                std::string message;
                const bool  ok = cmd == "libKeep" ? Library::Keep(book, message) : cmd == "libUnlink" ? Library::Unlink(book, message) :
                                 cmd == "libRemove"                         ? Library::Remove(Arg(a_params, 1), message) :
                                                                              Library::Update(book, message);
                Reply(a_params, ok, message);
            } else if (cmd == "libCopy") {
                const auto id = Arg(a_params, 1);
                SKSE::GetTaskInterface()->AddTask([id] { Library::TakeCopy(id); });
                Reply(a_params, true, "Making a copy...");
            } else if (cmd == "looks") {
                ListLooks(a_params);
            } else if (cmd == "cover") {
                const auto& c = Covers::Get(static_cast<int>(ArgNum(a_params, 1, -1)));
                RE::GFxValue out;
                a_params.movie->CreateObject(&out);
                SetBool(out, "ok", c.ok && !c.shown.empty());
                Set(a_params.movie, out, "src", c.shown);
                Set(out, "u0", static_cast<double>(c.u0));
                Set(out, "v0", static_cast<double>(c.v0));
                Set(out, "u1", static_cast<double>(c.u1));
                Set(out, "v1", static_cast<double>(c.v1));
                *a_params.retVal = out;
            } else if (cmd == "look") {
                const int count = static_cast<int>(Catalog::Looks().size());
                if (count > 0) {
                    const int to = (static_cast<int>(ArgNum(a_params, 1)) % count + count) % count;
                    const int dir = ArgNum(a_params, 2, 1) < 0 ? -1 : 1;
                    if (to != g_look) {
                        g_look = to;
                        Book3D::ShowLook(to, dir);
                    }
                }
                *a_params.retVal = RE::GFxValue(static_cast<double>(g_look));
            } else if (cmd == "create") {
                const int  look = static_cast<int>(ArgNum(a_params, 1, g_look));
                const auto title = Arg(a_params, 2);
                SKSE::GetTaskInterface()->AddTask([look, title] {
                    const auto id = Catalog::Create(look, title);
                    SKSE::GetTaskInterface()->AddUITask(
                        [id, title] { Toast(id ? std::format("'{}' is in your inventory", title) : std::string("The book could not be made")); });
                });
                Reply(a_params, true, "Making the book...");
            } else {
                logger::warn("Interface: unknown command '{}'", cmd);
            }
        }

        class CallHandler final : public RE::GFxFunctionHandler
        {
        public:
            void Call(Params& a_params) override
            {
                if (a_params.argCount < 1 || !a_params.args[0].IsString()) {
                    logger::warn("Interface: Call without a command");
                    return;
                }
                Command(a_params);
            }
        };

        CallHandler g_call;

        bool RegisterScaleform(RE::GFxMovieView* a_view, RE::GFxValue* a_root)
        {
            if (!a_view || !a_root) {
                return false;
            }
            RE::GFxValue fn;
            a_view->CreateFunction(&fn, &g_call);
            a_root->SetMember("Call", fn);
            return true;
        }

        // --- loading the swf into the Book Menu's movie ------------------------------------------
        void Inject()
        {
            g_ready = false;
            g_injected = false;
            g_timeoutLogged = false;
            g_waited = 0.0f;
            auto* movie = Movie();
            if (!movie) {
                logger::warn("Interface: the Book Menu has no movie");
                return;
            }
            RE::GFxValue root;
            if (!movie->GetVariable(&root, "_root") || !root.IsObject()) {
                logger::warn("Interface: the Book Menu movie has no _root");
                return;
            }
            RE::GFxValue existing;
            if (movie->GetVariable(&existing, kHolder) && existing.IsObject()) {
                logger::info("Interface: already on this menu");
                g_injected = true;
                return;
            }
            RE::GFxValue args[2];
            args[0].SetString("ebm_holder");
            args[1].SetNumber(kHolderDepth);
            RE::GFxValue holder;
            if (!root.Invoke("createEmptyMovieClip", &holder, args, 2) || !holder.IsObject()) {
                logger::error("Interface: could not make a movie clip on the Book Menu");
                return;
            }
            RE::GFxValue path;
            path.SetString(kSwf);
            RE::GFxValue result;
            const bool   ok = holder.Invoke("loadMovie", &result, &path, 1);
            g_injected = ok;
            const auto rect = movie->GetVisibleFrameRect();
            logger::info("Interface: loading Interface/{} into the Book Menu ({}); visible frame {:.0f}x{:.0f}", kSwf, ok ? "requested" : "FAILED",
                rect.right - rect.left, rect.bottom - rect.top);
        }

        class MenuSink final : public RE::BSTEventSink<RE::MenuOpenCloseEvent>
        {
        public:
            RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* a_event, RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override
            {
                if (!a_event || a_event->menuName != RE::BookMenu::MENU_NAME) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                if (a_event->opening) {
                    if (!Dbf::Api()) {
                        return RE::BSEventNotifyControl::kContinue;
                    }
                    SKSE::GetTaskInterface()->AddUITask([] { Inject(); });
                } else {
                    SKSE::GetTaskInterface()->AddUITask([] { OnBookClosed(); });
                }
                return RE::BSEventNotifyControl::kContinue;
            }
        };

        MenuSink g_menuSink;
    }

    void Install()
    {
        if (auto* scaleform = SKSE::GetScaleformInterface()) {
            scaleform->Register(RegisterScaleform, "ExtendedBookMenu");
            logger::info("Interface: skse.plugins.ExtendedBookMenu.Call registered");
        } else {
            logger::error("Interface: no SKSE Scaleform interface");
        }
        if (auto* ui = RE::UI::GetSingleton()) {
            ui->AddEventSink<RE::MenuOpenCloseEvent>(&g_menuSink);
        }
    }

    void Tick(float a_seconds)
    {
        if (!g_injected) {
            return;
        }
        if (!g_ready) {
            g_waited += a_seconds;
            if (g_waited > kReadyTimeout && !g_timeoutLogged) {
                g_timeoutLogged = true;
                logger::error(
                    "Interface: ExtendedBookMenu.swf has not started after {:.0f} s. Is Data/Interface/{} there (built with build-swf.cmd)? "
                    "Its own log lines start with 'swf:'.",
                    kReadyTimeout, kSwf);
            }
            return;
        }
        g_clock += a_seconds;
        if (g_clock >= 2.0f) {  // the clock, the pages
            g_clock = 0.0f;
            PushState();
        }
    }

    void OnBookOpened()
    {
        SKSE::GetTaskInterface()->AddUITask([] { PushState(); });
    }

    void OnBookClosed()
    {
        Tabs::OnClosed();
        if (g_injected || g_ready) {
            logger::info("Interface: book closed");
        }
        // a new description: the inventory (still open under the book) shows it on the item card at once
        if (const auto changed = g_descChanged.exchange(0)) {
            SKSE::GetTaskInterface()->AddTask([changed] {
                if (auto* form = RE::TESForm::LookupByID<RE::TESBoundObject>(changed)) {
                    ItemCard::RefreshInventory(form);
                    logger::info("Interface: item card of {:08X} refreshed (new description)", changed);
                }
            });
        }
        // the book flies away for a moment while the menu is still drawn: the bars leave with it
        if (g_ready && g_shown) {
            InvokeSwf("OnClosing");
        }
        g_injected = false;
        g_ready = false;
        g_over = false;
        g_shown = false;
        g_field = false;
        g_looks = false;
        if (auto* api = Dbf::Api(); api && Dbf::HasV9()) {
            api->SetKeyCapture(false);
        }
    }

    void OnDbfEvent(DBF_API::Event a_event, RE::FormID)
    {
        if (a_event == DBF_API::Event::kBookClosed) {
            return;
        }
        SKSE::GetTaskInterface()->AddUITask([a_event] {
            PushState();
            if (a_event == DBF_API::Event::kBookmarksChanged) {
                InvokeSwf("OnBookmarksChanged");
            }
        });
    }

    bool IsOver() { return g_shown.load() && g_over.load(); }
    bool IsShown() { return g_shown.load(); }
    bool FieldFocused() { return g_field.load(); }
    bool LooksMode() { return g_looks.load(); }

    void SendKey(std::uint32_t a_scanCode, std::uint32_t a_char)
    {
        RE::GFxValue args[2];
        args[0].SetNumber(static_cast<double>(a_scanCode));
        args[1].SetNumber(static_cast<double>(a_char));
        InvokeSwf("OnKey", args, 2);
    }

    void Toggle()
    {
        if (!g_ready) {
            logger::info("Interface: toggle key, but the interface is not loaded");
            return;
        }
        InvokeSwf("Toggle");
    }

    void Refresh() { PushState(); }

    void Toast(const std::string& a_message)
    {
        auto* movie = Movie();
        if (!movie) {
            return;
        }
        RE::GFxValue text;
        movie->CreateString(&text, a_message.c_str());
        InvokeSwf("OnToast", &text, 1);
    }
}
