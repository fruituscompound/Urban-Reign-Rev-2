#include "decomp/decomp_overrides.h"
#include "urban/function_hooks.h"
#include "urban/log.h"

#include <cstdlib>
#include <cstring>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>
#include <cstdio>
#include "runtime/ee_scheduler.h"
    inline uint32_t bitsOfDbg(float f) { uint32_t b; std::memcpy(&b, &f, 4); return b; }

namespace decomp
{
    void installHudLayoutHooks();
    struct Override
    {
        uint32_t address;
        const char *name;
        GuestFn fn;
        const char *envSwitch; // per-override off switch, e.g. "URBAN_DECOMP_GET_CHAR_RECORD"
        GuestFn vanilla = nullptr; // bit-exact vanilla form for the verifier (nullptr = fn)
        bool checkMemory = false;  // compare the whole EE RAM + registers, not only v0
    };

    // Each module declares its overrides here.
    void characterRecordOverrides(std::vector<Override> &out);
    void cameraOverrides(std::vector<Override> &out);
    void hudOverrides(std::vector<Override> &out);

    namespace
    {
        std::unordered_map<uint32_t, GuestFn> g_originals;
        std::unordered_map<uint32_t, std::string> g_names;
        std::unordered_map<uint32_t, GuestFn> g_overrideFns;
        std::unordered_map<uint32_t, bool> g_checkMemory;
        bool g_verify = false;
        uint64_t g_verifyCalls = 0, g_verifyMismatches = 0, g_asyncOnly = 0;
        std::unordered_map<uint32_t, uint64_t> g_callsPerFn;
        std::unordered_map<uint32_t, uint64_t> g_mismatchPerFn;
        std::unordered_map<uint32_t, uint64_t> g_interruptedOriginal;
        std::unordered_map<uint32_t, uint64_t> g_interruptedOverride;
        void logPerFunction(uint32_t address)
        {
            const uint64_t n = g_callsPerFn[address];
            if (n % 500 == 0)
                URBAN_INFO(Hook, "[decomp-verify] " << g_names[address] << " calls=" << n << " mismatches=" << g_mismatchPerFn[address]
                                                    << " interrupted-original-skipped=" << g_interruptedOriginal[address]
                                                    << " interrupted-override=" << g_interruptedOverride[address]);
        }

        bool envOff(const char *name)
        {
            const char *v = name ? std::getenv(name) : nullptr;
            return v && std::string_view(v) == "0";
        }

        bool disabledByList(const char *name)
        {
            const char *v = std::getenv("URBAN_DECOMP_DISABLE");
            if (!v)
                return false;
            std::string_view list(v);
            while (!list.empty())
            {
                const size_t comma = list.find(',');
                const std::string_view tok = list.substr(0, comma);
                if (tok == name)
                    return true;
                if (comma == std::string_view::npos)
                    break;
                list.remove_prefix(comma + 1);
            }
            return false;
        }

        // Verification wrapper: runs the override on the real state, then the recompiled original on a copy of the
        // registers and compares v0/v1 and the argument registers. Only valid for leaf functions without side
        // effects on memory other than through the returned value (getters); use it on those only.
        void note(uint32_t address, bool mismatch, const std::string &detail)
        {
            ++g_verifyCalls;
            ++g_callsPerFn[address];
            if (mismatch)
            {
                ++g_mismatchPerFn[address];
                ++g_verifyMismatches;
                if (g_verifyMismatches <= 20)
                    URBAN_ERROR(Hook, "[decomp-verify] MISMATCH " << g_names[address] << " " << detail);
            }
            if (g_verifyCalls % 500 == 0)
                URBAN_INFO(Hook, "[decomp-verify] calls=" << g_verifyCalls << " mismatches=" << g_verifyMismatches
                                                          << " (async pad-only diffs ignored=" << g_asyncOnly << ")");
        }

