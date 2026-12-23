#include "urban/aspect.h"
#include "runtime/ps2_memory.h"

#include "runtime/gs/gs_aspect.h"
#include "runtime/ps2_pnach.h"
#include "runtime/ps2_display_options.h"
#include "decomp/decomp_overrides.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

// Decomp HUD module: keeps the sprite widescreen vector (0x34BAA0.z) at the HUD factor of the current picture.
namespace decomp
{
    void updateHudWideScale(uint8_t *rdram);
}

namespace urban::aspect
{
    namespace
    {
        // The screen settings ([0x34D394] = 0x34D220). +0x50 is the game's 16:9 option, saved with the profile:
        // sub_002016B8 copies it there, sub_00128880 clears it at boot. With it the camera (sub_00125958) multiplies
        // the horizontal scale of its projection by 0.8, parts of the HUD by 0.75 / 1.25 (sub_0012AE98, sub_001EA5D8...)
        // and the boot videos are the _wide ones (sub_001E1B48). +0x38 is the horizontal scale of the 4:3 picture (1.1).
        constexpr uint32_t kSettingsPtr = 0x0034D394u;
        constexpr uint32_t kWideOffset = 0x50u;
        constexpr uint32_t kScaleOffset = 0x38u;
        // The camera (sub_00125918 sets +0x288 = +0x2A0 * settings+0x38, sub_00125958 projects with +0x288 * 0.8).
        constexpr uint32_t kCamera = 0x0034D3A0u;
        constexpr uint32_t kCameraScale = 0x288u;
        constexpr uint32_t kCameraBase = 0x2A0u;
        // 16:9 is 3/4 of the width of 4:3: the camera's 0.8 makes the scene 7% too wide, so its scale is set to
        // 0.75 / 0.8 of the 4:3 one (the HUD already uses 0.75).
        constexpr float kExactWide = 0.75f / 0.8f;
        constexpr uint32_t kRamMask = PS2_RAM_MASK;

        uint32_t read32(const uint8_t *rdram, uint32_t address)
        {
            uint32_t value = 0;
            std::memcpy(&value, rdram + (address & kRamMask), sizeof(value));
            return value;
        }

        float readFloat(const uint8_t *rdram, uint32_t address)
        {
            float value = 0.0f;
            std::memcpy(&value, rdram + (address & kRamMask), sizeof(value));
            return value;
        }

        void writeFloat(uint8_t *rdram, uint32_t address, float value)
        {
            std::memcpy(rdram + (address & kRamMask), &value, sizeof(value));
        }

        // "16:9", "21:9", "64:27", "2.333" -> ratio; 0 if not a ratio.
        float parseRatio(const std::string &text)
        {
            const size_t colon = text.find(':');
            try
            {
                if (colon != std::string::npos)
                {
                    const float a = std::stof(text.substr(0, colon));
                    const float b = std::stof(text.substr(colon + 1));
                    return b > 0.0f ? a / b : 0.0f;
                }
                return std::stof(text);
            }
            catch (...)
            {
                return 0.0f;
            }
        }

        float envFloat(const char *name, float fallback)
        {
            const char *v = std::getenv(name);
            if (!v || !*v)
                return fallback;
            const float f = parseRatio(v);
            return f > 0.0f ? f : fallback;
        }
    }

