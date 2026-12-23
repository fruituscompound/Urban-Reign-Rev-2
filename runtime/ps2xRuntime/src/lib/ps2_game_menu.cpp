#include "runtime/ps2_game_menu.h"

#include "ps2_host_backend.h"
#include "ps2_host_gamepads.h"
#include "ps2_host_input.h"
#include "runtime/gs/gs_pcsx2_backend.h"

#include <atomic>
#include <cfloat>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <vector>

#if __has_include("pcsx2gs_api.h")
#include "pcsx2gs_api.h"
#define PS2X_HAS_GAME_MENU 1
#endif

namespace ps2x::menu
{
    namespace
    {
        struct Panel
        {
            std::string title;
            DrawPanel draw;
        };

        std::mutex g_mutex; // panels and texts (registered before the menu can open, drawn on the GS thread)
        std::vector<Panel> g_panels;
        std::string g_title = "Menu";
        std::string g_hint;
        std::string g_empty;
        std::atomic<bool> g_open{false};
        std::atomic<bool> g_closedByWindow{false}; // the window's close button (GS thread)

        // Standalone mod windows (SDK v4). Registered from mod callbacks (main / EE / GS thread), toggled on the
        // window thread (hostTick), drawn on the GS thread.
        struct ModWindow
        {
            const void *owner = nullptr;
            std::string ownerName;
            std::string title;
            std::string imguiTitle; // title + "##urban_mod_window:<owner>", so two mods may share a title
            uint32_t hotkeyMods = 0;
            uint32_t hotkeyKey = 0;
            DrawPanel draw;
            bool open = false;
            bool ownerEnabled = true;
        };
        std::mutex g_windowMutex;
        std::vector<ModWindow> g_windows;
        std::atomic<bool> g_anyWindowOpen{false};
        std::atomic<bool> g_textInput{false}; // ImGui wanted text input in the last drawn frame (GS thread)
        bool g_overlayShown = false;          // window thread: the GS has our draw callback (F2 menu, mod windows, or HUDs)
        bool g_wasInteractive = false;        // window thread: F2 menu or a mod window was open on the previous frame
        bool g_cursorReleased = false;        // window thread: we showed the cursor for the mod windows

        // Free 2D HUD overlays (SDK v5). Drawn every present underneath the F2 menu and mod windows.
        struct ModHud
        {
            const void *owner = nullptr;
            DrawHud draw;
            bool ownerEnabled = true;
        };
        std::mutex g_hudMutex;
        std::vector<ModHud> g_huds;
        std::atomic<bool> g_anyHudActive{false};

        void updateAnyWindowOpen() // g_windowMutex held
        {
            bool any = false;
            for (const ModWindow &window : g_windows)
                any = any || (window.open && window.ownerEnabled);
            g_anyWindowOpen.store(any, std::memory_order_relaxed);
        }

        void updateAnyHudActive() // g_hudMutex held
        {
            bool any = false;
            for (const ModHud &hud : g_huds)
                any = any || (hud.ownerEnabled && static_cast<bool>(hud.draw));
            g_anyHudActive.store(any, std::memory_order_relaxed);
        }

        bool enabled()
        {
            static const bool on = []
            {
                const char *value = std::getenv("PS2X_GAME_MENU");
                return !(value && *value == '0');
            }();
            return on;
        }

#if defined(PS2X_HAS_GAME_MENU)
        void drawMenu(const Pcsx2GsUi *ui, void *);

        // GS thread: free 2D HUD overlays, drawn underneath the F2 menu and standalone mod windows.
        void drawModHuds(const Pcsx2GsUi *ui)
        {
            if (!ui || ui->version < 5u || !ui->hud_draw)
                return;
            if (!g_anyHudActive.load(std::memory_order_relaxed))
                return;
            const Pcsx2GsHudDraw *hudDraw = ui->hud_draw();
            if (!hudDraw)
                return;
            std::vector<DrawHud> snapshot;
            {
                std::lock_guard<std::mutex> lock(g_hudMutex);
                snapshot.reserve(g_huds.size());
                for (const ModHud &hud : g_huds)
                    if (hud.ownerEnabled && hud.draw)
                        snapshot.push_back(hud.draw);
            }
            for (const DrawHud &draw : snapshot)
                draw(hudDraw);
        }

        // GS thread: the open standalone mod windows, each in its own ImGui window.
        void drawModWindows(const Pcsx2GsUi *ui)
        {
            std::lock_guard<std::mutex> lock(g_windowMutex);
            bool closed = false;
            for (ModWindow &window : g_windows)
            {
                if (!window.open || !window.ownerEnabled || !window.draw)
                    continue;
                int open = 1;
                if (ui->begin_window(window.imguiTitle.c_str(), &open, 820.0f, 560.0f))
                    window.draw(ui);
                ui->end_window();
                if (!open)
                {
                    window.open = false; // the X button
                    closed = true;
                }
            }
            if (closed)
                updateAnyWindowOpen();
        }