        // Verification wrapper. Leaf getters: compare v0. Functions with side effects (checkMemory): snapshot the
        // EE RAM, run the override, keep RAM + registers, restore, run the recompiled original on the saved state,
        // compare the whole RAM and the registers, then put the override's result back.
        void verifyTrampoline(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
        {
            const uint32_t address = ctx->pc;
            const auto it = g_originals.find(address);
            R5900Context before = *ctx;
            const bool mem = g_checkMemory[address];
            if (mem)
            {
                // Local buffers: the override may call another verified function (nested verification).
                std::vector<uint8_t> ramBefore, ramOverride;
                ramBefore.assign(rdram, rdram + PS2_RAM_SIZE);
                EeScheduler &sched = runtime->eeScheduler();
                const bool unwindBefore = sched.unwinding() || sched.transferPending();
                g_overrideFns[address](rdram, ctx, runtime);
                const bool unwindAfterOverride = sched.unwinding() || sched.transferPending();
                R5900Context afterOverride = *ctx;
                ramOverride.assign(rdram, rdram + PS2_RAM_SIZE);
                if (unwindAfterOverride && !unwindBefore)
                {
                    // The override itself was interrupted by the scheduler (time slice / event) inside a sub-call.
                    // Its partial state is what the guest must keep so the scheduler can resume it: do not run the
                    // original and do not compare.
                    ++g_interruptedOverride[address];
                    if (g_callsPerFn[address] == 0)
                        URBAN_INFO(Hook, "[decomp-verify] first call of " << g_names[address] << " (memory check)");
                    ++g_callsPerFn[address];
                    return;
                }
                if (it != g_originals.end() && it->second)
                {
                    std::memcpy(rdram, ramBefore.data(), PS2_RAM_SIZE);
                    R5900Context copy = before;
                    it->second(rdram, &copy, runtime);
                    const bool unwindAfterOriginal = sched.unwinding() || sched.transferPending();
                    if (g_callsPerFn[address] == 0)
                        URBAN_INFO(Hook, "[decomp-verify] first call of " << g_names[address] << " (memory check)");
                    if (unwindAfterOriginal && !unwindBefore)
                    {
                        // Running the function a second time charges the EE scheduler again, so the comparison run of
                        // the recompiled original can hit a checkpoint (time slice, deadline, pending event) and stop
                        // in the middle of a sub-call (pc left at the callee, e.g. 0x130710 / 0x12E310). That is an
                        // artefact of the verifier, not a difference: skip the comparison and drop the unwind request
                        // raised by the comparison run, since the override completed.
                        ++g_interruptedOriginal[address];
                        ++g_callsPerFn[address];
                        sched.clearUnwindForVerification();
                        std::memcpy(rdram, ramOverride.data(), PS2_RAM_SIZE);
                        *ctx = afterOverride;
                        logPerFunction(address);
                        return;
                    }
                    std::string detail;
                    bool mismatch = false;
                    size_t diffs = 0, first = 0, asyncDiffs = 0;
                    std::string ranges;
                    size_t rangeCount = 0;
                    for (size_t i = 0; i < PS2_RAM_SIZE; ++i)
                        if (rdram[i] != ramOverride[i])
                        {
                            // Pad DMA areas (0x35A480..., ports x slots of 0x100 bytes) are written by the IOP thread
                            // while the function runs, so they can differ between the two runs without the function
                            // being different.
                            if (i >= 0x35A480u && i < 0x35AC80u)
                            {
                                ++asyncDiffs;
                                continue;
                            }
                            // 0x699C3C / 0x69FAFC: single bytes updated asynchronously (IOP / kernel side) while the
                            // two runs execute one after the other; they move by +-1 between runs.
                            if (i == 0x699C3Cu || i == 0x69FAFCu)
                            {
                                ++asyncDiffs;
                                continue;
                            }
                            if (!diffs)
                                first = i;
                            ++diffs;
                            if (i == 0 || rdram[i - 1] == ramOverride[i - 1])
                            {
                                if (rangeCount < 12)
                                {
                                    char rb[32];
                                    std::snprintf(rb, sizeof rb, " %zx", i);
                                    ranges += rb;
                                }
                                ++rangeCount;
                            }
                        }
                    if (diffs)
                    {
                        mismatch = true;
                        char buf[160];
                        std::snprintf(buf, sizeof buf, "ram diffs=%zu first=0x%zx override=%02x original=%02x",
                                      diffs, first, ramOverride[first], rdram[first]);
                        detail += buf;
                        detail += " ranges:" + ranges;
                        char pb[96];
                        std::snprintf(pb, sizeof pb, " pc override=%x original=%x ra-in=%x",
                                      afterOverride.pc, copy.pc, getRegU32(&before, 31));
                        detail += pb;
                    }
                    if (asyncDiffs && diffs == 0)
                        ++g_asyncOnly;
                    auto regDiff = [&](const char *name, const void *a, const void *b, size_t n) {
                        if (std::memcmp(a, b, n) != 0)
                        {
                            mismatch = true;
                            detail += std::string(" ") + name;
                        }
                    };
                    for (int r = 1; r < 32; ++r)
                    {
                        char nm[8];
                        std::snprintf(nm, sizeof nm, "r%d", r);
                        regDiff(nm, &afterOverride.r[r], &copy.r[r], 16);
                    }
                    regDiff("f", afterOverride.f, copy.f, sizeof afterOverride.f);
                    regDiff("pc", &afterOverride.pc, &copy.pc, 4);
                    regDiff("vf", afterOverride.vu0_vf, copy.vu0_vf, sizeof afterOverride.vu0_vf);
                    regDiff("q", &afterOverride.vu0_q, &copy.vu0_q, 4);
                    regDiff("acc", &afterOverride.vu0_acc, &copy.vu0_acc, 16);
                    note(address, mismatch, detail);
                    std::memcpy(rdram, ramOverride.data(), PS2_RAM_SIZE);
                    *ctx = afterOverride;
                    logPerFunction(address);
                }
                return;
            }
            g_overrideFns[address](rdram, ctx, runtime);
            const uint32_t newV0 = getRegU32(ctx, 2);
            if (it != g_originals.end() && it->second)
            {
                R5900Context copy = before;
                it->second(rdram, &copy, runtime);
                const uint32_t oldV0 = getRegU32(&copy, 2);
                if (g_callsPerFn[address] == 0)
                    URBAN_INFO(Hook, "[decomp-verify] first call of " << g_names[address] << " a0=0x" << std::hex
                                                                     << getRegU32(&before, 4) << " v0=0x" << newV0 << std::dec);
                char buf[96];
                std::snprintf(buf, sizeof buf, "override v0=0x%x original v0=0x%x", newV0, oldV0);
                note(address, oldV0 != newV0, buf);
            }
        }
    }

