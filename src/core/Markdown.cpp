#include "core/Markdown.h"

#include "core/Utf.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <vector>

namespace ebm::md
{
    namespace
    {
        void AppendEscaped(std::string& a_out, char a_c)
        {
            switch (a_c) {
            case '&': a_out += "&amp;"; break;
            case '<': a_out += "&lt;"; break;
            case '>': a_out += "&gt;"; break;
            case '\'': a_out += "&#39;"; break;
            case '"': a_out += "&quot;"; break;
            default: a_out += a_c; break;
            }
        }

        std::string Escape(std::string_view a_text)
        {
            std::string out;
            for (const char c : a_text) {
                AppendEscaped(out, c);
            }
            return out;
        }

        std::string_view Trim(std::string_view a_s)
        {
            while (!a_s.empty() && (a_s.front() == ' ' || a_s.front() == '\t')) {
                a_s.remove_prefix(1);
            }
            while (!a_s.empty() && (a_s.back() == ' ' || a_s.back() == '\t' || a_s.back() == '\r')) {
                a_s.remove_suffix(1);
            }
            return a_s;
        }

        std::vector<std::string_view> Lines(std::string_view a_text)
        {
            std::vector<std::string_view> lines;
            std::size_t                   start = 0;
            for (std::size_t i = 0; i <= a_text.size(); ++i) {
                if (i == a_text.size() || a_text[i] == '\n') {
                    auto line = a_text.substr(start, i - start);
                    if (!line.empty() && line.back() == '\r') {
                        line.remove_suffix(1);
                    }
                    lines.push_back(line);
                    start = i + 1;
                }
            }
            if (!lines.empty() && lines.back().empty()) {
                lines.pop_back();  // the file's final newline
            }
            return lines;
        }

        bool IsPageBreak(std::string_view a_line)
        {
            const auto t = Trim(a_line);
            if (t == "[pagebreak]" || t == "<pagebreak>" || t == "\f") {
                return true;
            }
            if (t.size() < 3) {
                return false;
            }
            const char c = t.front();
            return (c == '-' || c == '*' || c == '_') && std::ranges::all_of(t, [c](char x) { return x == c || x == ' '; });
        }

        bool WordChar(char a_c) { return std::isalnum(static_cast<unsigned char>(a_c)) || static_cast<unsigned char>(a_c) >= 0x80; }

        // **bold**, *italic*, _italic_, ![WxH](src), \-escapes -> book HTML
        std::string Inline(std::string_view a_s)
        {
            std::string out;
            bool        bold = false, italic = false;
            for (std::size_t i = 0; i < a_s.size(); ++i) {
                const char c = a_s[i];
                if (c == '\\' && i + 1 < a_s.size()) {
                    AppendEscaped(out, a_s[++i]);
                    continue;
                }
                if (c == '!' && i + 1 < a_s.size() && a_s[i + 1] == '[') {
                    const auto altEnd = a_s.find("](", i + 2);
                    const auto srcEnd = altEnd == std::string_view::npos ? std::string_view::npos : a_s.find(')', altEnd + 2);
                    if (srcEnd != std::string_view::npos) {
                        const auto alt = a_s.substr(i + 2, altEnd - i - 2);
                        const auto src = Trim(a_s.substr(altEnd + 2, srcEnd - altEnd - 2));
                        out += "<img src='" + Escape(src) + "'";
                        const auto x = alt.find('x');
                        if (x != std::string_view::npos) {
                            const int w = std::atoi(std::string(alt.substr(0, x)).c_str());
                            const int h = std::atoi(std::string(alt.substr(x + 1)).c_str());
                            if (w > 0 && h > 0) {
                                out += " width='" + std::to_string(w) + "' height='" + std::to_string(h) + "'";
                            }
                        }
                        out += ">";
                        i = srcEnd;
                        continue;
                    }
                }
                if ((c == '*' || c == '_') && i + 1 < a_s.size() && a_s[i + 1] == c) {
                    out += bold ? "</b>" : "<b>";
                    bold = !bold;
                    ++i;
                    continue;
                }
                if (c == '*' || c == '_') {
                    // an underscore inside a word (snake_case) is a letter
                    const bool inWord = c == '_' && i > 0 && i + 1 < a_s.size() && WordChar(a_s[i - 1]) && WordChar(a_s[i + 1]);
                    if (!inWord) {
                        out += italic ? "</i>" : "<i>";
                        italic = !italic;
                        continue;
                    }
                }
                AppendEscaped(out, c);
            }
            if (italic) {
                out += "</i>";
            }
            if (bold) {
                out += "</b>";
            }
            return out;
        }

