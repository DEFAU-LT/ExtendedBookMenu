#pragma once
#include <filesystem>
#include <optional>
// stand-in for SKSE/SKSE.h (CommonLibSSE-NG v20): only what the plugin uses
#include <cstdint>
#include <format>
#include <functional>
#include <string_view>

namespace RE
{
    class GFxMovieView;
    class GFxValue;
}

namespace REX
{
    enum class ELogLevel { Trace, Debug, Info, Warning, Error, Critical };
}

namespace SKSE
{
    class Trampoline
    {
    public:
        void* allocate(std::size_t a_size);
        template <std::size_t N, class F>
        std::uintptr_t write_branch(std::uintptr_t a_src, F a_dst);
    };
    Trampoline& GetTrampoline();
    namespace log
    {
        std::optional<std::filesystem::path> log_directory();
        template <class... A> void info(std::format_string<A...>, A&&...) {}
        template <class... A> void warn(std::format_string<A...>, A&&...) {}
        template <class... A> void error(std::format_string<A...>, A&&...) {}
        template <class... A> void critical(std::format_string<A...>, A&&...) {}
    }

    class LoadInterface;
    struct InitInfo
    {
        REX::ELogLevel logLevel{};
        bool           trampoline{ false };
        std::size_t    trampolineSize{ 0 };
    };
    void Init(const LoadInterface*, InitInfo = {});

    class TaskInterface
    {
    public:
        void AddTask(std::function<void()>) const;
        void AddUITask(std::function<void()>) const;
    };
    const TaskInterface* GetTaskInterface();

    class ScaleformInterface
    {
    public:
        using RegCallback = bool(RE::GFxMovieView*, RE::GFxValue*);
        bool Register(RegCallback*, const char*) const;
    };
    const ScaleformInterface* GetScaleformInterface();

    class SerializationInterface
    {
    public:
        using EventCallback = void(SerializationInterface*);
        void          SetUniqueID(std::uint32_t) const;
        void          SetSaveCallback(EventCallback*) const;
        void          SetLoadCallback(EventCallback*) const;
        void          SetRevertCallback(EventCallback*) const;
        bool          WriteRecord(std::uint32_t, std::uint32_t, const void*, std::uint32_t) const;
        bool          GetNextRecordInfo(std::uint32_t&, std::uint32_t&, std::uint32_t&) const;
        std::uint32_t ReadRecordData(void*, std::uint32_t) const;
        bool          OpenRecord(std::uint32_t, std::uint32_t) const;
        bool          WriteRecordData(const void*, std::uint32_t) const;
        template <class T> bool WriteRecordData(const T&) const;
        template <class T> bool ReadRecordData(T&) const;
        bool          ResolveFormID(std::uint32_t, std::uint32_t&) const;
    };
    const SerializationInterface* GetSerializationInterface();

    class MessagingInterface
    {
    public:
        enum : std::uint32_t { kPostLoad, kPostPostLoad, kPreLoadGame, kPostLoadGame, kSaveGame, kDeleteGame, kInputLoaded, kNewGame, kDataLoaded };
        struct Message
        {
            const char*   sender;
            std::uint32_t type;
            std::uint32_t dataLen;
            void*         data;
        };
        using EventCallback = void(Message*);
        bool RegisterListener(EventCallback*) const;
        bool RegisterListener(const char* a_sender, EventCallback*) const;
        bool Dispatch(std::uint32_t a_messageType, void* a_data, std::uint32_t a_dataLen, const char* a_receiver) const;
    };
    const MessagingInterface* GetMessagingInterface();

    struct ModCallbackEvent
    {
        RE::BSFixedString eventName;
        RE::BSFixedString strArg;
        float             numArg;
        RE::TESForm*      sender;
    };
    RE::BSTEventSource<ModCallbackEvent>* GetModCallbackEventSource();
}

#define SKSEPluginLoad(...) extern "C" bool SKSEPlugin_Load(__VA_ARGS__)
