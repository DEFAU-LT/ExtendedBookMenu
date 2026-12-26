#include "engine/SettingsMenu.h"

#include "Settings.h"
#include "engine/Book3D.h"
#include "engine/Library.h"

// SKSEMenuFramework.h includes <windows.h>: keep it in this file only, after the game headers.
#ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#    define NOMINMAX
#endif
#include <cfloat>  // FLT_MAX / FLT_MIN, used by the header

#include "../../external/SKSEMenuFramework/SKSEMenuFramework.h"

namespace engine::SettingsMenu
{
    namespace
    {
        namespace ImGui = ImGuiMCP;

        constexpr float kWidth = 320.0f;

        std::atomic<std::uint32_t*>           g_capturing{ nullptr };  // the key waiting for a press
        SKSEMenuFramework::Model::InputEvent* g_inputHook = nullptr;

        void Changed() { Settings::Get().Save(); }

        // a scan code as the player's keyboard labels it (keys are places on the keyboard: on AZERTY the
        // key at QWERTY's A is labelled Q)
        std::string KeyName(std::uint32_t a_code)
        {
            DWORD thread = 0;
            if (HWND window = ::GetForegroundWindow()) {
                thread = ::GetWindowThreadProcessId(window, nullptr);
            }
            const UINT vk = ::MapVirtualKeyExW(a_code, MAPVK_VSC_TO_VK, ::GetKeyboardLayout(thread));
            if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9')) {
                return std::string(1, static_cast<char>(vk));
            }
            static const std::unordered_map<std::uint32_t, const char*> names = {
                { 0x01, "Esc" }, { 0x0E, "Backspace" }, { 0x0F, "Tab" }, { 0x1C, "Enter" }, { 0x1D, "Left Ctrl" }, { 0x2A, "Left Shift" },
                { 0x36, "Right Shift" }, { 0x38, "Left Alt" }, { 0x39, "Space" }, { 0x3A, "Caps Lock" }, { 0x3B, "F1" }, { 0x3C, "F2" },
                { 0x3D, "F3" }, { 0x3E, "F4" }, { 0x3F, "F5" }, { 0x40, "F6" }, { 0x41, "F7" }, { 0x42, "F8" }, { 0x43, "F9" },
                { 0x44, "F10" }, { 0x57, "F11" }, { 0x58, "F12" }, { 0x9C, "Numpad Enter" }, { 0x9D, "Right Ctrl" }, { 0xB8, "Right Alt" },
                { 0xC7, "Home" }, { 0xC8, "Up" }, { 0xC9, "Page Up" }, { 0xCB, "Left" }, { 0xCD, "Right" }, { 0xCF, "End" },
                { 0xD0, "Down" }, { 0xD1, "Page Down" }, { 0xD2, "Insert" }, { 0xD3, "Delete" },
            };
            const auto it = names.find(a_code);
            return it != names.end() ? it->second : std::format("Key {}", a_code);
        }

        bool __stdcall OnInput(RE::InputEvent* a_event)
        {
            auto* target = g_capturing.load();
            if (!target || !a_event || a_event->GetDevice() != RE::INPUT_DEVICE::kKeyboard) {
                return false;
            }
            const auto* button = a_event->AsButtonEvent();
            if (!button || !button->IsDown()) {
                return true;  // swallow the rest while waiting for a key
            }
            const auto code = button->GetIDCode();
            g_capturing = nullptr;
            if (code != 0x01) {  // Esc cancels
                *target = code;
                Changed();
                logger::info("Settings menu: a key is now 0x{:X}", code);
            }
            return true;
        }

