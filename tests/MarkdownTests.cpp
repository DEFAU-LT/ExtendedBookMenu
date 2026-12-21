#include "Test.h"

#include "core/Html.h"
#include "core/Markdown.h"
#include "core/Utf.h"

using namespace ebm::md;

namespace
{
    core::RichText Book(const std::string& a_html) { return core::ImportHtml(core::ToUtf16(a_html), false); }
}

TEST(MarkdownLinesAreParagraphs)
{
    CHECK_EQ(MarkdownToBookHtml("Day one.\nDay two."), std::string("<p>Day one.</p><p>Day two.</p>"));
    CHECK_EQ(MarkdownToBookHtml("A\n\nB"), std::string("<p>A</p><p>B</p>"));
    CHECK_EQ(MarkdownToBookHtml("A\n\n\n\nB"), std::string("<p>A</p><p></p><p>B</p>"));
}

TEST(MarkdownInline)
{
    CHECK_EQ(MarkdownToBookHtml("a **bold** and *it* and _it_"), std::string("<p>a <b>bold</b> and <i>it</i> and <i>it</i></p>"));
    CHECK_EQ(MarkdownToBookHtml("snake_case_word"), std::string("<p>snake_case_word</p>"));
    CHECK_EQ(MarkdownToBookHtml("1 < 2 & \\*no\\*"), std::string("<p>1 &lt; 2 &amp; *no*</p>"));
    CHECK_EQ(MarkdownToBookHtml("**open"), std::string("<p><b>open</b></p>"));
}

TEST(MarkdownHeadingsBreaksImages)
{
    CHECK_EQ(MarkdownToBookHtml("# Title"), std::string("<p align='center'><font size='32'>Title</font></p>"));
    CHECK_EQ(MarkdownToBookHtml("### Small"), std::string("<p align='center'><font size='22'><b>Small</b></font></p>"));
    CHECK_EQ(MarkdownToBookHtml("A\n---\nB"), std::string("<p>A</p>[pagebreak]<p>B</p>"));
    CHECK_EQ(MarkdownToBookHtml("![200x100](img://Textures/x.png)"), std::string("<p><img src='img://Textures/x.png' width='200' height='100'></p>"));
    CHECK_EQ(MarkdownToBookHtml("<p align=\"right\">Signed</p>"), std::string("<p align='right'>Signed</p>"));
}

TEST(TextImport)
{
    CHECK_EQ(TextToBookHtml("a\n\f\nb"), std::string("<p>a</p>[pagebreak]<p>b</p>"));
    CHECK_EQ(TextToBookHtml("one\r\ntwo <3\n\fthree\n"), std::string("<p>one</p><p>two &lt;3</p>[pagebreak]<p>three</p>"));
}

TEST(MarkdownExportRoundTrip)
{
    const auto doc = Book("<p>Plain <b>bold</b> <i>it</i></p><p align='center'>Mid</p><p></p><p>After</p>[pagebreak]<p>Page two</p>");
    const auto md = RichTextToMarkdown(doc);
    CHECK_EQ(md, std::string("Plain **bold** *it*\n\n<p align=\"center\">Mid</p>\n\n\n\nAfter\n\n---\n\nPage two\n"));
    // read back: the same text and page break
    const auto back = Book(MarkdownToBookHtml(md));
    CHECK_EQ(core::ToUtf8(back.text), core::ToUtf8(doc.text));
}

TEST(TextExport)
{
    const auto doc = Book("<p>A</p>[pagebreak]<p>B</p>");
    CHECK_EQ(RichTextToText(doc), std::string("A\n\f\nB\n"));
}

TEST(FileNames)
{
    CHECK_EQ(SafeFileName("Adventurer's Journal"), std::string("Adventurer's Journal"));
    CHECK_EQ(SafeFileName("  a/b:c?.  "), std::string("abc"));
    CHECK_EQ(SafeFileName("???"), std::string("Book"));
}
