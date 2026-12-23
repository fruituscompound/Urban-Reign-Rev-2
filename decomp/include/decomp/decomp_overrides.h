// Hybrid decomp overrides for the Urban Reign PC port.
//
// A decomp override is a clean C++ reimplementation of one recompiled PS2 function (sub_XXXXXXXX). It has the
// same signature as the generated code, so it plugs into the port's existing hook table:
//
//   urban::FunctionHooks::instance().replace(0xXXXXXXXX, "name", &fn, urban::ReplacementStatus::Native, "reason")
//
// Every jal/jalr (31,594 + 839 sites) and every tail j (1,979 sites; direct_tail_calls = false in recomp/urban.toml)
// goes through g_ps2RecompiledFunctionTable[(pc - 0x100008) >> 2], so replacing the slot catches all callers.
#pragma once

#include "ps2_runtime.h"
#include "ps2_runtime_macros.h"

#include <cstdint>
#include <cstring>

namespace decomp
{
    using GuestFn = PS2Runtime::RecompiledFunction; // void (uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)

    // Guest memory helpers: mask exactly like the generated code (READ32/WRITE32 use PS2_RAM_MASK).
    inline uint32_t guestRead8(const uint8_t *rdram, uint32_t addr) { return rdram[addr & PS2_RAM_MASK]; }
    inline uint32_t guestRead16(const uint8_t *rdram, uint32_t addr)
    {
        uint16_t v;
        std::memcpy(&v, rdram + (addr & PS2_RAM_MASK), sizeof v);
        return v;
    }
    inline uint32_t guestRead32(const uint8_t *rdram, uint32_t addr)
    {
        uint32_t v;
        std::memcpy(&v, rdram + (addr & PS2_RAM_MASK), sizeof v);
        return v;
    }
    inline uint64_t guestRead64(const uint8_t *rdram, uint32_t addr)
    {
        uint64_t v;
        std::memcpy(&v, rdram + (addr & PS2_RAM_MASK), sizeof v);
        return v;
    }
    inline float guestReadF32(const uint8_t *rdram, uint32_t addr)
    {
        float v;
        std::memcpy(&v, rdram + (addr & PS2_RAM_MASK), sizeof v);
        return v;
    }
    inline void guestWrite8(uint8_t *rdram, uint32_t addr, uint8_t v) { rdram[addr & PS2_RAM_MASK] = v; }
    inline void guestWrite32(uint8_t *rdram, uint32_t addr, uint32_t v)
    {
        std::memcpy(rdram + (addr & PS2_RAM_MASK), &v, sizeof v);
    }
    inline void guestWrite64(uint8_t *rdram, uint32_t addr, uint64_t v)
    {
        std::memcpy(rdram + (addr & PS2_RAM_MASK), &v, sizeof v);
    }
    inline void guestWriteF32(uint8_t *rdram, uint32_t addr, float v)
    {
        std::memcpy(rdram + (addr & PS2_RAM_MASK), &v, sizeof v);
    }
    inline void guestWrite128Zero(uint8_t *rdram, uint32_t addr)
    {
        std::memset(rdram + (addr & PS2_RAM_MASK), 0, 16);
    }

    // Argument / return helpers (o32 ABI: a0-a3 = r4-r7, v0 = r2, ra = r31).
    inline uint32_t arg(const R5900Context *ctx, int i) { return getRegU32(ctx, 4 + i); }
    inline void ret(R5900Context *ctx, uint32_t v) { setReturnU32(ctx, v); }
    // A leaf override returns like jr $ra: pc = ra.
    inline void returnToCaller(R5900Context *ctx) { ctx->pc = getRegU32(ctx, 31); }

    // Calls another guest function from an override (the recompiled one, or whatever replaced it).
    bool callGuest(uint32_t address, uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime);
    // Same, like jal: sets ra to the return address of the original call site first.
    bool callGuestFrom(uint32_t address, uint32_t returnAddress, uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime);

    // Installs every enabled decomp override. Call after urban::FunctionHooks::instance().attach(runtime).
    // URBAN_DECOMP=0 disables all of them (the recompiled code stays); URBAN_DECOMP_DISABLE=name,name disables some;
    // URBAN_DECOMP_VERIFY=1 runs the recompiled original next to the override on every call and logs mismatches.
    void installOverrides(PS2Runtime &runtime);
    void installHudLayoutHooks();

    // Display options shared by the camera and HUD overrides (set by urban::aspect from config.ini / env).
    struct DisplayOptions
    {
        float aspect = 16.0f / 9.0f; // picture aspect the port presents (4:3, 16:9, 21:9 = 7:3, ...)
        bool aspectForced = false;   // true when the port forces the aspect (AspectRatio != auto)
        float fovScale = 1.0f;       // > 1 = wider field of view, < 1 = narrower
        bool hudSafeZone = true;     // ultrawide: HUD sprites keep their proportions (false = stretched)
        int hudMode = 0;             // ultrawide HUD: 0 = corners, 1 = safezone (centred 16:9 area), 2 = stretch
        float hudScale = 1.0f;       // HUD size (HudScale / URBAN_HUD_SCALE, 0.5 .. 1.25)
    };
    DisplayOptions &displayOptions();
    // Horizontal factor the game applies to its 4:3 projection for a picture aspect: (4/3) / aspect
    // (16:9 -> 0.75, 21:9 -> 4/7).
    float horizontalFactorForAspect(float aspect);
}
