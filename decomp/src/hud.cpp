// 2D / HUD widescreen helpers of SLUS_212.09, rewritten in clean C++.
//
// The game's own 16:9 mode squeezes 2D elements marked with flag 0x40 horizontally by 0.75 (and, with flag 0x80,
// moves their x towards the centre: x' = (x - 320) * 0.75 + 320). The sprite drawers sub_0010D6C0 and sub_0010DBC8
// do it with the vector at 0x34BAA0 = (2048.0, 0, 0.75, 0): centre 2048 (GS 12.4), factor 0.75.
// The helpers below are the same transform for callers that build quads by hand:
//   sub_0012AE70  f32 ScaleWideX(f32 w)                       : w * 0.75 in 16:9 (no direct callers found)
//   sub_0012AE98  void *AdjustWideQuad(flags, out, pos, size) : size.x *= 0.75 and recenter (called by sub_0012AFC0)
//
// Ultrawide: the picture is presented at aspect A, so the 16:9 factor 0.75 becomes (4/3)/A. For the HUD safe zone
// (16:9 layout centred, no stretching) the same factor is applied to the 2D elements that the game squeezes in 16:9;
// elements without flag 0x40 (full-screen fades, backgrounds) keep filling the whole frame.
#include "decomp/decomp_overrides.h"
#include "urban/function_hooks.h"
#include "runtime/ee_scheduler.h"

#include <cmath>
#include <vector>
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <string_view>

namespace
{
    constexpr uint32_t kSettingsPtr = 0x0034D394u;
    constexpr uint32_t kSpriteWideVector = 0x0034BAA0u; // (2048.0, 0, 0.75, 0)