        std::string Paragraph(std::string_view a_html, std::string_view a_align = {})
        {
            if (a_align.empty() || a_align == "left") {
                return "<p>" + std::string(a_html) + "</p>";
            }
            return "<p align='" + std::string(a_align) + "'>" + std::string(a_html) + "</p>";
        }
    }

    std::string MarkdownToBookHtml(std::string_view a_markdown)
    {
        std::string out;
        const auto  lines = Lines(a_markdown);
        std::size_t blanks = 0;
        bool        any = false;
        for (const auto line : lines) {
            const auto t = Trim(line);
            if (t.empty()) {
                ++blanks;
                continue;
            }
            if (any && blanks > 1) {
                for (std::size_t i = 0; i < (blanks - 1) / 2; ++i) {
                    out += "<p></p>";
                }
            }
            blanks = 0;
            any = true;
            if (IsPageBreak(t)) {
                out += "[pagebreak]";
                continue;
            }
            if (t.starts_with("#")) {
                std::size_t level = 0;
                while (level < t.size() && t[level] == '#') {
                    ++level;
                }
                if (level <= 6 && level < t.size() && t[level] == ' ') {
                    const auto text = Inline(Trim(t.substr(level)));
                    const char* size = level == 1 ? "32" : level == 2 ? "27" : "22";
                    const auto  body = std::string("<font size='") + size + "'>" + (level >= 3 ? "<b>" + text + "</b>" : text) + "</font>";
                    out += Paragraph(body, "center");
                    continue;
                }
            }
            if (t.starts_with("<p align=")) {
                const auto q = t.find_first_of("'\"", 9);
                const auto q2 = q == std::string_view::npos ? q : t.find(t[q], q + 1);
                const auto close = t.rfind("</p>");
                const auto gt = q2 == std::string_view::npos ? q2 : t.find('>', q2);
                if (q2 != std::string_view::npos && gt != std::string_view::npos && close != std::string_view::npos && close > gt) {
                    out += Paragraph(Inline(t.substr(gt + 1, close - gt - 1)), t.substr(q + 1, q2 - q - 1));
                    continue;
                }
            }
            out += Paragraph(Inline(t));
        }
        return out;
    }

    std::string TextToBookHtml(std::string_view a_text)
    {
        std::string out;
        for (auto line : Lines(a_text)) {
            if (Trim(line) == "[pagebreak]") {
                out += "[pagebreak]";
                continue;
            }
            // a form feed breaks the page where it is; text on either side stays
            bool broke = false;
            for (auto ff = line.find('\f'); ff != std::string_view::npos; ff = line.find('\f')) {
                broke = true;
                if (!Trim(line.substr(0, ff)).empty()) {
                    out += Paragraph(Escape(line.substr(0, ff)));
                }
                out += "[pagebreak]";
                line.remove_prefix(ff + 1);
            }
            if (!Trim(line).empty() || (line.empty() && !broke)) {
                out += Paragraph(Escape(line));
            }
        }
        return out;
    }

    namespace
    {
        const char* AlignName(core::Align a_align)
        {
            switch (a_align) {
            case core::Align::kCenter: return "center";
            case core::Align::kRight: return "right";
            case core::Align::kJustify: return "justify";
            default: return nullptr;
            }
        }

        std::string MdEscape(std::u16string_view a_text, bool a_lineStart)
        {
            std::string out;
            const auto  utf8 = core::ToUtf8(a_text);
            for (std::size_t i = 0; i < utf8.size(); ++i) {
                const char c = utf8[i];
                if (c == '*' || c == '_' || c == '\\' || c == '[' || c == ']' || (c == '#' && a_lineStart && i == 0) || (c == '!' && i + 1 < utf8.size() && utf8[i + 1] == '[')) {
                    out += '\\';
                }
                out += c;
            }
            return out;
        }

