#include "engine/ItemCard.h"

#include "engine/Meta.h"

namespace engine::ItemCard
{
    namespace
    {
        // the field types as the game compares them: the subrecord's 4 bytes read as a number
        constexpr std::uint32_t kCNAM = 'MANC';  // "CNAM": an item card's description

        // TESDescription::GetDescription (SE 14399, AE 14552). Its first 8 bytes, the instructions the
        // hook moves (AE 1.6.1170+ / 1.7: mov rax,rsp; push rdi; push r14; push r15):
        constexpr std::array<std::uint8_t, 8> kPrologue{ 0x48, 0x8B, 0xC4, 0x57, 0x41, 0x56, 0x41, 0x57 };

        using GetDescription_t = void(RE::TESDescription*, RE::BSString&, RE::TESForm*, std::uint32_t);
        GetDescription_t* g_original = nullptr;  // the moved prologue, then on into the game's code
        std::atomic<bool> g_installed{ false };

        void Thunk(RE::TESDescription* a_this, RE::BSString& a_out, RE::TESForm* a_parent, std::uint32_t a_type)
        {
            g_original(a_this, a_out, a_parent, a_type);
            if (a_type != kCNAM || !a_parent || !a_parent->Is(RE::FormType::Book)) {
                return;
            }
            const auto info = Meta::Get(a_parent->GetFormID());
            if (!info.description.empty()) {
                a_out = info.description.c_str();
            }
        }
    }

    // Installed late (data loaded, at the main menu), after the other mods have made their hooks: a mod
    // that hooks this function after us by copying its first bytes would copy our jump and break the
    // chain (a crash when anything asks for a description: 1.1.0 with Dynamic String Distributor and
    // Wheeler). Going last, we only ever go in front of what is already there
    void Install()
    {
        static bool done = false;
        if (done) {
            return;
        }
        done = true;
        if (REL::Module::IsVR()) {
            logger::info("Item card: not on Skyrim VR (book descriptions stay in the menu)");
            return;
        }
        const REL::Relocation<std::uintptr_t> target{ RELOCATION_ID(14399, 14552) };
        const auto*                            code = reinterpret_cast<const std::uint8_t*>(target.address());
        if (code[0] != 0xE9 && !std::equal(kPrologue.begin(), kPrologue.end(), code)) {
            logger::warn("Item card: TESDescription::GetDescription starts with {:02X} {:02X} {:02X} {:02X} {:02X} {:02X} {:02X} {:02X} in this game "
                         "version, not what the hook expects: book descriptions show in the menu only",
                code[0], code[1], code[2], code[3], code[4], code[5], code[6], code[7]);
            return;
        }
        auto& trampoline = SKSE::GetTrampoline();
        if (code[0] == 0xE9) {
            // another mod hooked it first (a 5-byte jump to its own code): we go in front and call
            // theirs, which calls on into the game; the chain stays whole
            g_original = reinterpret_cast<GetDescription_t*>(trampoline.write_branch<5>(target.address(), Thunk));
            g_installed = true;
            logger::info("Item card: book descriptions from the menu show on item cards (after another mod's hook)");
            return;
        }
        // the original's way in: its first 8 bytes, then a jump to the rest
        auto* stub = static_cast<std::uint8_t*>(trampoline.allocate(kPrologue.size() + 14));
        std::memcpy(stub, kPrologue.data(), kPrologue.size());
        auto*               jump = stub + kPrologue.size();
        const std::uint64_t resume = target.address() + kPrologue.size();
        jump[0] = 0xFF;  // jmp qword ptr [rip+0]
        jump[1] = 0x25;
        std::memset(jump + 2, 0, 4);
        std::memcpy(jump + 6, &resume, sizeof(resume));
        g_original = reinterpret_cast<GetDescription_t*>(stub);
        trampoline.write_branch<5>(target.address(), Thunk);
        g_installed = true;
        logger::info("Item card: book descriptions from the menu show on item cards");
    }

    void RefreshInventory(const RE::TESBoundObject* a_changed)
    {
        auto* player = RE::PlayerCharacter::GetSingleton();
        if (player && a_changed) {
            RE::SendUIMessage::SendInventoryUpdateMessage(player, a_changed);
        }
        SKSE::GetTaskInterface()->AddUITask([] {
            auto*      ui = RE::UI::GetSingleton();
            const auto menu = ui ? ui->GetMenu<RE::InventoryMenu>() : RE::GPtr<RE::InventoryMenu>{};
            if (!menu) {
                return;  // not open: it is built fresh when it opens
            }
            menu->RefreshItemList();
            auto& data = menu->GetRuntimeData();
            auto* item = data.itemList ? data.itemList->GetSelectedItem() : nullptr;
            if (item && data.itemCard && item->data.objDesc) {
                data.itemCard->SetItem(item->data.objDesc, false);
                if (menu->uiMovie) {
                    menu->uiMovie->InvokeNoReturn("_root.Menu_mc.UpdateItemCardInfo", &data.itemCard->obj, 1);
                }
            }
            logger::info("Inventory: list and item card refreshed");
        });
    }

    std::string Description(RE::FormID a_book)
    {
        auto* book = a_book ? RE::TESForm::LookupByID<RE::TESObjectBOOK>(a_book) : nullptr;
        if (!book) {
            return {};
        }
        if (!g_installed) {
            return Meta::Get(a_book).description;
        }
        RE::BSString out;
        book->itemCardDescription.GetDescription(out, book, kCNAM);  // through the hook: ours first
        return out.c_str() ? std::string(out.c_str()) : std::string();
    }
}