    inline uint32_t bitsOf(float f)
    {
        uint32_t b;
        std::memcpy(&b, &f, sizeof b);
        return b;
    }
    // Scalar GPR writes keep the upper 64 bits, like the generated SET_GPR_U32 / SET_GPR_S32.
    inline void setR(R5900Context *ctx, int r, uint64_t v) { const int64_t x = static_cast<int64_t>(v); std::memcpy(&ctx->r[r], &x, sizeof x); }
    inline uint64_t sext(uint32_t v) { return static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(v))); }

    bool wideFlag(const uint8_t *rdram)
    {
        const uint32_t settings = decomp::guestRead32(rdram, kSettingsPtr);
        return settings && decomp::guestRead32(rdram, settings + 0x50) != 0;
    }

    // Factor that replaces the game's 0.75 for the current picture (0.75 unless ultrawide + safe zone).
    float hudFactor(const uint8_t *rdram, bool effects)
    {
        float factor = 0.75f;
        if (!effects)
            return factor;
        const decomp::DisplayOptions &opt = decomp::displayOptions();
        if (opt.hudSafeZone && opt.hudMode == 1 && wideFlag(rdram) && opt.aspectForced && std::fabs(opt.aspect - 16.0f / 9.0f) > 0.001f)
            factor = 0.75f * ((16.0f / 9.0f) / opt.aspect);
        return factor;
    }

    // Keeps 0x34BAA0.z equal to the HUD factor (called every frame from the aspect hook and from the helpers).
    void syncSpriteWideVector(uint8_t *rdram)
    {
        const float want = hudFactor(rdram, true);
        if (decomp::guestRead32(rdram, kSpriteWideVector + 8) != bitsOf(want))
            decomp::guestWriteF32(rdram, kSpriteWideVector + 8, want);
    }

    // sub_0012AE70
    void scaleWideX(uint8_t *rdram, R5900Context *ctx, bool effects)
    {
        const uint32_t settings = decomp::guestRead32(rdram, kSettingsPtr);
        setR(ctx, 2, 0x00350000u);
        setR(ctx, 3, sext(settings));
        const uint32_t wide = decomp::guestRead32(rdram, settings + 0x50);
        setR(ctx, 4, sext(wide));
        if (wide != 0)
            ctx->f[12] = FPU_MUL_S(ctx->f[12], hudFactor(rdram, effects));
        ctx->f[0] = ctx->f[12];
        decomp::returnToCaller(ctx);
    }

    // sub_0012AE98
    void adjustWideQuad(uint8_t *rdram, R5900Context *ctx, bool effects)
    {
        uint32_t sp = getRegU32(ctx, 29) - 0x10;
        setR(ctx, 29, sp);
        const uint32_t flags = getRegU32(ctx, 4);
        const uint32_t out = getRegU32(ctx, 5);
        const uint32_t pos = getRegU32(ctx, 6);
        const uint32_t size = getRegU32(ctx, 7);
        setR(ctx, 8, sext(flags));
        auto ret = [&]() {
            setR(ctx, 2, sext(out));
            setR(ctx, 29, sp + 0x10);
            decomp::returnToCaller(ctx);
        };
        auto copyPos = [&]() {
            decomp::guestWrite64(rdram, out, decomp::guestRead64(rdram, pos));
            decomp::guestWrite64(rdram, out + 8, decomp::guestRead64(rdram, pos + 8));
        };
        if (size != 0)
        {
            float f5 = decomp::guestReadF32(rdram, size);
            setR(ctx, 2, 0x00350000u);
            const float f4in = decomp::guestReadF32(rdram, pos);
            const float f3 = FPU_MUL_S(f5, 0.5f);
            const float y = decomp::guestReadF32(rdram, pos + 4);
            const float z = decomp::guestReadF32(rdram, pos + 8);
            decomp::guestWriteF32(rdram, sp + 4, y);
            const float f4 = ps2FpuAdd(f4in, f3);
            decomp::guestWriteF32(rdram, sp + 8, z);
            decomp::guestWriteF32(rdram, sp + 0xC, 1.0f);
            const uint32_t settings = decomp::guestRead32(rdram, kSettingsPtr);
            setR(ctx, 3, sext(settings));
            decomp::guestWriteF32(rdram, sp + 0, f4);
            const uint32_t wide = decomp::guestRead32(rdram, settings + 0x50);
            setR(ctx, 2, sext(wide));
            const uint32_t flag40 = flags & 0x40;
            if (wide != 0 && flag40 != 0)
            {
                setR(ctx, 4, flags & 0x80);
                const float factor = hudFactor(rdram, effects);
                f5 = FPU_MUL_S(f5, factor);
                decomp::guestWriteF32(rdram, size, f5);
                const float half = FPU_MUL_S(f5, 0.5f);
                decomp::guestWrite64(rdram, out, decomp::guestRead64(rdram, pos));
                const float x = ps2FpuSub(f4, half);
                decomp::guestWrite64(rdram, out + 8, decomp::guestRead64(rdram, pos + 8));
                decomp::guestWriteF32(rdram, out, x);
                if ((flags & 0x80) != 0)
                {
                    float v = ps2FpuSub(decomp::guestReadF32(rdram, pos), 320.0f);
                    v = FPU_MUL_S(v, factor);
                    v = ps2FpuAdd(v, 320.0f);
                    decomp::guestWriteF32(rdram, out, v);
                }
                ret();
                return;
            }
            copyPos();
            ret();
            return;
        }
        setR(ctx, 2, 0x00350000u);
        const uint32_t settings = decomp::guestRead32(rdram, kSettingsPtr);
        setR(ctx, 3, sext(settings));
        const uint32_t wide = decomp::guestRead32(rdram, settings + 0x50);
        setR(ctx, 4, sext(wide));
        if (wide == 0 || (flags & 0x40) == 0)
        {
            ret();
            return;
        }
        setR(ctx, 4, flags & 0x80);
        copyPos();
        if ((flags & 0x80) != 0)
        {
            float v = ps2FpuSub(decomp::guestReadF32(rdram, pos), 320.0f);
            v = FPU_MUL_S(v, hudFactor(rdram, effects));
            v = ps2FpuAdd(v, 320.0f);
            decomp::guestWriteF32(rdram, out, v);
        }
        ret();
    }


    // ---- HUD layout: ultrawide modes and HudScale, applied to the 2D sprite drawers ------------------------
    // The fight HUD (portraits, life bars, names) is drawn by sub_0010D6C0 / sub_0010DBC8 from sprite records whose
    // flag byte (+0x4A) has no 0x40, so the game's widescreen vector never touches it: in 16:9 the records are already
    // laid out for the squeezed picture. sub_0012AE98 (AdjustWideQuad) is dead code (only sub_0012AFC0 calls it, and
    // nothing calls sub_0012AFC0). So the layout is adjusted on the records right before the drawer runs and restored
    // right after.
    // Record (0x50 bytes): +0x00 position (x, y) in 4:3 pixels (0..640, 0..448), +0x30 size, +0x40 scale, +0x4A flags
    // (alignment = bits 4-5: 0 = centred on the position, 1 = extends to +x/+y, 2 = extends to -x/+y), +0x4C visible.
    constexpr float kScreenW = 640.0f;
    constexpr float kScreenH = 448.0f;
    // Corner anchors of the fight HUD panels (4:3 pixels): left edge of the 1P panel / right edge of the 2P panel.
    constexpr float kHudLeftAnchor = 22.0f;
    constexpr float kHudRightAnchor = kScreenW - kHudLeftAnchor;

    struct SavedSprite
    {
        uint32_t addr;
        uint32_t x, y, sx, sy;
    };

    bool hudLayoutActive(const uint8_t *rdram, float &hx, float &vy, bool &safe)
    {
        const decomp::DisplayOptions &opt = decomp::displayOptions();
        const bool wide = wideFlag(rdram);
        const bool ultrawide = wide && opt.aspectForced && opt.aspect > 16.0f / 9.0f + 0.001f;
        float u = 1.0f; // horizontal unstretch: the picture is stretched by aspect / (16/9) when presented
        if (ultrawide && opt.hudMode != 2)
            u = (16.0f / 9.0f) / opt.aspect;
        const float s = opt.hudScale;
        hx = u * s;
        vy = s;
        safe = ultrawide && opt.hudMode == 1;
        return std::fabs(hx - 1.0f) > 0.0005f || std::fabs(vy - 1.0f) > 0.0005f || safe;
    }

    void applyHudLayout(uint8_t *rdram, uint32_t list, std::vector<SavedSprite> &saved)
    {
        float hx, vy;
        bool safe;
        if (!list || !hudLayoutActive(rdram, hx, vy, safe))
            return;
        const uint32_t count = decomp::guestRead16(rdram, list + 8);
        const uint32_t sprites = decomp::guestRead32(rdram, list + 0xC);
        if (!sprites || count == 0 || count > 512)
            return;
        for (uint32_t i = 0; i < count; ++i)
        {
            const uint32_t sp = sprites + i * 0x50;
            if ((sp & PS2_RAM_MASK) + 0x50 > PS2_RAM_SIZE)
                break;
            if (decomp::guestRead8(rdram, sp + 0x4C) == 0)
                continue;
            const uint32_t flags = decomp::guestRead8(rdram, sp + 0x4A);
            const float x = decomp::guestReadF32(rdram, sp);
            const float y = decomp::guestReadF32(rdram, sp + 4);
            const float sx = decomp::guestReadF32(rdram, sp + 0x40);
            const float sy = decomp::guestReadF32(rdram, sp + 0x44);
            const float w = std::fabs(decomp::guestReadF32(rdram, sp + 0x30) * sx);
            const float h = std::fabs(decomp::guestReadF32(rdram, sp + 0x34) * sy);
            if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(w) || !std::isfinite(h))
                continue;
            // Full-screen layers (fades, filters, backgrounds) keep covering the whole frame.
            if (w >= 600.0f && h >= 400.0f)
                continue;
            // Sprites the game already squeezes in 16:9 (flag 0x40) keep the vector behaviour, unless HudScale.
            const decomp::DisplayOptions &opt = decomp::displayOptions();
            float shx = hx;
            const float svy = vy;
            (void)opt;
            // flag 0x40 + safezone: the vector (0.75 * 16/9 / aspect) already compresses them into the safe zone.
            if ((flags & 0x40) && safe)
                shx = opt.hudScale;
            if (std::fabs(shx - 1.0f) < 0.0005f && std::fabs(svy - 1.0f) < 0.0005f && !(safe && !(flags & 0x40)))
                continue;

            const int align = (flags >> 4) & 3;
            float left, right;
            if (align == 1) { left = x; right = x + w; }
            else if (align == 2) { left = x - w; right = x; }
            else { left = x - w * 0.5f; right = x + w * 0.5f; }
            const float cx = (left + right) * 0.5f;

            const float sSprite = opt.hudScale;
            const float uSprite = sSprite > 0.0001f ? shx / sSprite : shx; // unstretch part of shx (1 unless ultrawide)
            float nx = x;
            if (safe && !(flags & 0x40))
            {
                // centred 16:9 area: compress positions and widths toward the screen centre
                nx = 320.0f + (x - 320.0f) * shx;
            }
            else if ((flags & 0x80) || (cx > 224.0f && cx < 416.0f))
            {
                nx = 320.0f + (x - 320.0f) * shx; // centred element: stays centred
            }
            else if (cx <= 224.0f)
            {
                // left element: the ultrawide unstretch keeps its own left edge; HudScale then scales the whole
                // panel around the panel's corner anchor, so sprites and bar quads move together.
                const float xu = left + (x - left) * uSprite;
                nx = kHudLeftAnchor + (xu - kHudLeftAnchor) * sSprite;
            }
            else
            {
                const float xu = right + (x - right) * uSprite;
                nx = kHudRightAnchor + (xu - kHudRightAnchor) * sSprite;
            }

            float top, bottom;
            if (align == 1) { top = y; bottom = y + h; }
            else { top = y - h * 0.5f; bottom = y + h * 0.5f; }
            if (align == 2) { top = y - h * 0.5f; bottom = y + h * 0.5f; }
            const float cy = (top + bottom) * 0.5f;
            float ny = y;
            if (cy < 150.0f)
                ny = top + (y - top) * svy;
            else if (cy > kScreenH - 150.0f)
                ny = bottom + (y - bottom) * svy;
            else
                ny = 224.0f + (y - 224.0f) * svy;

            SavedSprite sv{sp, decomp::guestRead32(rdram, sp), decomp::guestRead32(rdram, sp + 4),
                           decomp::guestRead32(rdram, sp + 0x40), decomp::guestRead32(rdram, sp + 0x44)};
            saved.push_back(sv);
            decomp::guestWriteF32(rdram, sp, nx);
            decomp::guestWriteF32(rdram, sp + 4, ny);
            decomp::guestWriteF32(rdram, sp + 0x40, sx * shx);
            decomp::guestWriteF32(rdram, sp + 0x44, sy * svy);
        }
    }

    void restoreHudLayout(uint8_t *rdram, const std::vector<SavedSprite> &saved)
    {
        for (const SavedSprite &sv : saved)
        {
            decomp::guestWrite32(rdram, sv.addr, sv.x);
            decomp::guestWrite32(rdram, sv.addr + 4, sv.y);
            decomp::guestWrite32(rdram, sv.addr + 0x40, sv.sx);
            decomp::guestWrite32(rdram, sv.addr + 0x44, sv.sy);
        }
    }

    std::vector<SavedSprite> g_pendingRestore;

    void drawSpritesWithHudLayout(uint32_t address, uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        // A previous draw that was interrupted by the EE scheduler kept its records scaled until now.
        if (!g_pendingRestore.empty())
        {
            restoreHudLayout(rdram, g_pendingRestore);
            g_pendingRestore.clear();
        }
        std::vector<SavedSprite> saved;
        applyHudLayout(rdram, getRegU32(ctx, 4), saved);
        decomp::GuestFn original = urban::FunctionHooks::instance().original(address);
        const uint32_t raIn = getRegU32(ctx, 31);
        if (original)
            original(rdram, ctx, runtime);
        if (!saved.empty())
        {
            const EeScheduler &sched = runtime->eeScheduler();
            if (sched.unwinding() || sched.transferPending())
                g_pendingRestore = std::move(saved); // the drawer resumes later and still needs the scaled records
            else
                restoreHudLayout(rdram, saved);
        }
    }
    void hook_SpriteDrawer(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime) { drawSpritesWithHudLayout(0x0010D6C0u, rdram, ctx, runtime); }
    void hook_SpriteDrawerRot(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime) { drawSpritesWithHudLayout(0x0010DBC8u, rdram, ctx, runtime); }


    // ---- HUD bars drawn as vertex quads by sub_00111C18 ----------------------------------------------
    // The life / guard bars of the fight HUD are not sprites: they are coloured quads (4 vertices of 0x40 bytes,
    // position xyz at vertex+0x10) drawn by sub_00111C18 (a draw type of the 2D list dispatcher).
    // Without this they stay stretched with the picture in "corners" and ignore HudScale.
    // A quad is treated as HUD when it is flat (all z equal), axis-aligned, inside the 640x448 screen and not a
    // full-screen layer.
    constexpr uint32_t kQuadVertexStride = 0x40u;
    std::vector<SavedSprite> g_pendingQuadRestore;

    void applyQuadHudLayout(uint8_t *rdram, uint32_t list, std::vector<SavedSprite> &saved)
    {
        float hx, vy;
        bool safe;
        if (!list || !hudLayoutActive(rdram, hx, vy, safe))
            return;
        const decomp::DisplayOptions &opt = decomp::displayOptions();
        const uint32_t count = decomp::guestRead16(rdram, list + 8);
        const uint32_t verts = decomp::guestRead32(rdram, list + 0xC);
        if (!verts || count < 4 || count > 1024)
            return;
        const float s = opt.hudScale;
        if (std::fabs(hx - 1.0f) < 0.0005f && std::fabs(s - 1.0f) < 0.0005f)
            return;
        for (uint32_t q = 0; q + 4 <= count; q += 4)
        {
            uint32_t v[4];
            float xs[4], ys[4], zs[4];
            bool ok = true;
            for (int k = 0; k < 4; ++k)
            {
                v[k] = verts + (q + k) * kQuadVertexStride;
                if ((v[k] & PS2_RAM_MASK) + kQuadVertexStride > PS2_RAM_SIZE) { ok = false; break; }
                xs[k] = decomp::guestReadF32(rdram, v[k] + 0x10);
                ys[k] = decomp::guestReadF32(rdram, v[k] + 0x14);
                zs[k] = decomp::guestReadF32(rdram, v[k] + 0x18);
                if (!std::isfinite(xs[k]) || !std::isfinite(ys[k]) || !std::isfinite(zs[k])) { ok = false; break; }
            }
            if (!ok)
                break;
            float left = xs[0], right = xs[0], top = ys[0], bottom = ys[0];
            for (int k = 1; k < 4; ++k)
            {
                left = std::min(left, xs[k]); right = std::max(right, xs[k]);
                top = std::min(top, ys[k]); bottom = std::max(bottom, ys[k]);
            }
            bool flat = true, aligned = true;
            for (int k = 1; k < 4; ++k)
                if (std::fabs(zs[k] - zs[0]) > 1e-4f) flat = false;
            for (int k = 0; k < 4; ++k)
                if (!((xs[k] == left || xs[k] == right) && (ys[k] == top || ys[k] == bottom))) aligned = false;
            if (!flat || !aligned)
                continue;
            if (left < -1.0f || right > kScreenW + 1.0f || top < -1.0f || bottom > kScreenH + 1.0f)
                continue;
            const float w = right - left, h = bottom - top;
            if (w <= 0.0f || h <= 0.0f || (w >= 600.0f && h >= 400.0f))
                continue;
            const float cx = (left + right) * 0.5f, cy = (top + bottom) * 0.5f;
            const bool centre = safe || (cx > 300.0f && cx < 340.0f);
            const bool leftSide = cx <= 300.0f;
            // X: same anchors as the sprite drawers: left / right panel corner anchors, HudScale included, so the
            // bar quads follow the frame and the sprites of the panel when HudScale changes.
            // Y: same as the sprites, which keep their own top (top area) or bottom (bottom area) edge.
            for (int k = 0; k < 4; ++k)
            {
                float nx;
                if (centre)
                    nx = 320.0f + (xs[k] - 320.0f) * hx;
                else if (leftSide)
                    nx = kHudLeftAnchor + (xs[k] - kHudLeftAnchor) * hx;
                else
                    nx = kHudRightAnchor + (xs[k] - kHudRightAnchor) * hx;
                float ny;
                if (cy < 150.0f)
                    ny = top + (ys[k] - top) * s;
                else if (cy > kScreenH - 150.0f)
                    ny = bottom + (ys[k] - bottom) * s;
                else
                    ny = 224.0f + (ys[k] - 224.0f) * s;
                saved.push_back({v[k] + 0x10, decomp::guestRead32(rdram, v[k] + 0x10), decomp::guestRead32(rdram, v[k] + 0x14), 0, 0});
                decomp::guestWriteF32(rdram, v[k] + 0x10, nx);
                decomp::guestWriteF32(rdram, v[k] + 0x14, ny);
            }
        }
    }

    void restoreQuadHudLayout(uint8_t *rdram, const std::vector<SavedSprite> &saved)
    {
        for (const SavedSprite &sv : saved)
        {
            decomp::guestWrite32(rdram, sv.addr, sv.x);
            decomp::guestWrite32(rdram, sv.addr + 4, sv.y);
        }
    }

    void hook_QuadDrawerHUD(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        if (!g_pendingQuadRestore.empty())
        {
            restoreQuadHudLayout(rdram, g_pendingQuadRestore);
            g_pendingQuadRestore.clear();
        }
        std::vector<SavedSprite> saved;
        applyQuadHudLayout(rdram, getRegU32(ctx, 4), saved);
        decomp::GuestFn original = urban::FunctionHooks::instance().original(0x00111C18u);
        if (original)
            original(rdram, ctx, runtime);
        if (!saved.empty())
        {
            const EeScheduler &sched = runtime->eeScheduler();
            if (sched.unwinding() || sched.transferPending())
                g_pendingQuadRestore = std::move(saved);
            else
                restoreQuadHudLayout(rdram, saved);
        }
    }

    void decomp_ScaleWideX(uint8_t *rdram, R5900Context *ctx, PS2Runtime *) { scaleWideX(rdram, ctx, true); }
    void vanilla_ScaleWideX(uint8_t *rdram, R5900Context *ctx, PS2Runtime *) { scaleWideX(rdram, ctx, false); }
    void decomp_AdjustWideQuad(uint8_t *rdram, R5900Context *ctx, PS2Runtime *)
    {
        syncSpriteWideVector(rdram);
        adjustWideQuad(rdram, ctx, true);
    }
    void vanilla_AdjustWideQuad(uint8_t *rdram, R5900Context *ctx, PS2Runtime *) { adjustWideQuad(rdram, ctx, false); }
}

