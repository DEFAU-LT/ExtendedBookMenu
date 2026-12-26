#pragma once

// Sketching (optional, 1.1 or later): the drawing on a book's pages, so a library book keeps it. A kept
// book's drawing is written to the library when drawing stops or the book closes, not at every stroke.
namespace engine::Sketch
{
    bool                      Connect();  // kPostPostLoad
    [[nodiscard]] bool        Available();
    [[nodiscard]] std::string Get(RE::FormID a_book);  // bytes; "": none
    bool                      Set(RE::FormID a_book, const std::string& a_data);  // "": taken away
    void                      Flush();  // the drawings changed since: to the library
}
