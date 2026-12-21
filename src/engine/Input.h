#pragma once

// Our input sink: keys for our text fields and the New book tab, the toggle and close keys, and the
// right-button drag that turns the book.
namespace engine::Input
{
    void Install();  // kDataLoaded
    [[nodiscard]] std::string KeyName(std::uint32_t a_scanCode);  // "H", "Enter"...
}
