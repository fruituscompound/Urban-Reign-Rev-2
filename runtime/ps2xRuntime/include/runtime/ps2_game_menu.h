#pragma once

#include <cstdint>
#include <functional>
#include <string>

struct Pcsx2GsHudDraw; // pcsx2gs_api.h: 2D draw list for HUD overlays (SDK v5)
struct Pcsx2GsUi;      // pcsx2gs_api.h: the UI calls a panel draws with

// In-game menu (F2) over the image of PCSX2's GS: one window with a tab per registered panel. The game keeps running;
// while the menu is open the controllers and the keyboard drive the menu instead of the game. Panels draw on the GS
// thread with the DLL's UI table (Pcsx2GsUi). PS2X_GAME_MENU=0 turns it off.
//
// Standalone mod windows (Mod SDK v4, set_window): windows of their own that mods toggle with a hotkey, drawn over the
// image whether the F2 menu is open or not.
//
// Free 2D HUD overlays (Mod SDK v5, set_hud_overlay): drawn on the GS thread at every present underneath the F2 menu
// and mod windows, even when both are closed. Never receive or capture input.
namespace ps2x::menu
{
    using DrawPanel = std::function<void(const Pcsx2GsUi *ui)>;
    using DrawHud = std::function<void(const Pcsx2GsHudDraw *hud)>;

    // Register before the game loop starts; tabs appear in this order.
    void addPanel(std::string title, DrawPanel draw);
    // Removes a panel by title (e.g. on mod unload / shutdown).
    void removePanel(const std::string &title);
    // The window title (e.g. "Urban Reign") and the hint line under the tabs.
    void setTitle(std::string title, std::string hint);
    // Shown instead of the tabs when no panel is registered (e.g. "no mod is on").
    void setEmptyText(std::string text);
    [[nodiscard]] bool isOpen() noexcept;
    // Window thread, once per host frame: F2 opens/closes it and the input goes to the menu while it is open.
    void hostTick();

    // --- standalone mod windows ---
    // owner identifies the mod (its address); a window is named by (owner, title). draw = content of the window: the
    // menu opens an ImGui window with that title and a close (X) button around it. Calling again with the same
    // (owner, title) updates the hotkey and draw and keeps the open state; a new title adds a window (closed).
    // hotkeyMods: URBAN_MOD_KEYMOD_* bits, matched exactly; hotkeyKey: raylib key code, 0 = no hotkey.
    void setModWindow(const void *owner, std::string ownerName, std::string title, uint32_t hotkeyMods, uint32_t hotkeyKey,
                      DrawPanel draw);
    // Removes the owner's window with that title, or all of the owner's windows when title is empty.
    void removeModWindows(const void *owner, const std::string &title);
    // A mod that crashed is not drawn any more (and its hotkeys stop working).
    void setModWindowOwnerEnabled(const void *owner, bool enabled);
    // Any standalone window open now.
    [[nodiscard]] bool anyModWindowOpen() noexcept;

    // --- free 2D HUD overlays (SDK v5) ---
    // Registers or updates the owner's HUD overlay. Empty draw unregisters it.
    void setModHud(const void *owner, DrawHud draw);
    void removeModHud(const void *owner);
    void setModHudOwnerEnabled(const void *owner, bool enabled);
    [[nodiscard]] bool anyModHudActive() noexcept;

    // Hotkey logic, shared with the unit test. keysDown: the hotkey key went down this frame (edge). heldMods: the
    // URBAN_MOD_KEYMOD_* bits held now. wantMods: the window's bits. Fires only on the edge and on an exact modifier
    // match, never while ImGui types text or the game window is unfocused, and never for key 0.
    [[nodiscard]] bool modWindowHotkeyFires(uint32_t hotkeyKey, uint32_t wantMods, bool keyPressed, uint32_t heldMods,
                                            bool wantTextInput, bool focused) noexcept;
}
