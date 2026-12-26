#pragma once

// Sketching - public API for SKSE plugins (drawings on book pages). Copy this one header into your
// plugin; nothing else is needed.
//
//     // in your SKSE message listener, at kPostPostLoad or later:
//     SKETCH_API::Request request;
//     SKSE::GetMessagingInterface()->Dispatch(SKETCH_API::kRequestMessage, &request, sizeof(request),
//                                             SKETCH_API::kPluginName);
//     if (auto* sketch = request.api) {  // nullptr: not installed, or older than this header
//         float pts[] = { 0.2f, 0.3f, 1.0f,  0.8f, 0.3f, 1.0f };       // x, y, width: three numbers a point
//         SKETCH_API::StrokeDesc s;
//         s.brush = "quill";
//         s.points = pts;
//         s.pointCount = 2;
//         sketch->AddStroke(bookFormID, 0, &s);                           // a line across page 1
//     }
//
// Coordinates are fractions of the page's text area: 0-1 across and down (a little beyond is the
// margin). Sizes are in page pixels (the text area is about 300 x 475). Pages are 0-based single pages.
// Strokes added through the API are saved with the game and can be undone by the player.
// Threads: any (the open book redraws on the next frame).

#include <cstddef>
#include <cstdint>

namespace SKETCH_API
{
    inline constexpr std::uint32_t kVersion = 2;  // 2: a book's whole drawing (GetDrawingData), kLayersChanged
    inline constexpr const char*   kPluginName = "Sketching";
    inline constexpr std::uint32_t kRequestMessage = 0x534B4231;  // 'SKB1'

    class ISketching1;

    struct Request
    {
        std::uint32_t version{ kVersion };
        ISketching1* api{ nullptr };  // filled in by Sketching
    };

    enum class Shape : std::uint8_t
    {
        kPath = 0,     // the points as drawn
        kLine = 1,     // from the first point to the last
        kRect = 2,     // the first and last points are corners
        kEllipse = 3,  // in the box of the first and last points
    };

    struct StrokeDesc
    {
        const char*   brush{ nullptr };     // a brush id ("quill", "pencil", "leaves"...); nullptr: the first brush
        std::uint32_t color{ 0x1E1712 };    // 0xRRGGBB
        float         size{ 0 };            // page pixels; 0: the brush's own
        float         opacity{ 0 };         // 0-1; 0: the brush's own
        Shape         shape{ Shape::kPath };
        bool          fill{ false };        // shapes: filled
        std::uint32_t layer{ 0 };           // a layer id (GetLayers); 0: the active layer
        std::uint32_t seed{ 0 };            // the brush's randomness; 0: any
        const float*  points{ nullptr };    // x, y, width (1 = the size) for each point
        std::uint32_t pointCount{ 0 };
    };

    struct LayerDesc
    {
        std::uint32_t id{ 0 };
        char          name[48]{};
        bool          visible{ true };
        float         opacity{ 1 };
        bool          locked{ false };
    };

    enum class Event : std::uint32_t
    {
        kDrawingOn = 0,       // the player started drawing (the Sketch tab, or the toggle key)
        kDrawingOff = 1,
        kStrokeAdded = 2,     // a_book, a_page
        kStrokesErased = 3,   // a_book, a_page
        kUndoRedo = 4,        // a_book, a_page (-1: several)
        kLayersChanged = 5,   // v2: a_book: a layer made, deleted, moved, hidden, its opacity, locked
    };
    using Listener = void (*)(Event a_event, std::uint32_t a_book, std::int32_t a_page, void* a_user);

    class ISketching1
    {
    public:
        [[nodiscard]] virtual std::uint32_t Version() const = 0;

        // --- drawings -------------------------------------------------------------------------------
        // returns the stroke's id (0: refused - no points, an unknown layer...)
        virtual std::uint32_t AddStroke(std::uint32_t a_book, std::int32_t a_page, const StrokeDesc* a_stroke) = 0;
        [[nodiscard]] virtual std::uint32_t GetStrokeCount(std::uint32_t a_book, std::int32_t a_page) const = 0;
        // the stroke at a_index (drawing order); copies up to a_maxPoints points (x, y, width) into a_points
        // and returns how many it has (0: no such stroke). a_brush: its id, NUL-terminated, cut to a_brushSize.
        virtual std::uint32_t GetStroke(std::uint32_t a_book, std::int32_t a_page, std::uint32_t a_index, StrokeDesc* a_out, char* a_brush,
            std::size_t a_brushSize, float* a_points, std::uint32_t a_maxPoints) const = 0;
        // takes a layer's strokes off a page (0: the active layer); undoable
        virtual bool ClearPage(std::uint32_t a_book, std::int32_t a_page, std::uint32_t a_layer) = 0;
        [[nodiscard]] virtual bool HasDrawings(std::uint32_t a_book) const = 0;

        // --- layers (shared by all the book's pages) -----------------------------------------------------
        virtual std::uint32_t GetLayers(std::uint32_t a_book, LayerDesc* a_out, std::uint32_t a_max) const = 0;  // how many (bottom first)
        virtual std::uint32_t AddLayer(std::uint32_t a_book, const char* a_name) = 0;                               // its id; 0: too many (8)

        // --- the player's tools -----------------------------------------------------------------------
        [[nodiscard]] virtual std::uint32_t GetBrushCount() const = 0;
        // a brush's id and name (NUL-terminated, cut to the sizes); false: no such brush
        virtual bool GetBrush(std::uint32_t a_index, char* a_id, std::size_t a_idSize, char* a_name, std::size_t a_nameSize) const = 0;
        // what the player draws with next (nullptr / 0 / negative: unchanged)
        virtual bool SetTool(const char* a_brush, float a_size, float a_opacity, std::int64_t a_color) = 0;
        [[nodiscard]] virtual bool IsDrawing() const = 0;  // drawing is on
        virtual void               SetDrawing(bool a_on) = 0;

        virtual void AddListener(Listener a_listener, void* a_user) = 0;
        virtual void RemoveListener(Listener a_listener, void* a_user) = 0;

        // --- version 2 ----------------------------------------------------------------------------------
        // a book's whole drawing (its layers and every page's strokes) as bytes, to keep and to put on
        // another book. Copies up to a_size bytes and returns the full size: call with nullptr, 0 first.
        // 0: the book has no drawing.
        virtual std::size_t GetDrawingData(std::uint32_t a_book, void* a_out, std::size_t a_size) const = 0;
        // puts such a drawing on a book in place of its own (nullptr, 0: takes the book's drawing away);
        // not undoable, no event. false: not a drawing (nothing is changed).
        virtual bool SetDrawingData(std::uint32_t a_book, const void* a_data, std::size_t a_size) = 0;

    protected:
        ~ISketching1() = default;
    };
}
