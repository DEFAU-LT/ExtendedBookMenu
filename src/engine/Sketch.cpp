#include "engine/Sketch.h"

#include "SketchingAPI.h"
#include "engine/Library.h"

namespace engine::Sketch
{
    namespace
    {
        SKETCH_API::ISketching1* g_api{ nullptr };
        std::mutex               g_lock;
        std::set<RE::FormID>     g_changed;  // drawn on, not in the library yet

        void OnEvent(SKETCH_API::Event a_event, std::uint32_t a_book, std::int32_t, void*)
        {
            using E = SKETCH_API::Event;
            switch (a_event) {
            case E::kStrokeAdded:
            case E::kStrokesErased:
            case E::kUndoRedo:
            case E::kLayersChanged:
                {
                    std::scoped_lock lock(g_lock);
                    g_changed.insert(a_book);
                }
                break;
            case E::kDrawingOff:
                Flush();
                break;
            default:
                break;
            }
        }
    }

    bool Connect()
    {
        SKETCH_API::Request request;
        request.version = 2;  // GetDrawingData
        SKSE::GetMessagingInterface()->Dispatch(SKETCH_API::kRequestMessage, &request, sizeof(request), SKETCH_API::kPluginName);
        g_api = request.api;
        if (!g_api) {
            logger::info("Sketching: not there (or older than 1.1): library books keep no drawings");
            return false;
        }
        logger::info("Sketching: API v{}, library books keep their drawings", g_api->Version());
        g_api->AddListener(OnEvent, nullptr);
        return true;
    }

    bool Available() { return g_api != nullptr; }

    std::string Get(RE::FormID a_book)
    {
        if (!g_api) {
            return {};
        }
        std::string out(g_api->GetDrawingData(a_book, nullptr, 0), '\0');
        const auto  size = g_api->GetDrawingData(a_book, out.data(), out.size());
        return size == out.size() ? out : std::string();
    }

    bool Set(RE::FormID a_book, const std::string& a_data) { return g_api && g_api->SetDrawingData(a_book, a_data.data(), a_data.size()); }

    void Flush()
    {
        std::set<RE::FormID> books;
        {
            std::scoped_lock lock(g_lock);
            books.swap(g_changed);
        }
        for (const auto id : books) {
            Library::OnChanged(id, true);
        }
    }
}
