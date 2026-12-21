#include "engine/Meta.h"

#include "Settings.h"

namespace engine::Meta
{
    namespace
    {
        std::mutex                     g_lock;
        std::map<RE::FormID, Info>     g_books;
        constexpr std::uint32_t        kVersion = 1;
        constexpr std::size_t          kMaxText = 4096;

        bool WriteString(SKSE::SerializationInterface* a_intfc, const std::string& a_s)
        {
            const auto size = static_cast<std::uint32_t>(std::min(a_s.size(), kMaxText));
            return a_intfc->WriteRecordData(size) && (size == 0 || a_intfc->WriteRecordData(a_s.data(), size));
        }

        bool ReadString(SKSE::SerializationInterface* a_intfc, std::string& a_s)
        {
            std::uint32_t size = 0;
            if (!a_intfc->ReadRecordData(size) || size > kMaxText) {
                return false;
            }
            a_s.resize(size);
            return size == 0 || a_intfc->ReadRecordData(a_s.data(), size) == size;
        }

    }

    Info Get(RE::FormID a_book)
    {
        std::scoped_lock lock(g_lock);
        const auto       it = g_books.find(a_book);
        return it != g_books.end() ? it->second : Info{};
    }

    void SetDescription(RE::FormID a_book, std::string a_text)
    {
        if (a_text.size() > kMaxText) {
            a_text.resize(kMaxText);
        }
        std::scoped_lock lock(g_lock);
        g_books[a_book].description = std::move(a_text);
        logger::info("Book {:08X}: description set ({} bytes)", a_book, g_books[a_book].description.size());
    }

    void Touch(RE::FormID a_book)
    {
        if (!a_book) {
            return;
        }
        auto when = NowText();
        auto where = WhereText();
        std::scoped_lock lock(g_lock);
        auto& info = g_books[a_book];
        info.written = std::move(when);
        info.where = std::move(where);
        if (Settings::Get().debug) {
            logger::info("Book {:08X}: last written {} in {}", a_book, info.written, info.where.empty() ? "(no location)" : info.where);
        }
    }

    std::string NowText()
    {
        const auto* calendar = RE::Calendar::GetSingleton();
        if (!calendar) {
            return {};
        }
        const float hours = calendar->GetHour();
        int         h = static_cast<int>(hours);
        const int   m = std::clamp(static_cast<int>((hours - static_cast<float>(h)) * 60.0f), 0, 59);
        const bool  pm = h >= 12;
        h %= 12;
        if (h == 0) {
            h = 12;
        }
        return std::format("{}:{:02} {}, {} {} {}", h, m, pm ? "PM" : "AM", calendar->GetDayName(), static_cast<int>(calendar->GetDay()),
            calendar->GetMonthName());
    }

    std::string WhereText()
    {
        auto* player = RE::PlayerCharacter::GetSingleton();
        if (!player) {
            return {};
        }
        if (auto* location = player->GetCurrentLocation(); location && location->GetName() && *location->GetName()) {
            return location->GetName();
        }
        if (auto* cell = player->GetParentCell(); cell && cell->GetName() && *cell->GetName()) {
            return cell->GetName();
        }
        return {};
    }

    void Save(SKSE::SerializationInterface* a_intfc, std::uint32_t a_type)
    {
        std::scoped_lock lock(g_lock);
        if (!a_intfc->OpenRecord(a_type, kVersion)) {
            logger::error("Save: could not open our record");
            return;
        }
        a_intfc->WriteRecordData(static_cast<std::uint32_t>(g_books.size()));
        for (const auto& [id, info] : g_books) {
            a_intfc->WriteRecordData(id);
            WriteString(a_intfc, info.description);
            WriteString(a_intfc, info.written);
            WriteString(a_intfc, info.where);
        }
        if (Settings::Get().debug) {
            logger::info("Save: {} books' descriptions and dates", g_books.size());
        }
    }

    void Load(SKSE::SerializationInterface* a_intfc, std::uint32_t a_version, std::uint32_t)
    {
        std::scoped_lock lock(g_lock);
        g_books.clear();
        if (a_version != kVersion) {
            logger::warn("Load: record version {} unknown", a_version);
            return;
        }
        std::uint32_t count = 0;
        a_intfc->ReadRecordData(count);
        for (std::uint32_t i = 0; i < count; ++i) {
            RE::FormID old = 0, id = 0;
            Info       info;
            if (!a_intfc->ReadRecordData(old) || !ReadString(a_intfc, info.description) || !ReadString(a_intfc, info.written) ||
                !ReadString(a_intfc, info.where)) {
                logger::error("Load: record cut short after {} of {} books", i, count);
                break;
            }
            if (!a_intfc->ResolveFormID(old, id)) {
                continue;  // its plugin is gone
            }
            g_books[id] = std::move(info);
        }
        logger::info("Load: {} books' descriptions and dates", g_books.size());
    }

    void Revert()
    {
        std::scoped_lock lock(g_lock);
        g_books.clear();
    }
}