namespace decomp
{
    struct Override
    {
        uint32_t address;
        const char *name;
        GuestFn fn;
        const char *envSwitch;
        GuestFn vanilla;
        bool checkMemory = false;
    };

    void hudOverrides(std::vector<Override> &out)
    {
        // sub_0012AE70 (ScaleWideX) is not a separate recompiled function (the recompiler folded it into
        // sub_0012AE18, a qword memcpy), and it has no callers, so it is not overridden.
        out.push_back({0x0012AE98u, "AdjustWideQuad", &decomp_AdjustWideQuad, "URBAN_DECOMP_ADJUST_WIDE_QUAD", &vanilla_AdjustWideQuad});
    }

    void updateHudWideScale(uint8_t *rdram) { syncSpriteWideVector(rdram); }

    // Installed separately from the verified overrides: these wrappers call the recompiled drawer, so running them
    // next to the original in verify mode would draw twice.
    void installHudLayoutHooks()
    {
        if (const char *off = std::getenv("URBAN_HUD_LAYOUT"); off && std::string_view(off) == "0")
            return;
        auto &hooks = urban::FunctionHooks::instance();
        hooks.replace(0x0010D6C0u, "SpriteDrawerHUD", &hook_SpriteDrawer, urban::ReplacementStatus::Native, "HUD layout (ultrawide modes, HudScale)");
        hooks.replace(0x0010DBC8u, "SpriteDrawerRotHUD", &hook_SpriteDrawerRot, urban::ReplacementStatus::Native, "HUD layout (ultrawide modes, HudScale)");
        hooks.replace(0x00111C18u, "QuadDrawerHUD", &hook_QuadDrawerHUD, urban::ReplacementStatus::Native, "HUD layout (ultrawide modes, HudScale) for HUD bar quads");
    }
}
