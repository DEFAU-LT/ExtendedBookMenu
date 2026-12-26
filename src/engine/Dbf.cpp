#include "engine/Dbf.h"

#include "Settings.h"
#include "engine/Book3D.h"
#include "engine/Library.h"
#include "engine/Meta.h"
#include "engine/Overlay.h"
#include "engine/Sketch.h"

namespace engine::Dbf
{
    namespace
    {
        DBF_API::IFramework1* g_api{ nullptr };
        bool                  g_v9{ false };
        bool                  g_v10{ false };

        // The framework calls us from its book menu (main / UI thread unless marked).
        class Addon final : public DBF_API::IBookAddon
        {
        public:
            void OnBookClosing() override
            {
                logger::info("Book: closing");
                Book3D::OnClosing();
            }

            void OnBookClosed() override
            {
                Sketch::Flush();
                Overlay::OnBookClosed();
                Book3D::OnClosed();
            }

            void OnMenuGone() override { Book3D::OnClosed(); }

            void OnFrame(float a_seconds) override
            {
                Overlay::Tick(a_seconds);
                Book3D::Tick(a_seconds);
            }

            // INPUT THREAD: a press on the book. Ours: the right button turns the book (no page turn);
            // a press on our interface is the framework's to skip (API v9 hit test), not ours here.
            bool OnMouse(bool a_right, bool a_shift) override
            {
                if (a_right && !a_shift && !Overlay::IsOver()) {  // the New book tab's models turn too
                    auto*      input = RE::BSInputDeviceManager::GetSingleton();
                    auto*      keyboard = input ? input->GetKeyboard() : nullptr;
                    const bool ctrl = keyboard && (keyboard->IsPressed(0x1D) || keyboard->IsPressed(0x9D));
                    Book3D::BeginRotate(ctrl);  // Ctrl: the book is moved instead
                    return true;
                }
                return false;
            }
        };

        Addon g_addon;

        void OnEvent(DBF_API::Event a_event, std::uint32_t a_book, void*)
        {
            using E = DBF_API::Event;
            static constexpr const char* kNames[] = { "opened", "closed", "writing started", "writing stopped", "changed", "bookmarks changed",
                "fill enter", "fill done" };
            const auto i = static_cast<std::size_t>(a_event);
            if (Settings::Get().debug && i < std::size(kNames)) {
                logger::info("DBF event: {} ({:08X})", kNames[i], a_book);
            }
            switch (a_event) {
            case E::kBookOpened:
                Book3D::OnOpened();
                Overlay::OnBookOpened();
                Library::OnBookOpened(a_book);
                break;
            case E::kWritingStopped:
            case E::kBookChanged:
                Meta::Touch(a_book);
                Library::OnChanged(a_book);
                break;
            default:
                break;
            }
            Overlay::OnDbfEvent(a_event, a_book);
        }

        bool OverlayHit(float, float, void*) { return Overlay::IsOver(); }
    }

    bool Connect()
    {
        for (const std::uint32_t version : { 10u, 9u, 8u }) {
            DBF_API::Request request;
            request.version = version;
            SKSE::GetMessagingInterface()->Dispatch(DBF_API::kRequestMessage, &request, sizeof(request), DBF_API::kPluginName);
            if (request.api) {
                g_api = request.api;
                g_v9 = version >= 9 && g_api->Version() >= 9;
                g_v10 = version >= 10 && g_api->Version() >= 10;
                break;
            }
        }
        if (!g_api) {
            logger::error("Dynamic Book Framework: not found (or older than 2.0). The menu stays off.");
            return false;
        }
        logger::info("Dynamic Book Framework: API v{} ({})", g_api->Version(),
            g_v9 ? "everything works" : "older than v9: the format bar, page breaks, pictures, undo and clicks on the menu while writing are off - update the framework");
        g_api->AddListener(OnEvent, nullptr);
        if (!g_api->RegisterAddon(&g_addon)) {
            logger::error("Dynamic Book Framework: our book menu add-on was refused");
        }
        if (g_v9) {
            g_api->SetOverlayHitTest(OverlayHit, nullptr);
        }
        return true;
    }

    DBF_API::IFramework1* Api() { return g_api; }
    bool                  HasV9() { return g_v9; }
    bool                  HasV10() { return g_v10; }

    RE::FormID OpenBook() { return g_api ? g_api->GetOpenBook() : 0; }
    bool       IsWriting() { return g_api && g_api->IsWriting(); }

    std::string GetHtml(RE::FormID a_book)
    {
        if (!g_api) {
            return {};
        }
        const auto  size = g_api->GetText(a_book, nullptr, 0);
        std::string out(size + 1, '\0');
        g_api->GetText(a_book, out.data(), out.size());
        out.resize(size);
        return out;
    }

    std::string GetPlainText(RE::FormID a_book)
    {
        if (!g_api) {
            return {};
        }
        const auto  size = g_api->GetPlainText(a_book, nullptr, 0);
        std::string out(size + 1, '\0');
        g_api->GetPlainText(a_book, out.data(), out.size());
        out.resize(size);
        return out;
    }
}