        // GS thread, at every present while the menu, a mod window, or a mod HUD overlay is active.
        void drawOverlay(const Pcsx2GsUi *ui, void *user)
        {
            drawModHuds(ui);
            if (g_open.load(std::memory_order_relaxed))
                drawMenu(ui, user);
            drawModWindows(ui);
            const bool wantsText = (ui && ui->version >= 5u && ui->wants_text_input) ? (ui->wants_text_input() != 0) : false;
            g_textInput.store(wantsText, std::memory_order_relaxed);
        }

        // GS thread, at every present while the menu is open.
        void drawMenu(const Pcsx2GsUi *ui, void *)
        {
            std::lock_guard<std::mutex> lock(g_mutex);
            int open = 1;
            if (ui->begin_window(g_title.c_str(), &open, 760.0f, 540.0f))
            {
                if (!g_hint.empty())
                    ui->text_disabled(g_hint.c_str());
                if (g_panels.empty())
                {
                    ui->spacing();
                    ui->text_wrapped(g_empty.c_str());
                }
                else if (ui->begin_tab_bar("##panels"))
                {
                    for (const Panel &panel : g_panels)
                    {
                        if (ui->begin_tab(panel.title.c_str()))
                        {
                            panel.draw(ui);
                            ui->end_tab();
                        }
                    }
                    ui->end_tab_bar();
                }
            }
            ui->end_window();
            if (!open)
                g_closedByWindow.store(true, std::memory_order_relaxed);
        }

        // Keyboard, mouse, typed characters, and any controller, for the menu's navigation and input_text.
        Pcsx2GsMenuInput readInput()
        {
            Pcsx2GsMenuInput input{};
            const Vector2 mouse = GetMousePosition();
            input.mouse_x = mouse.x;
            input.mouse_y = mouse.y;
            input.mouse_buttons = (IsMouseButtonDown(MOUSE_BUTTON_LEFT) ? 1u : 0u) | (IsMouseButtonDown(MOUSE_BUTTON_RIGHT) ? 2u : 0u) |
                                  (IsMouseButtonDown(MOUSE_BUTTON_MIDDLE) ? 4u : 0u);
            input.wheel = GetMouseWheelMove();
            const struct { int key; uint32_t bit; } keys[] = {
                {KEY_UP, PCSX2GS_KEY_UP}, {KEY_DOWN, PCSX2GS_KEY_DOWN}, {KEY_LEFT, PCSX2GS_KEY_LEFT},
                {KEY_RIGHT, PCSX2GS_KEY_RIGHT}, {KEY_ENTER, PCSX2GS_KEY_ENTER}, {KEY_KP_ENTER, PCSX2GS_KEY_ENTER},
                {KEY_SPACE, PCSX2GS_KEY_SPACE}, {KEY_ESCAPE, PCSX2GS_KEY_ESCAPE}, {KEY_TAB, PCSX2GS_KEY_TAB},
                {KEY_LEFT_SHIFT, PCSX2GS_KEY_SHIFT}, {KEY_RIGHT_SHIFT, PCSX2GS_KEY_SHIFT},
                {KEY_LEFT_CONTROL, PCSX2GS_KEY_CTRL}, {KEY_RIGHT_CONTROL, PCSX2GS_KEY_CTRL},
                {KEY_BACKSPACE, PCSX2GS_KEY_BACKSPACE}, {KEY_DELETE, PCSX2GS_KEY_DELETE},
                {KEY_HOME, PCSX2GS_KEY_HOME}, {KEY_END, PCSX2GS_KEY_END},
                {KEY_A, PCSX2GS_KEY_A}, {KEY_C, PCSX2GS_KEY_C}, {KEY_V, PCSX2GS_KEY_V},
                {KEY_X, PCSX2GS_KEY_X}, {KEY_Z, PCSX2GS_KEY_Z}};
            for (const auto &entry : keys)
                if (IsKeyDown(entry.key))
                    input.keys |= entry.bit;
            // Forward typed Unicode characters from raylib to ImGui for input_text (SDK v5).
            while (input.char_count < 16u)
            {
                const int cp = GetCharPressed();
                if (cp <= 0)
                    break;
                input.chars[input.char_count++] = static_cast<uint32_t>(cp);
            }
            using namespace ps2_host_gamepads;
            for (int device = 0; device < kMaxDevices; ++device)
            {
                if (!connected(device))
                    continue;
                const float x = axis(device, LeftX);
                const float y = axis(device, LeftY);
                if (button(device, DPadUp) || y < -0.5f)
                    input.pad |= PCSX2GS_PAD_UP;
                if (button(device, DPadDown) || y > 0.5f)
                    input.pad |= PCSX2GS_PAD_DOWN;
                if (button(device, DPadLeft) || x < -0.5f)
                    input.pad |= PCSX2GS_PAD_LEFT;
                if (button(device, DPadRight) || x > 0.5f)
                    input.pad |= PCSX2GS_PAD_RIGHT;
                if (button(device, South))
                    input.pad |= PCSX2GS_PAD_ACCEPT;
                if (button(device, East))
                    input.pad |= PCSX2GS_PAD_BACK;
                if (button(device, LeftShoulder))
                    input.pad |= PCSX2GS_PAD_L1;
                if (button(device, RightShoulder))
                    input.pad |= PCSX2GS_PAD_R1;
            }
            return input;
        }