        // one paragraph [a_start, a_end) as a Markdown line
        std::string MdParagraph(const core::RichText& a_doc, std::size_t a_start, std::size_t a_end)
        {
            std::string out;
            bool        bold = false, italic = false;
            std::size_t i = a_start;
            while (i < a_end) {
                const char16_t c = a_doc.text[i];
                if (c == core::kImage) {
                    const auto& image = a_doc.ImageAt(i);
                    const auto  size = image.width && image.height ? std::to_string(image.width) + "x" + std::to_string(image.height) : std::string{};
                    out += "![" + size + "](" + core::ToUtf8(image.src) + ")";
                    ++i;
                    continue;
                }
                const auto& style = a_doc.StyleAt(i);
                if (italic && !style.italic) {
                    out += "*";
                    italic = false;
                }
                if (bold && !style.bold) {
                    out += "**";
                    bold = false;
                }
                if (style.bold && !bold) {
                    out += "**";
                    bold = true;
                }
                if (style.italic && !italic) {
                    out += "*";
                    italic = true;
                }
                std::size_t j = i + 1;
                while (j < a_end && a_doc.text[j] != core::kImage && a_doc.StyleAt(j).bold == style.bold && a_doc.StyleAt(j).italic == style.italic) {
                    ++j;
                }
                out += MdEscape(std::u16string_view(a_doc.text).substr(i, j - i), out.empty());
                i = j;
            }
            if (italic) {
                out += "*";
            }
            if (bold) {
                out += "**";
            }
            if (const char* align = AlignName(a_doc.ParagraphAlignAt(a_start))) {
                return std::string("<p align=\"") + align + "\">" + out + "</p>";
            }
            return out;
        }

        template <class F>
        void ForEachParagraph(const core::RichText& a_doc, F&& a_each)
        {
            std::size_t start = 0;
            for (std::size_t i = 0; i <= a_doc.text.size(); ++i) {
                if (i == a_doc.text.size() || core::IsTerminator(a_doc.text[i])) {
                    if (i == a_doc.text.size() && start == i && i > 0) {
                        break;  // ended with a terminator: no last empty paragraph
                    }
                    a_each(start, i, i < a_doc.text.size() && a_doc.text[i] == core::kPageBreak);
                    start = i + 1;
                }
            }
        }
    }

    std::string RichTextToMarkdown(const core::RichText& a_doc)
    {
        std::vector<std::string> blocks;
        ForEachParagraph(a_doc, [&](std::size_t a_start, std::size_t a_end, bool a_pageBreak) {
            blocks.push_back(MdParagraph(a_doc, a_start, a_end));
            if (a_pageBreak) {
                blocks.push_back("---");
            }
        });
        std::string out;
        for (std::size_t i = 0; i < blocks.size(); ++i) {
            if (i > 0) {
                out += "\n\n";
            }
            out += blocks[i];
        }
        out += "\n";
        return out;
    }

    std::string RichTextToText(const core::RichText& a_doc)
    {
        std::string out;
        ForEachParagraph(a_doc, [&](std::size_t a_start, std::size_t a_end, bool a_pageBreak) {
            std::u16string line;
            for (std::size_t i = a_start; i < a_end; ++i) {
                if (a_doc.text[i] != core::kImage) {
                    line += a_doc.text[i];
                }
            }
            out += core::ToUtf8(line) + "\n";
            if (a_pageBreak) {
                out += "\f\n";
            }
        });
        return out;
    }

    std::string SafeFileName(std::string_view a_title)
    {
        std::string out;
        for (const char c : a_title) {
            if (std::string_view("\\/:*?\"<>|").find(c) != std::string_view::npos || static_cast<unsigned char>(c) < 0x20) {
                continue;
            }
            out += c;
        }
        const auto t = Trim(out);
        std::string result(t);
        while (!result.empty() && result.back() == '.') {
            result.pop_back();
        }
        return result.empty() ? "Book" : result;
    }
}
