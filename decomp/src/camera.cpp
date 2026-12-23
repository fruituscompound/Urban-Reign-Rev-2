// Camera / projection pipeline of SLUS_212.09, rewritten in clean C++.
//
//   CameraFrame  sub_00125AA8  (per frame)  -> CameraProjectionBake sub_00125958 -> BuildProjection sub_00101B78
//
// sub_00101B78 builds the PS2 projection matrix (VU0 code). Arguments (f12..f19, 5th stack word):
//   f12 = zoom (camera+0x340)        f13 = horizontal scale (camera+0x288, * 0.8 in 16:9)
//   f14 = vertical scale (+0x28C)    f15 = +0x2D8   f16 = +0x2DC
//   f17 = +0x2E8  f18 = +0x2EC  f19 = near (+0x2F0)  stack = far (+0x2F4)
//   m[0][0] = -(f12 * f13)            m[1][1] = -(f12 * f14)
//   m[2][0] = f15   m[2][1] = f16
//   d = far - near
//   m[2][2] = (f17 * far - f18 * near) / d
//   m[3][2] = (f18 * near * f19 - f17 * far * f19) / d
//   m[2][3] = 1, the rest 0.
// The horizontal field of view is set by m[0][0]: smaller |m[0][0]| = wider view (Hor+).
#include "decomp/decomp_overrides.h"

#include <cmath>
#include <vector>
#include <cstdio>

namespace
{
    constexpr uint32_t kSettingsPtr = 0x0034D394u;