    // Calls a guest function the way a generated jal does: through dispatchGuestBranch, which charges the EE
    // scheduler checkpoint and checks that the callee returned to the return address. It returns false when the
    // scheduler wants the EE thread to unwind (time slice, event) or when the callee stopped elsewhere (for example
    // a function that falls through into the next one). The generated caller then returns too, and the scheduler
    // resumes the guest at ctx->pc, possibly in the middle of the original function (generated functions resume
    // through their entry switch). An override that gets false must return at once without its epilogue.
    bool callGuest(uint32_t address, uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        if (!runtime->hasFunction(address))
            return true;
        return runtime->dispatchGuestBranch(rdram, ctx, address, 0u, getRegU32(ctx, 31),
                                            PS2Runtime::GuestBranchKind::DirectCall, "decomp jal");
    }

    bool callGuestFrom(uint32_t address, uint32_t returnAddress, uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        const int64_t ra = static_cast<int64_t>(static_cast<int32_t>(returnAddress)); // jal: ra = return address
        std::memcpy(&ctx->r[31], &ra, sizeof ra);
        const bool ok = callGuest(address, rdram, ctx, runtime);
        if (ok)
            ctx->pc = returnAddress;
        return ok;
    }

    void installOverrides(PS2Runtime &runtime)
    {
        decomp::installHudLayoutHooks();
        const char *all = std::getenv("URBAN_DECOMP");
        if (all && std::string_view(all) == "0")
        {
            URBAN_INFO(Hook, "[decomp] URBAN_DECOMP=0: all decomp overrides off");
            return;
        }
        const char *verify = std::getenv("URBAN_DECOMP_VERIFY");
        g_verify = verify && std::string_view(verify) == "1";

        std::vector<Override> overrides;
        characterRecordOverrides(overrides);
        {
            const size_t first = overrides.size();
            cameraOverrides(overrides);
            hudOverrides(overrides);
            for (size_t i = first; i < overrides.size(); ++i)
                overrides[i].checkMemory = true;
        }

        int installed = 0;
        auto &hooks = urban::FunctionHooks::instance();
        for (const Override &o : overrides)
        {
            if (envOff(o.envSwitch) || disabledByList(o.name))
            {
                URBAN_INFO(Hook, "[decomp] " << o.name << " disabled");
                continue;
            }
            if (!runtime.hasFunction(o.address))
            {
                URBAN_ERROR(Hook, "[decomp] " << o.name << ": no recompiled function at the address");
                continue;
            }
            GuestFn original = runtime.lookupFunction(o.address);
            GuestFn target = o.fn;
            if (g_verify)
            {
                g_originals[o.address] = original;
                g_names[o.address] = o.name;
                g_overrideFns[o.address] = o.vanilla ? o.vanilla : o.fn;
                g_checkMemory[o.address] = o.checkMemory;
                target = &verifyTrampoline;
            }
            if (hooks.replace(o.address, o.name, target, urban::ReplacementStatus::Native,
                              g_verify ? "decomp override (verify vs recompiled)" : "decomp override"))
                ++installed;
        }
        URBAN_INFO(Hook, "[decomp] installed " << installed << " override(s)" << (g_verify ? " with verification" : ""));
    }
}