        void setOpen(bool open)
        {
            g_open.store(open, std::memory_order_relaxed);
            ps2_host_input::setBlocked(open);
            // The overlay stays installed while a standalone mod window is open or any HUD overlay is registered.
            const bool overlay = open || g_anyWindowOpen.load(std::memory_order_relaxed) ||
                                 g_anyHudActive.load(std::memory_order_relaxed);
            g_overlayShown = overlay;
            GSPcsx2Backend::SetMenu(overlay ? reinterpret_cast<void *>(&drawOverlay) : nullptr, nullptr);
            std::fprintf(stderr, "[menu] %s\n", open ? "opened" : "closed");
        }
#endif
    }

    void addPanel(std::string title, DrawPanel draw)
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        g_panels.push_back({std::move(title), std::move(draw)});
    }

    void removePanel(const std::string &title)
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        for (auto it = g_panels.begin(); it != g_panels.end();)
        {
            if (it->title == title)
                it = g_panels.erase(it);
            else
                ++it;
        }
    }

    void setTitle(std::string title, std::string hint)
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        g_title = std::move(title);
        g_hint = std::move(hint);
    }

    void setEmptyText(std::string text)
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        g_empty = std::move(text);
    }

    bool isOpen() noexcept
    {
        return g_open.load(std::memory_order_relaxed);
    }

    void hostTick()
    {
#if defined(PS2X_HAS_GAME_MENU)
        if (!enabled() || !GSPcsx2Backend::Active())
            return;
        if (IsKeyPressed(KEY_F2))
            setOpen(!isOpen());
        else if (g_closedByWindow.exchange(false, std::memory_order_relaxed) && isOpen())
            setOpen(false);

        // Standalone mod windows: their hotkeys, whatever F2 is doing.
        const bool focused = IsWindowFocused();
        const bool textInput = g_textInput.load(std::memory_order_relaxed);
        uint32_t heldMods = 0;
        if (IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL))
            heldMods |= 1u << 0; // URBAN_MOD_KEYMOD_CTRL
        if (IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT))
            heldMods |= 1u << 1; // URBAN_MOD_KEYMOD_SHIFT
        if (IsKeyDown(KEY_LEFT_ALT) || IsKeyDown(KEY_RIGHT_ALT))
            heldMods |= 1u << 2; // URBAN_MOD_KEYMOD_ALT
        {
            std::lock_guard<std::mutex> lock(g_windowMutex);
            bool changed = false;
            for (ModWindow &window : g_windows)
            {
                if (!window.ownerEnabled || window.hotkeyKey == 0u)
                    continue;
                const bool pressed = IsKeyPressed(static_cast<int>(window.hotkeyKey));
                if (modWindowHotkeyFires(window.hotkeyKey, window.hotkeyMods, pressed, heldMods, textInput, focused))
                {
                    window.open = !window.open;
                    changed = true;
                    std::fprintf(stderr, "[menu] mod window \"%s\" %s\n", window.title.c_str(), window.open ? "opened" : "closed");
                }
            }
            if (changed)
                updateAnyWindowOpen();
        }

        const bool windowsOpen = g_anyWindowOpen.load(std::memory_order_relaxed);
        const bool interactive = isOpen() || windowsOpen;
        const bool hasHuds = g_anyHudActive.load(std::memory_order_relaxed);
        const bool overlay = interactive || hasHuds;
        if (overlay != g_overlayShown)
        {
            g_overlayShown = overlay;
            GSPcsx2Backend::SetMenu(overlay ? reinterpret_cast<void *>(&drawOverlay) : nullptr, nullptr);
        }
        // The cursor: while a mod window is open (and F2 is closed) keep the mouse cursor visible, so the window can
        // be clicked even if the mouse camera had hidden it.
        if (windowsOpen && !isOpen())
        {
            if (IsCursorHidden())
            {
                ps2_host_input::releaseMouse();
                EnableCursor();
                g_cursorReleased = true;
            }
        }
        else if (g_cursorReleased)
        {
            g_cursorReleased = false;
        }
        if (interactive)
        {
            const Pcsx2GsMenuInput input = readInput();
            GSPcsx2Backend::SetMenuInput(&input);
        }
        else if (g_wasInteractive && overlay)
        {
            // HUD-only mode: clear ImGui input state so it does not keep stale mouse/keys.
            const Pcsx2GsMenuInput neutral{-FLT_MAX, -FLT_MAX, 0u, 0.0f, 0u, 0u, 0u, {}};
            GSPcsx2Backend::SetMenuInput(&neutral);
        }
        g_wasInteractive = interactive;
