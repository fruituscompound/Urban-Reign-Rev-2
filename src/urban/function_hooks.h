#pragma once

#include "ps2_runtime.h"

#include <cstdint>
#include <functional>
#include <string>

namespace urban
{
    using GuestFunction = PS2Runtime::RecompiledFunction;
    using EntryObserver = std::function<void(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)>;

    enum class ReplacementStatus
    {
        Recompiled,
        Observed,
        Native,
        Hle,
        TemporaryStub,
    };

    struct FunctionBinding
    {
        uint32_t address = 0;
        std::string name;
        ReplacementStatus status = ReplacementStatus::Recompiled;
        std::string reason;
    };

    class FunctionHooks
    {
    public:
        static FunctionHooks &instance();

        void attach(PS2Runtime &runtime);
        PS2Runtime *runtime() const { return m_runtime; }
        bool observeEntry(uint32_t address, std::string name, EntryObserver observer);
        bool replace(uint32_t address, std::string name, GuestFunction implementation, ReplacementStatus status, std::string reason);
        GuestFunction original(uint32_t address) const;
        // Direct slot access for Mod SDK v5 unified per-PC trampoline (preserves any existing port hooks).
        GuestFunction currentSlot(uint32_t address) const;
        bool setSlot(uint32_t address, GuestFunction implementation);
        void logBindings() const;

    private:
        FunctionHooks() = default;
        static void observedTrampoline(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime);

        PS2Runtime *m_runtime = nullptr;
    };
}
