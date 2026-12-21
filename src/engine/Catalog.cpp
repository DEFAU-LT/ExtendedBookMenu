#include "engine/Catalog.h"

#include "engine/ItemCard.h"

#include "Settings.h"
#include "engine/Dbf.h"

namespace engine::Catalog
{
    namespace
    {
        std::vector<Look> g_looks;

        std::string Lower(std::string_view a_s)
        {
            std::string out(a_s);
            std::ranges::transform(out, out.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            for (auto& c : out) {
                if (c == '/') {
                    c = '\\';
                }
            }
            return out;
        }

        std::string Stem(std::string_view a_model)
        {
            auto name = a_model.substr(a_model.find_last_of("\\/") + 1);
            if (const auto dot = name.rfind('.'); dot != std::string_view::npos) {
                name = name.substr(0, dot);
            }
            return std::string(name);
        }

        bool IsNote(const RE::TESObjectBOOK* a_book) { return *reinterpret_cast<const std::uint8_t*>(&a_book->data.type) != 0; }

        std::vector<Swap> SwapsOf(const RE::TESObjectBOOK* a_book)
        {
            std::vector<Swap> out;
            for (std::uint32_t i = 0; a_book->alternateTextures && i < a_book->numAlternateTextures; ++i) {
                const auto& alt = a_book->alternateTextures[i];
                if (alt.textureSet && alt.name3D.c_str()) {
                    out.push_back({ std::string(alt.name3D.c_str()), alt.textureSet->GetFormID() });
                }
            }
            std::ranges::sort(out, [](const Swap& a, const Swap& b) { return a.name3D < b.name3D; });
            return out;
        }

        // what makes a look: the model and its swaps
        std::string Key(std::string_view a_model, const std::vector<Swap>& a_swaps)
        {
            auto key = Lower(a_model);
            for (const auto& swap : a_swaps) {
                key += std::format("|{}={:08X}", Lower(swap.name3D), swap.textureSet);
            }
            return key;
        }

        bool SameName(std::string_view a, std::string_view b)
        {
            return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) { return std::tolower(static_cast<unsigned char>(x)) == std::tolower(static_cast<unsigned char>(y)); });
        }
    }

    void Build()
    {
        g_looks.clear();
        auto* data = RE::TESDataHandler::GetSingleton();
        if (!data) {
            logger::error("Catalog: no data handler");
            return;
        }
        std::map<std::string, std::size_t> byModel;
        std::size_t                         books = 0, skipped = 0;
        for (auto* book : data->GetFormArray<RE::TESObjectBOOK>()) {
            if (!book) {
                continue;
            }
            ++books;
            const char* model = book->GetModel();
            const char* name = book->GetName();
            if (!model || !*model || !name || !*name || book->TeachesSpell() || book->TeachesSkill()) {
                ++skipped;  // no model, no name, or a spell tome / skill book (their flags would be copied)
                continue;
            }
            auto        swaps = SwapsOf(book);
            const char* readingModel = book->inventoryModel ? book->inventoryModel->GetModel() : nullptr;
            const std::string reading = readingModel ? readingModel : "";
            const bool  note = IsNote(book) || Lower(model).find("note") != std::string::npos || Lower(reading).find("note") != std::string::npos;
            const auto  key = Key(model, swaps) + (note ? "|read=" + Lower(reading) : std::string());
            if (byModel.contains(key)) {
                continue;
            }
            byModel[key] = g_looks.size();
            Look look;
            look.templateID = book->GetFormID();
            look.model = model;
            look.swaps = std::move(swaps);
            // a note: its book type says so, or its model (or the model it is read with) is a note's
            // (vanilla notes have type 0). It is shown with its reading model.
            look.note = note;
            if (note) {
                look.reading = reading;
            }
            look.name = std::format("{} ({})", Stem(model), name);
            g_looks.push_back(std::move(look));
        }
        std::ranges::stable_sort(g_looks, [](const Look& a, const Look& b) {
            if (a.note != b.note) {
                return !a.note;  // books first
            }
            return Lower(a.name) < Lower(b.name);
        });
        logger::info("Catalog: {} looks from {} books ({} skipped: no model or name, spell tomes, skill books)", g_looks.size(), books, skipped);
        if (Settings::Get().debug) {
            for (std::size_t i = 0; i < g_looks.size(); ++i) {
                logger::info("  look {}: {} [{}{}] template {:08X}{}", i, g_looks[i].name, g_looks[i].model,
                    g_looks[i].swaps.empty() ? std::string() : std::format(", {} texture swap(s)", g_looks[i].swaps.size()), g_looks[i].templateID,
                    g_looks[i].note ? " (note, read with " + (g_looks[i].reading.empty() ? std::string("its world model") : g_looks[i].reading) + ")" : std::string());
            }
        }
    }

    const std::vector<Look>& Looks() { return g_looks; }

    int IndexOfModel(std::string_view a_model)
    {
        const auto key = Lower(a_model);
        for (std::size_t i = 0; i < g_looks.size(); ++i) {
            if (Lower(g_looks[i].model) == key) {
                return static_cast<int>(i);
            }
        }
        return -1;
    }

    int IndexOfBook(const RE::TESObjectBOOK* a_book)
    {
        const char* model = a_book ? a_book->GetModel() : nullptr;
        if (!model || !*model) {
            return -1;
        }
        const char* reading = a_book->inventoryModel ? a_book->inventoryModel->GetModel() : nullptr;
        const auto  key = Key(model, SwapsOf(a_book));
        for (std::size_t i = 0; i < g_looks.size(); ++i) {
            if (Key(g_looks[i].model, g_looks[i].swaps) == key && (!g_looks[i].note || Lower(g_looks[i].reading) == Lower(reading ? reading : ""))) {
                return static_cast<int>(i);
            }
        }
        return IndexOfModel(model);  // a book of its own (a spell tome...): the look with its model
    }

    const std::string& ShownModel(int a_look)
    {
        static const std::string none;
        if (a_look < 0 || a_look >= static_cast<int>(g_looks.size())) {
            return none;
        }
        const auto& look = g_looks[a_look];
        return look.note && !look.reading.empty() ? look.reading : look.model;
    }

    RE::BGSTextureSet* SwapFor(int a_look, std::string_view a_shape)
    {
        if (a_look < 0 || a_look >= static_cast<int>(g_looks.size())) {
            return nullptr;
        }
        for (const auto& swap : g_looks[a_look].swaps) {
            if (SameName(swap.name3D, a_shape)) {
                return RE::TESForm::LookupByID<RE::BGSTextureSet>(swap.textureSet);
            }
        }
        return nullptr;
    }

    int ApplySwaps(int a_look, RE::NiAVObject* a_root)
    {
        if (a_look < 0 || a_look >= static_cast<int>(g_looks.size()) || g_looks[a_look].swaps.empty() || !a_root ||
            (g_looks[a_look].note && !g_looks[a_look].reading.empty())) {
            return 0;
        }
        int done = 0;
        std::function<void(RE::NiAVObject*)> walk = [&](RE::NiAVObject* a_part) {
            if (!a_part) {
                return;
            }
            if (auto* geo = a_part->AsGeometry(); geo && a_part->name.c_str()) {
                auto* set = SwapFor(a_look, a_part->name.c_str());
                auto* shader = set ? geo->GetGeometryRuntimeData().shaderProperty.get() : nullptr;
                auto* base = shader ? shader->GetBaseMaterial() : nullptr;
                if (base && base->GetType() == RE::BSShaderMaterial::Type::kLighting) {
                    // a material of its own wearing the swapped textures (as the game does for a swap)
                    auto* lighting = static_cast<RE::BSLightingShaderMaterialBase*>(base);
                    if (auto* fresh = static_cast<RE::BSLightingShaderMaterialBase*>(lighting->Create())) {
                        fresh->CopyMembers(lighting);
                        fresh->ClearTextures();
                        fresh->OnLoadTextureSet(0, set);
                        shader->SetMaterial(fresh, true);
                        shader->SetupGeometry(geo);
                        shader->FinishSetupGeometry(geo);
                        fresh->~BSLightingShaderMaterialBase();
                        RE::free(fresh);
                        ++done;
                    }
                }
            }
            if (auto* node = a_part->AsNode()) {
                for (auto& child : node->GetChildren()) {
                    walk(child.get());
                }
            }
        };
        walk(a_root);
        return done;
    }

    RE::FormID Create(int a_look, const std::string& a_title)
    {
        auto* api = Dbf::Api();
        if (!api || a_look < 0 || a_look >= static_cast<int>(g_looks.size())) {
            logger::warn("Create book: look {} not in the catalog ({} looks)", a_look, g_looks.size());
            return 0;
        }
        const auto& look = g_looks[a_look];
        const auto  title = a_title.empty() ? std::string("Untitled journal") : a_title;
        const auto  id = api->CreateBook(look.templateID, title.c_str());
        auto*       book = id ? RE::TESForm::LookupByID<RE::TESObjectBOOK>(id) : nullptr;
        auto*       player = RE::PlayerCharacter::GetSingleton();
        if (!book || !player) {
            logger::error("Create book: the framework made no book from template {:08X} ('{}')", look.templateID, title);
            return 0;
        }
        player->AddObjectToContainer(book, nullptr, 1, nullptr);
        RE::SendHUDMessage::ShowInventoryChangeMessage(book, 1, true, true);  // "... added", as picking it up
        ItemCard::RefreshInventory(book);                                   // the inventory under the book lists it
        logger::info("Create book: '{}' ({:08X}) looks like {}, added to the player", title, id, look.name);
        return id;
    }
}
