#pragma once

// Import / export between files and book text (pure C++, unit tested: tests/MarkdownTests.cpp).
//
// Markdown (.md), as far as a Skyrim book can show it:
//   # / ## / ### heading      -> a centred paragraph in a bigger font (### : bold)
//   **bold** __bold__         -> <b>          *italic* _italic_ -> <i>
//   ![200x120](img://...)     -> <img src width height> (the alt text may give the size)
//   <p align="center">...</p> -> a paragraph with that alignment (written back the same way)
//   --- / *** / ___ / [pagebreak] alone on a line -> a page break
//   every line is a paragraph; one blank line between two is only a separator, each further pair of
//   blank lines an empty paragraph (so a book written out and read back keeps its spacing)
// Plain text (.txt): every line a paragraph, a form feed (or [pagebreak]) a page break.
// Fonts, sizes and colours have no Markdown form: an export keeps bold, italic, alignment, pictures
// and page breaks.

#include "core/RichText.h"

#include <string>
#include <string_view>

namespace ebm::md
{
    // UTF-8 in, book HTML (UTF-8) out, in the format DynamicBookFrameworkAPI.h reads.
    std::string MarkdownToBookHtml(std::string_view a_markdown);
    std::string TextToBookHtml(std::string_view a_text);

    // A whole book (core::ImportHtml of the framework's GetText) as Markdown / plain text, UTF-8.
    std::string RichTextToMarkdown(const core::RichText& a_doc);
    std::string RichTextToText(const core::RichText& a_doc);

    // What a file name may hold (a book's title as a file name): no \ / : * ? " < > |, trimmed.
    std::string SafeFileName(std::string_view a_title);
}
