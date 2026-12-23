#pragma once

#include "ps2x/iop/iop_pad.h"

#include <atomic>
#include <cstdint>

namespace ps2_host_input
{
    constexpr uint32_t kPadPorts = 2u;
    // Two controller ports, each with a multitap (PS2X_MULTITAP): up to 8 players.
    constexpr uint32_t kMaxPlayers = 8u;

    void setFieldCounter(const std::atomic<uint64_t> *counter);
    void sample();
    void releaseMouse();
    // The pad at a controller port and multitap slot (0 = A, the pad plugged straight in).
    [[nodiscard]] ps2x::iop::PadInputState padState(uint32_t port, uint32_t slot = 0u);
    // The motors the game set on that pad (any thread); played on the controllers of its LargeMotor/SmallMotor bindings.
    void setVibration(uint32_t port, uint32_t slot, uint8_t smallMotor, uint8_t largeMotor);
    // While blocked (the in-game menu is open) every pad stays plugged in but idle, so the game keeps running.
    void setBlocked(bool blocked);

    // --- Mod SDK v5 phase 5B ---
    // URBAN_INPUT_CAPTURE_* bits (urban_mod_api.h): PAD = 1, KEYBOARD = 2, MOUSE = 4. Combined capture of all mods.
    void setModCapture(uint32_t flags);
    [[nodiscard]] uint32_t modCapture();
    // Physical pad of player 0..7 (before the menu block and mod capture) with pressed/released since the previous
    // host sample, and what the game receives (gameButtons / game axes). Returns false for an invalid player.
    struct ModPadSnapshot
    {
        ps2x::iop::PadInputState physical;
        ps2x::iop::PadInputState game;
        uint32_t pressed = 0;
        uint32_t released = 0;
    };
    [[nodiscard]] bool modPadSnapshot(uint32_t player, ModPadSnapshot &out);
    struct ModMouseSnapshot
    {
        uint32_t buttons = 0;
        uint32_t pressed = 0;
        uint32_t released = 0;
        float x = 0.0f;
        float y = 0.0f;
        float wheel = 0.0f;
        bool capturedByGame = false;
    };
    [[nodiscard]] ModMouseSnapshot modMouseSnapshot();
    // key: raylib KeyboardKey. held / went down since the previous host sample.
    [[nodiscard]] bool modKeyDown(uint32_t key);
    [[nodiscard]] bool modKeyPressed(uint32_t key);
}
