#include "engine/Input.h"

#include "Settings.h"
#include "engine/Book3D.h"
#include "engine/Dbf.h"
#include "engine/Overlay.h"

namespace engine::Input
{
    namespace
    {
        constexpr std::uint32_t kRightButton = 1;
        constexpr std::uint32_t kResetKey = 0x13;  // R: the book turned back

        void Task(std::function<void()> a_fn) { SKSE::GetTaskInterface()->AddUITask(std::move(a_fn)); }

        bool EditKey(std::uint32_t a_code)
        {
            switch (a_code) {
            case 0x0E:  // Backspace
            case 0xD3:  // Delete
            case 0x1C:  // Enter
            case 0x9C:  // numpad Enter
            case 0x01:  // Esc
            case 0x0F:  // Tab (next field)
            case 0xCB:  // Left
            case 0xCD:  // Right
            case 0xC7:  // Home
            case 0xCF:  // End
                return true;
            default:
                return false;
            }
        }

        class Sink final : public RE::BSTEventSink<RE::InputEvent*>
        {
        public:
            RE::BSEventNotifyControl ProcessEvent(RE::InputEvent* const* a_event, RE::BSTEventSource<RE::InputEvent*>*) override
            {
                if (!a_event || !Dbf::OpenBook()) {
                    if (Book3D::Rotating()) {
                        Book3D::EndRotate();
                    }
                    return RE::BSEventNotifyControl::kContinue;
                }
                const bool debug = Settings::Get().debug;
                for (auto* event = *a_event; event; event = event->next) {
                    if (const auto* move = event->AsMouseMoveEvent()) {
                        if (Book3D::Rotating()) {
                            Book3D::RotateBy(static_cast<float>(move->mouseInputX), static_cast<float>(move->mouseInputY));
                        }
                        continue;
                    }
                    if (const auto* ch = event->AsCharEvent()) {
                        if (Overlay::FieldFocused()) {
                            const std::uint32_t c = ch->keyCode;
                            if (c >= 0x20 && c != 0x7F) {
                                Task([c] { Overlay::SendKey(0, c); });
                            }
                        }
                        continue;
                    }
                    const auto* button = event->AsButtonEvent();
                    if (!button) {
                        continue;
                    }
                    const auto code = button->GetIDCode();
                    if (event->GetDevice() == RE::INPUT_DEVICE::kMouse) {
                        if (code == kRightButton && button->IsUp()) {
                            Book3D::EndRotate();
                        }
                        continue;
                    }
                    if (event->GetDevice() != RE::INPUT_DEVICE::kKeyboard || !button->IsDown()) {
                        continue;
                    }
                    const auto& settings = Settings::Get();
                    if (Overlay::FieldFocused()) {
                        if (EditKey(code)) {
                            Task([code] { Overlay::SendKey(code, 0); });
                        }
                        continue;
                    }
                    if (Overlay::LooksMode()) {
                        // the swf hears the looks keys as Left / Right (whatever keys they are set to)
                        const std::uint32_t sent = code == settings.prevLookKey || code == 0xCB ? 0xCBu :
                                                   code == settings.nextLookKey || code == 0xCD ? 0xCDu :
                                                   code == 0x1C || code == 0x9C || code == 0x01 ? code :
                                                                                                  0u;
                        if (sent) {
                            Task([sent] { Overlay::SendKey(sent, 0); });
                        } else if (code == kResetKey) {
                            Task([] { Book3D::ResetRotation(); });  // R turns the model back here too
                        }
                        continue;
                    }
                    if (Dbf::IsWriting()) {
                        continue;  // letters are the book's
                    }
                    if (code == settings.toggleKey) {
                        if (debug) {
                            logger::info("Input: toggle key");
                        }
                        Task([] { Overlay::Toggle(); });
                    } else if (code == settings.closeKey) {
                        if (debug) {
                            logger::info("Input: close key");
                        }
                        Task([] { Book3D::ToggleClosed(); });
                    } else if (code == settings.seeThroughKey) {
                        Task([] { Book3D::ToggleSeeThrough(); });
                    } else if (code == kResetKey) {
                        auto*      keyboard = RE::BSInputDeviceManager::GetSingleton()->GetKeyboard();
                        const bool ctrl = keyboard && (keyboard->IsPressed(0x1D) || keyboard->IsPressed(0x9D));
                        if (ctrl) {
                            Task([] { Book3D::ResetPlace(); });  // Ctrl+R: back to the default place
                        } else {
                            Task([] { Book3D::ResetRotation(); });
                        }
                    }
                }
                return RE::BSEventNotifyControl::kContinue;
            }
        };

        Sink g_sink;
    }

    void Install()
    {
        if (auto* input = RE::BSInputDeviceManager::GetSingleton()) {
            input->AddEventSink<RE::InputEvent*>(&g_sink);
            const auto& s = Settings::Get();
            logger::info("Input: keys toggle {} close {} looks {}/{} see-through {} reset turn R", KeyName(s.toggleKey), KeyName(s.closeKey),
                KeyName(s.prevLookKey), KeyName(s.nextLookKey), KeyName(s.seeThroughKey));
        } else {
            logger::error("Input: no input manager");
        }
    }

    std::string KeyName(std::uint32_t a_code)
    {
        switch (a_code) {
        case 0x01: return "Esc";
        case 0x0E: return "Backspace";
        case 0x0F: return "Tab";
        case 0x1C: return "Enter";
        case 0x39: return "Space";
        default: break;
        }
        // the US keyboard's letters and digits by scan code
        static constexpr const char* kRow1 = "1234567890";       // 0x02-0x0B
        static constexpr const char* kRow2 = "QWERTYUIOP";       // 0x10-0x19
        static constexpr const char* kRow3 = "ASDFGHJKL";        // 0x1E-0x26
        static constexpr const char* kRow4 = "ZXCVBNM";          // 0x2C-0x32
        if (a_code >= 0x02 && a_code <= 0x0B) {
            return std::string(1, kRow1[a_code - 0x02]);
        }
        if (a_code >= 0x10 && a_code <= 0x19) {
            return std::string(1, kRow2[a_code - 0x10]);
        }
        if (a_code >= 0x1E && a_code <= 0x26) {
            return std::string(1, kRow3[a_code - 0x1E]);
        }
        if (a_code >= 0x2C && a_code <= 0x32) {
            return std::string(1, kRow4[a_code - 0x2C]);
        }
        if (a_code >= 0x3B && a_code <= 0x44) {
            return std::format("F{}", a_code - 0x3A);
        }
        return std::format("Key {}", a_code);
    }
}