#endif
    }

    bool modWindowHotkeyFires(uint32_t hotkeyKey, uint32_t wantMods, bool keyPressed, uint32_t heldMods,
                              bool wantTextInput, bool focused) noexcept
    {
        constexpr uint32_t kMods = (1u << 0) | (1u << 1) | (1u << 2);
        if (hotkeyKey == 0u || !keyPressed || wantTextInput || !focused)
            return false;
        return (heldMods & kMods) == (wantMods & kMods);
    }

    void setModWindow(const void *owner, std::string ownerName, std::string title, uint32_t hotkeyMods, uint32_t hotkeyKey,
                      DrawPanel draw)
    {
        if (!owner || title.empty() || !draw)
            return;
        std::lock_guard<std::mutex> lock(g_windowMutex);
        for (ModWindow &window : g_windows)
        {
            if (window.owner == owner && window.title == title)
            {
                window.hotkeyMods = hotkeyMods;
                window.hotkeyKey = hotkeyKey;
                window.draw = std::move(draw);
                window.ownerEnabled = true;
                return;
            }
        }
        ModWindow window;
        window.owner = owner;
        window.ownerName = std::move(ownerName);
        window.title = title;
        window.imguiTitle = title + "##urban_mod_window:" + window.ownerName;
        window.hotkeyMods = hotkeyMods;
        window.hotkeyKey = hotkeyKey;
        window.draw = std::move(draw);
        g_windows.push_back(std::move(window));
    }

    void removeModWindows(const void *owner, const std::string &title)
    {
        std::lock_guard<std::mutex> lock(g_windowMutex);
        for (auto it = g_windows.begin(); it != g_windows.end();)
        {
            if (it->owner == owner && (title.empty() || it->title == title))
                it = g_windows.erase(it);
            else
                ++it;
        }
        updateAnyWindowOpen();
    }

    void setModWindowOwnerEnabled(const void *owner, bool enabled)
    {
        std::lock_guard<std::mutex> lock(g_windowMutex);
        for (ModWindow &window : g_windows)
            if (window.owner == owner)
                window.ownerEnabled = enabled;
        updateAnyWindowOpen();
    }

    bool anyModWindowOpen() noexcept
    {
        return g_anyWindowOpen.load(std::memory_order_relaxed);
    }

    void setModHud(const void *owner, DrawHud draw)
    {
        if (!owner)
            return;
        if (!draw)
        {
            removeModHud(owner);
            return;
        }
        std::lock_guard<std::mutex> lock(g_hudMutex);
        for (ModHud &hud : g_huds)
        {
            if (hud.owner == owner)
            {
                hud.draw = std::move(draw);
                hud.ownerEnabled = true;
                updateAnyHudActive();
                return;
            }
        }
        g_huds.push_back({owner, std::move(draw), true});
        updateAnyHudActive();
    }

    void removeModHud(const void *owner)
    {
        if (!owner)
            return;
        std::lock_guard<std::mutex> lock(g_hudMutex);
        for (auto it = g_huds.begin(); it != g_huds.end();)
        {
            if (it->owner == owner)
                it = g_huds.erase(it);
            else
                ++it;
        }
        updateAnyHudActive();
    }

    void setModHudOwnerEnabled(const void *owner, bool enabled)
    {
        if (!owner)
            return;
        std::lock_guard<std::mutex> lock(g_hudMutex);
        for (ModHud &hud : g_huds)
            if (hud.owner == owner)
                hud.ownerEnabled = enabled;
        updateAnyHudActive();
    }

    bool anyModHudActive() noexcept
    {
        return g_anyHudActive.load(std::memory_order_relaxed);
    }
}
