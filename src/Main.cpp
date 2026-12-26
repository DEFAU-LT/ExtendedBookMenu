// Extended Book Menu
// Copyright (C) 2026 DEFAU7LT
// SPDX-License-Identifier: GPL-3.0-or-later
// Source: https://github.com/DEFAU-LT/ExtendedBookMenu
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program. If not, see <https://www.gnu.org/licenses/>.

#include "Settings.h"
#include "Version.h"
#include "engine/Catalog.h"
#include "engine/Dbf.h"
#include "engine/Input.h"
#include "engine/Meta.h"
#include "engine/Overlay.h"
#include "engine/ItemCard.h"
#include "engine/SettingsMenu.h"
#include "engine/Sketch.h"
#include "engine/Library.h"

// Extended Book Menu: a menu on the open book (Dynamic Book Framework add-on): the book's title,
// description and dates, a format bar, bookmarks, pictures, a library, new books from any look,
// and the book model turned, closed and swapped. docs/Design.md.
namespace
{
    constexpr std::uint32_t kUniqueID = 'EBMN';
    constexpr std::uint32_t kMetaRecord = 'META';
    constexpr std::uint32_t kLibraryRecord = 'LIBR';

    void OnSave(SKSE::SerializationInterface* a_intfc)
    {
        engine::Meta::Save(a_intfc, kMetaRecord);
        engine::Library::Save(a_intfc, kLibraryRecord);
    }

    void OnLoad(SKSE::SerializationInterface* a_intfc)
    {
        std::uint32_t type = 0, version = 0, length = 0;
        while (a_intfc->GetNextRecordInfo(type, version, length)) {
            if (type == kMetaRecord) {
                engine::Meta::Load(a_intfc, version, length);
            } else if (type == kLibraryRecord) {
                engine::Library::Load(a_intfc, version, length);
            }
        }
    }

    void OnRevert(SKSE::SerializationInterface*)
    {
        engine::Meta::Revert();
        engine::Library::Revert();
    }

    bool g_connected{ false };

    void OnMessage(SKSE::MessagingInterface::Message* a_msg)
    {
        switch (a_msg->type) {
        case SKSE::MessagingInterface::kPostLoad:
            engine::SettingsMenu::Register();
            break;
        case SKSE::MessagingInterface::kPostPostLoad:
            g_connected = engine::Dbf::Connect();  // the framework answers from kPostLoad on
            engine::Sketch::Connect();
            break;
        case SKSE::MessagingInterface::kDataLoaded:
            // late, after the other mods' hooks (theirs: at load or kPostLoad), and still at the main
            // menu, before anything in a game asks for a description (engine/ItemCard)
            engine::ItemCard::Install();
            if (!g_connected) {
                logger::error("Not started: Dynamic Book Framework is missing");
                break;
            }
            engine::Catalog::Build();
            engine::Overlay::Install();
            engine::Input::Install();
            engine::Library::Install();
            logger::info("Started");
            break;
        case SKSE::MessagingInterface::kPostLoadGame:
            if (g_connected) {
                engine::Library::OnGameLoaded();
            }
            break;
        default:
            break;
        }
    }
}

SKSEPluginLoad(const SKSE::LoadInterface* a_skse)
{
    SKSE::InitInfo info{};
    info.logLevel = REX::ELogLevel::Info;
    info.trampoline = true;  // the item card hook (engine/ItemCard)
    info.trampolineSize = 64;
    SKSE::Init(a_skse, info);

    logger::info("Extended Book Menu {}.{}.{}, runtime {}, built {} {}", Version::MAJOR, Version::MINOR, Version::PATCH, REL::Module::get().version(), __DATE__, __TIME__);
    Settings::Get().Load();
    if (auto* serialization = SKSE::GetSerializationInterface()) {
        serialization->SetUniqueID(kUniqueID);
        serialization->SetSaveCallback(OnSave);
        serialization->SetLoadCallback(OnLoad);
        serialization->SetRevertCallback(OnRevert);
    }
    if (!SKSE::GetMessagingInterface()->RegisterListener(OnMessage)) {
        logger::critical("Failed to register messaging listener");
        return false;
    }
    return true;
}
