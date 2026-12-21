#pragma once

#include "DynamicBookFrameworkAPI.h"

// The Dynamic Book Framework: its API, and our book menu add-on (the framework calls us from its menu).
namespace engine::Dbf
{
    bool Connect();  // kPostPostLoad. false: the framework is missing (the menu stays off)
    [[nodiscard]] DBF_API::IFramework1* Api();
    [[nodiscard]] bool                  HasV9();  // add-on interfaces, formats, inserts (else: reading tools only)
    [[nodiscard]] bool                  HasV10(); // PickPage (the sketch test)

    [[nodiscard]] RE::FormID OpenBook();  // 0: none
    [[nodiscard]] bool       IsWriting();

    // a book as HTML / rich text (UTF-8)
    [[nodiscard]] std::string GetHtml(RE::FormID a_book);
    [[nodiscard]] std::string GetPlainText(RE::FormID a_book);
}