        void Tooltip(const char* a_text)
        {
            ImGui::SameLine();
            ImGui::TextDisabled("(?)");
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("%s", a_text);
            }
        }

        void KeyButton(const char* a_label, std::uint32_t& a_key, const char* a_tip)
        {
            ImGui::Text("%s", a_label);
            ImGui::SameLine(260.0f);
            const bool        waiting = g_capturing.load() == &a_key;
            const std::string text = waiting ? std::string("Press a key... (Esc cancels)") : KeyName(a_key);
            ImGui::PushID(a_label);
            if (ImGui::Button(text.c_str(), ImGui::ImVec2(200.0f, 0.0f))) {
                g_capturing = &a_key;
            }
            ImGui::PopID();
            Tooltip(a_tip);
        }

        bool Slider(const char* a_label, float& a_value, float a_min, float a_max, const char* a_format)
        {
            ImGui::SetNextItemWidth(kWidth);
            return ImGui::SliderFloat(a_label, &a_value, a_min, a_max, a_format);
        }

        bool SliderInt(const char* a_label, int& a_value, int a_min, int a_max)
        {
            ImGui::SetNextItemWidth(kWidth);
            return ImGui::SliderInt(a_label, &a_value, a_min, a_max);
        }

        void __stdcall RenderSettings()
        {
            auto& s = Settings::Get();

            ImGui::SeparatorText("Menu");
            if (ImGui::Checkbox("Show the menu as soon as a book opens", &s.startVisible)) {
                Changed();
            }
            Tooltip("Off: the book opens as usual, and the show / hide key brings the menu up.");
            if (Slider("Text size", s.textScale, 0.8f, 1.6f, "%.2f")) {
                Changed();
            }
            Tooltip("The menu's text, times its normal size. Takes effect the next time a book opens.");
            KeyButton("Show / hide the menu", s.toggleKey, "In an open book. Not Tab: Tab closes the book.");
            KeyButton("Close / open the book", s.closeKey, "Plays the book's own closing animation.");
            KeyButton("New book: previous look", s.prevLookKey, "In the New book tab.");
            KeyButton("New book: next look", s.nextLookKey, "In the New book tab.");
            KeyButton("See-through book", s.seeThroughKey, "The book turns see-through / solid, to draw what is behind it.");

            ImGui::SeparatorText("The book on screen");
            ImGui::TextDisabled("Open a book with the menu shown to see changes live.");
            if (Slider("Size", s.bookScale, 0.2f, 3.0f, "%.2f")) {
                Changed();
            }
            Tooltip("1 = the size the game gives it.");
            ImGui::SetNextItemWidth(kWidth);
            if (ImGui::DragFloat3("Position (left, away, up)", s.bookOffset.data(), 0.05f, -50.0f, 50.0f, "%.2f")) {
                Changed();
            }
            Tooltip("Where the book moves while the menu shows. 0, 0, 0 = where the game puts it. Ctrl + right-button drag on the book moves it too.");
            if (ImGui::Button("Reset size and position")) {
                Book3D::ResetPlace();
            }
            Tooltip("Back to the default size and place (Ctrl+R in a book does the same).");
            if (Slider("Opacity", s.bookOpacity, 0.05f, 1.0f, "%.2f")) {
                Changed();
            }
            Tooltip("Below 1 the world shows through the book.");
            if (Slider("See-through opacity", s.seeThroughOpacity, 0.05f, 1.0f, "%.2f")) {
                Changed();
            }
            Tooltip("The book's opacity while the see-through key is on.");

            ImGui::SeparatorText("Turning the book");
            ImGui::TextDisabled("Right-button drag on the book turns it; R turns it back.");
            if (Slider("Turn speed", s.rotateSpeed, 0.05f, 2.0f, "%.2f")) {
                Changed();
            }
            Tooltip("Degrees per pixel of mouse movement.");
            if (Slider("Spin after letting go", s.rotateFriction, 0.5f, 30.0f, "%.1f")) {
                Changed();
            }
            Tooltip("Higher: the book stops sooner after you let go.");
            if (Slider("R: speed back", s.resetEase, 0.5f, 30.0f, "%.1f")) {
                Changed();
            }

            ImGui::SeparatorText("Animations");
            if (Slider("Close / open (s)", s.closeSeconds, 0.0f, 3.0f, "%.2f")) {
                Changed();
            }
            if (Slider("New book: slide away (s)", s.slideSeconds, 0.05f, 2.0f, "%.2f")) {
                Changed();
            }

            ImGui::SeparatorText("Pictures");
            ImGui::TextDisabled("Width on the page of each picture size (page pixels).");
            if (SliderInt("Small", s.pictureSmall, 20, 1000)) {
                Changed();
            }
            if (SliderInt("Half", s.pictureHalf, 20, 1000)) {
                Changed();
            }
            if (SliderInt("Full", s.pictureFull, 20, 1000)) {
                Changed();
            }

            ImGui::SeparatorText("My library");
            if (ImGui::Checkbox("Library books update by themselves", &s.libraryAutoUpdate)) {
                Changed();
            }
            Tooltip("A library book written in by one character: its copies in your other saves take the new text when the game loads or the book opens. Off: the My library tab's Update from library button does it.");
            if (ImGui::Checkbox("Put library books on my bookshelves", &s.libraryShelves)) {
                Changed();
            }
            Tooltip("In a house you own, every library book is on its bookshelves (as many as they have room for): take one and a new copy is there the next time you come in.");

            ImGui::SeparatorText("Troubleshooting");
            if (ImGui::Checkbox("Extra logging", &s.debug)) {
                Changed();
            }
            Tooltip("More detail in ExtendedBookMenu.log, for bug reports.");
            if (ImGui::TreeNode("Testing the bookshelves")) {
                if (ImGui::Checkbox("Treat any house as mine", &s.libraryAnyHouse)) {
                    Changed();
                }
                Tooltip("Any interior counts as a house you own (the Bannered Mare, Dragonsreach...). For testing: turn it off after.");
                if (ImGui::Button("Fill the shelves here now")) {
                    SKSE::GetTaskInterface()->AddTask([] { Library::FillShelvesHere(true); });
                }
                Tooltip("Puts the library books on this house's shelves now. What it did goes to ExtendedBookMenu.log.");
                ImGui::SameLine();
                if (ImGui::Button("List the shelves here")) {
                    SKSE::GetTaskInterface()->AddTask([] { Library::ListShelvesHere(); });
                }
                Tooltip("Writes to ExtendedBookMenu.log: does this place count as yours (and why), its bookshelves, their free spots.");
                ImGui::TreePop();
            }

            ImGui::Spacing();
            if (ImGui::Button("Reset to defaults")) {
                s.ResetToDefaults();
                Changed();
            }
            ImGui::TextDisabled("Changes apply at once and are saved to ExtendedBookMenu.ini.");
        }
    }

    void Register()
    {
        if (!SKSEMenuFramework::IsInstalled()) {
            logger::info("SKSE Menu Framework not installed: no in-game settings page (the ini still works)");
            return;
        }
        SKSEMenuFramework::SetSection("Extended Book Menu");
        SKSEMenuFramework::AddSectionItem("Settings", RenderSettings);
        g_inputHook = SKSEMenuFramework::AddInputEvent(OnInput);
        logger::info("In-game settings added to SKSE Menu Framework");
    }
}