    inline uint32_t bitsOf(float f)
    {
        uint32_t b;
        std::memcpy(&b, &f, sizeof b);
        return b;
    }
    inline float floatOf(uint32_t b)
    {
        float f;
        std::memcpy(&f, &b, sizeof f);
        return f;
    }
    // EE mfc1 sign-extends the 32-bit value into the 64-bit register.
    inline uint64_t mfc1(float f) { return static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(bitsOf(f)))); }
    // Scalar GPR writes keep the upper 64 bits, like the generated SET_GPR_U32 / SET_GPR_S32.
    inline void setR(R5900Context *ctx, int r, uint64_t v) { const int64_t x = static_cast<int64_t>(v); std::memcpy(&ctx->r[r], &x, sizeof x); }
    inline void setR128(R5900Context *ctx, int r, __m128i v) { ctx->r[r] = v; }
    inline __m128i getR128(const R5900Context *ctx, int r) { return ctx->r[r]; }
    // qmtc2.ni: the low 64 bits of the GPR become vf.x / vf.y, the high 64 bits vf.z / vf.w.
    inline void qmtc2(R5900Context *ctx, int vf, int r) { ctx->vu0_vf[vf] = _mm_castsi128_ps(ctx->r[r]); }

    // sub_00101B78: BuildProjection(matrix, zoom, hScale, vScale, ...)
    void buildProjection(uint8_t *rdram, R5900Context *ctx, bool effects)
    {
        const uint32_t m = getRegU32(ctx, 4);
        const uint32_t sp = getRegU32(ctx, 29);
        if (effects)
        {
            // ---- port additions (no effect at the defaults) ----
            const decomp::DisplayOptions &opt = decomp::displayOptions();
            const uint32_t settings = decomp::guestRead32(rdram, kSettingsPtr);
            const bool wide = settings && decomp::guestRead32(rdram, settings + 0x50) != 0;
            if (wide && opt.aspectForced && std::fabs(opt.aspect - 16.0f / 9.0f) > 0.001f)
            {
                // Hor+: the game's 16:9 picture uses 0.75 of the 4:3 horizontal scale; any aspect A uses (4/3)/A.
                ctx->f[13] = ctx->f[13] * (decomp::horizontalFactorForAspect(opt.aspect) / 0.75f);
            }
            if (opt.fovScale != 1.0f && opt.fovScale > 0.0f)
            {
                ctx->f[13] = ctx->f[13] / opt.fovScale;
                ctx->f[14] = ctx->f[14] / opt.fovScale;
            }
        }
        ctx->f[1] = decomp::guestReadF32(rdram, sp);                         // lwc1 $f1, 0($sp)
        float &f1 = ctx->f[1];
        ctx->f[13] = -ctx->f[13];                                           // neg.s $f13
        ctx->f[14] = -ctx->f[14];                                           // neg.s $f14
        ctx->f[0] = ps2FpuSub(f1, ctx->f[19]);                               // sub.s $f0, $f1, $f19
        float &f0 = ctx->f[0];
        decomp::guestWrite128Zero(rdram, m);
        decomp::guestWrite128Zero(rdram, m + 0x10);
        decomp::guestWriteF32(rdram, m + 0x20, ctx->f[15]);
        decomp::guestWriteF32(rdram, m + 0x24, ctx->f[16]);
        setR(ctx, 2, mfc1(f0));
        setR(ctx, 3, mfc1(ctx->f[13]));
        setR(ctx, 5, mfc1(ctx->f[14]));
        setR(ctx, 6, mfc1(ctx->f[17]));
        setR(ctx, 7, mfc1(ctx->f[18]));
        setR(ctx, 10, mfc1(ctx->f[19]));
        setR(ctx, 11, mfc1(f1));
        setR(ctx, 12, mfc1(ctx->f[12]));
        qmtc2(ctx, 1, 2);
        setR128(ctx, 8, PS2_PCPYLD(getR128(ctx, 5), getR128(ctx, 3)));
        {
            float fs = _mm_cvtss_f32(_mm_shuffle_ps(ctx->vu0_vf[0], ctx->vu0_vf[0], _MM_SHUFFLE(0, 0, 0, 3)));
            float ft = _mm_cvtss_f32(ctx->vu0_vf[1]);
            ctx->vu0_q = ps2VuDivide(ctx->vu0_status, fs, ft);
        }
        qmtc2(ctx, 2, 12);
        qmtc2(ctx, 3, 8);
        ctx->sa = 8u << 3;                                                  // mtsab $zero, 8
        {
            __m128 res = PS2_VMUL(ctx->vu0_vf[3], _mm_shuffle_ps(ctx->vu0_vf[2], ctx->vu0_vf[2], _MM_SHUFFLE(0, 0, 0, 0)));
            __m128i mask = _mm_set_epi32(0, -1, 0, -1);
            ctx->vu0_vf[2] = _mm_blendv_ps(ctx->vu0_vf[2], res, _mm_castsi128_ps(mask));
        }
        setR128(ctx, 8, PS2_PCPYLD(getR128(ctx, 7), getR128(ctx, 6)));
        setR128(ctx, 9, PS2_PCPYLD(getR128(ctx, 10), getR128(ctx, 11)));
        qmtc2(ctx, 4, 8);
        qmtc2(ctx, 5, 9);
        setR128(ctx, 8, _mm_castps_si128(ctx->vu0_vf[2]));
        {
            __m128 res = PS2_VMUL(ctx->vu0_vf[4], ctx->vu0_vf[5]);
            __m128i mask = _mm_set_epi32(0, -1, 0, -1);
            ctx->vu0_vf[6] = _mm_blendv_ps(ctx->vu0_vf[6], res, _mm_castsi128_ps(mask));
        }
        setR128(ctx, 9, PS2_QFSRV(getR128(ctx, 9), getR128(ctx, 9), ctx->sa & 0x7F));
        decomp::guestWrite32(rdram, m + 0x00, getRegU32(ctx, 8));
        setR128(ctx, 8, _mm_unpackhi_epi64(getR128(ctx, 8), _mm_setzero_si128()));
        {
            __m128 res = PS2_VSUB(ctx->vu0_vf[6], _mm_shuffle_ps(ctx->vu0_vf[6], ctx->vu0_vf[6], _MM_SHUFFLE(2, 2, 2, 2)));
            __m128i mask = _mm_set_epi32(0, 0, 0, -1);
            ctx->vu0_vf[1] = _mm_blendv_ps(ctx->vu0_vf[1], res, _mm_castsi128_ps(mask));
        }
        qmtc2(ctx, 2, 9);
        decomp::guestWrite32(rdram, m + 0x14, getRegU32(ctx, 8));
        {
            __m128 res = PS2_VMUL(ctx->vu0_vf[6], ctx->vu0_vf[2]);
            __m128i mask = _mm_set_epi32(0, -1, 0, -1);
            ctx->vu0_vf[2] = _mm_blendv_ps(ctx->vu0_vf[2], res, _mm_castsi128_ps(mask));
        }
        {
            __m128 res = PS2_VMUL(ctx->vu0_vf[1], _mm_set1_ps(ctx->vu0_q));
            __m128i mask = _mm_set_epi32(0, 0, 0, -1);
            ctx->vu0_vf[1] = _mm_blendv_ps(ctx->vu0_vf[1], res, _mm_castsi128_ps(mask));
        }
        decomp::guestWrite128Zero(rdram, m + 0x30);
        setR(ctx, 9, 0x3F800000u);
        {
            __m128 res = PS2_VSUB(ctx->vu0_vf[2], _mm_shuffle_ps(ctx->vu0_vf[2], ctx->vu0_vf[2], _MM_SHUFFLE(0, 0, 0, 0)));
            __m128i mask = _mm_set_epi32(0, -1, 0, 0);
            ctx->vu0_vf[2] = _mm_blendv_ps(ctx->vu0_vf[2], res, _mm_castsi128_ps(mask));
        }
        setR128(ctx, 8, _mm_castps_si128(ctx->vu0_vf[1]));
        setR128(ctx, 9, PS2_PCPYLD(_mm_setzero_si128(), getR128(ctx, 9)));
        decomp::guestWrite32(rdram, m + 0x2C, getRegU32(ctx, 9));
        {
            __m128 res = PS2_VMUL(ctx->vu0_vf[2], _mm_set1_ps(ctx->vu0_q));
            __m128i mask = _mm_set_epi32(0, -1, 0, 0);
            ctx->vu0_vf[2] = _mm_blendv_ps(ctx->vu0_vf[2], res, _mm_castsi128_ps(mask));
        }
        decomp::guestWrite32(rdram, m + 0x28, getRegU32(ctx, 8));
        setR128(ctx, 9, _mm_castps_si128(ctx->vu0_vf[2]));
        setR128(ctx, 9, _mm_unpackhi_epi64(getR128(ctx, 9), _mm_setzero_si128()));
        decomp::guestWrite32(rdram, m + 0x38, getRegU32(ctx, 9));
        decomp::returnToCaller(ctx);
    }

    void decomp_BuildProjection(uint8_t *rdram, R5900Context *ctx, PS2Runtime *)
    {
        buildProjection(rdram, ctx, true);
    }
    void vanilla_BuildProjection(uint8_t *rdram, R5900Context *ctx, PS2Runtime *)
    {
        buildProjection(rdram, ctx, false);
    }

    // Picture aspect the game currently renders for: the game's 16:9 flag decides between 4:3 and the port's
    // configured aspect (16:9 by default, 21:9 for ultrawide).
    bool gameWide(const uint8_t *rdram)
    {
        const uint32_t settings = decomp::guestRead32(rdram, kSettingsPtr);
        return settings && decomp::guestRead32(rdram, settings + 0x50) != 0;
    }

    // sub_00125958: CameraProjectionBake(camera)
    void cameraProjectionBake(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime, bool effects)
    {
        uint32_t sp = getRegU32(ctx, 29) - 0x30;
        setR(ctx, 29, sp);
        decomp::guestWrite64(rdram, sp + 0x10, static_cast<uint64_t>(_mm_cvtsi128_si64(ctx->r[16])));
        const uint32_t cam = getRegU32(ctx, 4);
        setR(ctx, 16, cam);
        decomp::guestWrite64(rdram, sp + 0x18, static_cast<uint64_t>(_mm_cvtsi128_si64(ctx->r[17])));
        decomp::guestWrite64(rdram, sp + 0x20, static_cast<uint64_t>(_mm_cvtsi128_si64(ctx->r[31])));
        const uint32_t s1 = cam + 0x340;
        setR(ctx, 17, s1);
        if (!decomp::callGuestFrom(0x001258E0u, 0x00125974u, rdram, ctx, runtime))
                return;
        const bool active = decomp::guestRead8(rdram, cam + 0x2F8) != 0;
        setR(ctx, 4, s1);
        if (active)
        {
            setR(ctx, 5, decomp::guestRead32(rdram, cam + 0x32C));
            if (!decomp::callGuestFrom(0x00130710u, 0x00125988u, rdram, ctx, runtime))
                return;
            setR(ctx, 4, s1);
            setR(ctx, 5, decomp::guestRead32(rdram, cam + 0x330));
            if (!decomp::callGuestFrom(0x00130A18u, 0x00125994u, rdram, ctx, runtime))
                return;

            float f0 = decomp::guestReadF32(rdram, s1);
            float f1 = decomp::guestReadF32(rdram, cam + 0x288);
            decomp::guestWriteF32(rdram, cam + 0x280, f0);
            setR(ctx, 4, 0x00350000u);
            const uint32_t settings = decomp::guestRead32(rdram, kSettingsPtr);
            setR(ctx, 2, static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(settings))));
            const uint32_t wide = decomp::guestRead32(rdram, settings + 0x50);
            setR(ctx, 3, static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(wide))));
            ctx->f[12] = f0;
            if (wide != 0)
            {
                ctx->f[0] = floatOf(0x3F4CCCCCu); // 0.8
                f1 = FPU_MUL_S(f1, ctx->f[0]);
            }
            // The port's Hor+ / FovScale are applied in BuildProjection (sub_00101B78), not here: sub_00130710 does not
            // report a normal return to the dispatcher, so this override always returns early and the rest of the bake
            // (including the projection) runs in the recompiled original, which calls BuildProjection normally.
            const float hScale = f1;
            const float vScale = decomp::guestReadF32(rdram, cam + 0x28C);
            f0 = decomp::guestReadF32(rdram, cam + 0x2F4);
            ctx->f[13] = hScale;
            ctx->f[14] = vScale;
            ctx->f[15] = decomp::guestReadF32(rdram, cam + 0x2D8);
            ctx->f[16] = decomp::guestReadF32(rdram, cam + 0x2DC);
            ctx->f[17] = decomp::guestReadF32(rdram, cam + 0x2E8);
            ctx->f[18] = decomp::guestReadF32(rdram, cam + 0x2EC);
            ctx->f[19] = decomp::guestReadF32(rdram, cam + 0x2F0);
            decomp::guestWriteF32(rdram, cam + 0x26E0, hScale);
            setR(ctx, 4, decomp::guestRead32(rdram, cam + 0x334));
            decomp::guestWriteF32(rdram, sp + 0x0, f0);
            if (!decomp::callGuestFrom(0x00101B78u, 0x001259F4u, rdram, ctx, runtime))
                return;
            setR(ctx, 4, decomp::guestRead32(rdram, cam + 0x328));
            setR(ctx, 5, decomp::guestRead32(rdram, cam + 0x334));
            setR(ctx, 6, decomp::guestRead32(rdram, cam + 0x32C));
            if (!decomp::callGuestFrom(0x001010A0u, 0x00125A04u, rdram, ctx, runtime))
                return;
            setR(ctx, 4, decomp::guestRead32(rdram, cam + 0x338));
            if (!decomp::callGuestFrom(0x00100F28u, 0x00125A0Cu, rdram, ctx, runtime))
                return;
            uint32_t p = decomp::guestRead32(rdram, cam + 0x338);
            uint32_t q = decomp::guestRead32(rdram, cam + 0x334);
            decomp::guestWrite32(rdram, p + 0x28, decomp::guestRead32(rdram, q + 0x28));
            p = decomp::guestRead32(rdram, cam + 0x338);
            q = decomp::guestRead32(rdram, cam + 0x334);
            decomp::guestWrite32(rdram, p + 0x38, decomp::guestRead32(rdram, q + 0x38));
            const uint32_t e0 = decomp::guestRead32(rdram, cam + 0x2E0);
            p = decomp::guestRead32(rdram, cam + 0x338);
            decomp::guestWrite32(rdram, p + 0x30, e0);
            const uint32_t e4 = decomp::guestRead32(rdram, cam + 0x2E4);
            p = decomp::guestRead32(rdram, cam + 0x338);
            decomp::guestWrite32(rdram, p + 0x34, e4);
        }
        const uint8_t fa = decomp::guestRead8(rdram, cam + 0x2FA);
        const uint8_t fb = decomp::guestRead8(rdram, cam + 0x2FB);
        decomp::guestWrite8(rdram, cam + 0x2F8, fa);
        decomp::guestWrite8(rdram, cam + 0x2F9, fb);
        setR(ctx, 17, decomp::guestRead64(rdram, sp + 0x18)); // ld
        setR(ctx, 16, decomp::guestRead64(rdram, sp + 0x10)); // ld
        const uint32_t ra = decomp::guestRead32(rdram, sp + 0x20);
        setR(ctx, 31, decomp::guestRead64(rdram, sp + 0x20)); // ld $ra
        setR(ctx, 29, sp + 0x30);
        ctx->pc = ra;
    }

    void decomp_CameraProjectionBake(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        cameraProjectionBake(rdram, ctx, runtime, true);
    }
    void vanilla_CameraProjectionBake(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        cameraProjectionBake(rdram, ctx, runtime, false);
    }
}

namespace decomp
{
    struct Override
    {
        uint32_t address;
        const char *name;
        GuestFn fn;
        const char *envSwitch;
        GuestFn vanilla; // bit-exact vanilla form used by the verifier (nullptr = fn itself)
        bool checkMemory = false;
    };

    void cameraOverrides(std::vector<Override> &out)
    {
        out.push_back({0x00125958u, "CameraProjectionBake", &decomp_CameraProjectionBake, "URBAN_DECOMP_CAMERA_BAKE",
                       &vanilla_CameraProjectionBake});
        out.push_back({0x00101B78u, "BuildProjection", &decomp_BuildProjection, "URBAN_DECOMP_BUILD_PROJECTION", &vanilla_BuildProjection});
    }

    DisplayOptions &displayOptions()
    {
        static DisplayOptions options;
        return options;
    }

    float horizontalFactorForAspect(float aspect)
    {
        if (!(aspect > 0.1f))
            return 0.75f;
        return (4.0f / 3.0f) / aspect;
    }
}