    void install(uint8_t *rdram)
    {
        const char *stretch = std::getenv("PS2X_PCSX2_STRETCH");
        const char *value = std::getenv("URBAN_ASPECT");
        std::string mode = value && *value ? value : "16:9";
        std::transform(mode.begin(), mode.end(), mode.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        const bool fill = stretch && *stretch == '1';
        // 16:9 (the default) and 4:3 set the game's option; "auto" leaves it to the game's Options menu.
        // Any other ratio wider than 16:9 (21:9, 64:27, 2.37...) keeps the game's 16:9 mode and widens the view (Hor+)
        // in the decompiled camera (decomp/src/camera.cpp).
        int force = mode == "auto" ? -1 : mode == "4:3" ? 0 : 1;
        float target = mode == "4:3" ? 4.0f / 3.0f : 16.0f / 9.0f;
        bool custom = false;
        if (force == 1 && mode != "16:9")
        {
            const float ratio = parseRatio(mode);
            if (ratio >= 1.0f && ratio <= 4.0f)
            {
                target = ratio;
                custom = std::fabs(ratio - 16.0f / 9.0f) > 0.001f;
                if (ratio < 16.0f / 9.0f - 0.001f)
                    std::fprintf(stderr, "[aspect] %s is narrower than 16:9: shown as 16:9 with side bars\n", mode.c_str());
            }
            else
                std::fprintf(stderr, "[aspect] unknown AspectRatio '%s', using 16:9\n", mode.c_str());
        }

        decomp::DisplayOptions &opt = decomp::displayOptions();
        opt.aspect = target;
        opt.aspectForced = force >= 0;
        opt.fovScale = envFloat("URBAN_FOV_SCALE", 1.0f);
        if (const char *fov = std::getenv("URBAN_FOV"); fov && *fov)
        {
            // Vertical FOV in degrees; the game's default vertical FOV is taken as URBAN_FOV_DEFAULT (default 45).
            const float degrees = envFloat("URBAN_FOV", 0.0f);
            const float base = envFloat("URBAN_FOV_DEFAULT", 45.0f);
            if (degrees > 5.0f && degrees < 170.0f)
                opt.fovScale = std::tan(base * 0.5f * 3.14159265f / 180.0f) / std::tan(degrees * 0.5f * 3.14159265f / 180.0f);
        }
        const char *hud = std::getenv("URBAN_HUD_ULTRAWIDE");
        const std::string hudMode = hud && *hud ? hud : "corners";
        opt.hudSafeZone = hudMode != "stretch";
        opt.hudMode = (hudMode == "safezone" || hudMode == "safe-zone") ? 1 : hudMode == "stretch" ? 2 : 0;
        {
            const char *hs = std::getenv("URBAN_HUD_SCALE");
            float scale = 1.0f;
            if (hs && *hs)
            {
                try { scale = std::stof(hs); } catch (...) { scale = 1.0f; }
                if (!(scale > 0.0f))
                    scale = 1.0f;
            }
            opt.hudScale = std::min(1.25f, std::max(0.5f, scale));
        }
        // corners (default): sprites keep their 16:9 position, so edge elements stay at the screen edges and centred
        // elements stay centred; safezone: the 16:9 HUD layout is kept in the centred 16:9 area; stretch: HUD stretched.
        const bool safeZone = hudMode == "safezone" || hudMode == "safe-zone";

        std::fprintf(stderr, "[aspect] %s%s, picture %.4f:1, fov scale %.3f, ultrawide HUD %s, HUD scale %.2f%s\n",
                     force < 0 ? "auto: as the game's 4:3 / 16:9 option" : force ? "16:9 mode" : "4:3",
                     custom ? " + ultrawide" : "", target, opt.fovScale, hudMode.c_str(), opt.hudScale,
                     fill ? ", the picture fills the window (Stretch=1)" : "");
        if (!rdram)
            return;
        // Every frame: the game clears the option at boot and sets it again from the profile, and the GS opens after
        // the first frames with its own setting.
        ps2x::pnach::addFrameHook([rdram, fill, force, target, custom, safeZone, last = -1]() mutable
        {
            const uint32_t settings = read32(rdram, kSettingsPtr);
            int wide = 0;
            if (settings)
            {
                if (force >= 0)
                    std::memcpy(rdram + ((settings + kWideOffset) & kRamMask), &force, sizeof(force));
                wide = read32(rdram, settings + kWideOffset) ? 1 : 0;
                const float base = readFloat(rdram, kCamera + kCameraBase);
                const float scale = readFloat(rdram, settings + kScaleOffset);
                if (std::isfinite(base) && std::isfinite(scale) && base > 0.0f && scale > 0.0f)
                    writeFloat(rdram, kCamera + kCameraScale, base * scale * (wide ? kExactWide : 1.0f));
            }
            decomp::DisplayOptions &o = decomp::displayOptions();
            if (force < 0)
                o.aspect = wide ? 16.0f / 9.0f : 4.0f / 3.0f;
            // HUD: corners keeps the 0.75 sprite factor (positions untouched, edge elements at the edges);
            // safezone uses the factor of the picture aspect; stretch leaves the sprites as they are.
            if (custom && wide)
            {
                constexpr uint32_t kSpriteWideVector = 0x0034BAA0u;
                if (!o.hudSafeZone)
                    writeFloat(rdram, kSpriteWideVector + 8, 1.0f);
                else
                    decomp::updateHudWideScale(rdram);
            }
            const ps2x::gs::Aspect aspect = (fill || (custom && wide)) ? ps2x::gs::Aspect::Stretch : wide ? ps2x::gs::Aspect::R16_9 : ps2x::gs::Aspect::R4_3;
            ps2x::gs::setAspect(aspect);
            // The built-in renderer shows the picture at ps2_host_display::aspect() (it defaulted to 4:3).
            const float shown = fill ? 0.0f : (wide ? (custom && force >= 0 ? target : 16.0f / 9.0f) : 4.0f / 3.0f);
            if (shown > 0.0f)
                ps2_host_display::setAspect(shown);
            ps2_host_display::setFitWindow(fill);
            if (wide != last)
            {
                last = wide;
                std::fprintf(stderr, "[aspect] the game's screen is %s\n", wide ? "16:9" : "4:3");
            }
        });
    }
}
