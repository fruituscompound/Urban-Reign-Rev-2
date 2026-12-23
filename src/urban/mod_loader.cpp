#include "urban/mod_loader.h"

#include "runtime/gs/gs_pcsx2_backend.h"
#include "runtime/ps2_afs_override.h"
#include "runtime/ps2_cd_image.h"
#include "runtime/ps2_ext_ram.h"
#include "runtime/ps2_game_menu.h"
#include "runtime/ps2_memory.h"
#include "runtime/ps2_mod_control.h"
#include "ps2_host_input.h"
#include "runtime/ps2_pnach.h"
#include "runtime/ps2_save_state.h"
#include "urban/function_hooks.h"
#include "urban_mod_api.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <mutex>
#include <regex>
#include <sstream>
#include <unordered_map>

#if __has_include("pcsx2gs_api.h")
#include "pcsx2gs_api.h"
#define URBAN_HAS_GAME_MENU 1
#endif

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <dlfcn.h>
#include <csetjmp>
#include <csignal>
#include <unistd.h>
#endif

namespace urban::modloader
{
    namespace
    {
        constexpr uint32_t kRamSize = PS2_RAM_SIZE;

        struct PatchGroup
        {
            int id = -1;
            std::string key; // "patch.<n>": its place among the mod's options, the same in every language
            std::string name;
            std::string description;
        };

        struct Mod
        {
            std::string name;
            std::string description; // mod.json
            std::string language;
            std::string modDirUtf8;      // SDK v5: absolute canonical UTF-8 path of the mod's folder
            std::string settingsDirUtf8; // SDK v5: absolute UTF-8 path of the writable settings folder
#if defined(_WIN32)
            HMODULE dll = nullptr;
#else
            void *dll = nullptr; // dlopen handle
#endif
            UrbanModHost host{};
            UrbanModShutdownFn shutdownFn = nullptr; // SDK v5: optional urban_mod_shutdown export
            std::filesystem::path sourceLibraryPath; // original mods/<Name>/<Name>.dll|.so
            std::filesystem::path loadedLibraryPath; // shadow-copy temp path (deleted on closeLibrary)
            std::vector<int> ownedPatchGroups;
            std::vector<PatchGroup> shown;
            UrbanModDrawFn draw = nullptr;
            void *drawUser = nullptr;
            UrbanModFrameFn frame = nullptr;
            void *frameUser = nullptr;
            std::filesystem::path settingsPath;
            std::map<std::string, std::string> settings;
            std::mutex settingsMutex;
            bool failed = false; // a callback crashed: it is not called again
        };

        std::vector<std::unique_ptr<Mod>> g_mods;
        uint8_t *g_rdram = nullptr;

        // The mod whose code is running (host calls carry no mod argument; every call comes from inside a callback).
        thread_local Mod *t_current = nullptr;
        struct CurrentMod
        {
            Mod *previous;
            explicit CurrentMod(Mod *mod) : previous(t_current) { t_current = mod; }
            ~CurrentMod() { t_current = previous; }
        };

        // EE execution context active on the current thread (set inside hooks and on_frame callbacks on the EE thread).
        thread_local R5900Context *t_eeCtx = nullptr;
        thread_local PS2Runtime *t_eeRuntime = nullptr;
        thread_local UrbanGuestRegs *t_eeHookRegs = nullptr;
        thread_local int t_guestCallDepth = 0;

        struct ScopedEeContext
        {
            R5900Context *prevCtx;
            PS2Runtime *prevRuntime;
            UrbanGuestRegs *prevRegs;
            ScopedEeContext(R5900Context *ctx, PS2Runtime *rt, UrbanGuestRegs *regs)
                : prevCtx(t_eeCtx), prevRuntime(t_eeRuntime), prevRegs(t_eeHookRegs)
            {
                t_eeCtx = ctx;
                t_eeRuntime = rt;
                t_eeHookRegs = regs;
            }
            ~ScopedEeContext()
            {
                t_eeCtx = prevCtx;
                t_eeRuntime = prevRuntime;
                t_eeHookRegs = prevRegs;
            }
        };

        std::string canonicalUtf8(const std::filesystem::path &path)
        {
            std::error_code error;
            std::filesystem::path resolved = std::filesystem::weakly_canonical(path, error);
            if (error)
                resolved = std::filesystem::absolute(path, error);
            const std::u8string text = resolved.u8string();
            return std::string(reinterpret_cast<const char *>(text.data()), text.size());
        }

        void saveSettings(Mod &mod) // settingsMutex held
        {
            std::error_code error;
            std::filesystem::create_directories(mod.settingsPath.parent_path(), error);
            std::ofstream out(mod.settingsPath, std::ios::binary | std::ios::trunc);
            for (const auto &[key, value] : mod.settings)
                out << key << '=' << value << '\n';
        }

        void loadSettings(Mod &mod)
        {
            std::ifstream file(mod.settingsPath);
            std::string line;
            while (std::getline(file, line))
            {
                if (!line.empty() && line.back() == '\r')
                    line.pop_back();
                const size_t equals = line.find('=');
                if (equals != std::string::npos && equals > 0u)
                    mod.settings[line.substr(0, equals)] = line.substr(equals + 1);
            }
        }

        std::string jsonString(const std::string &json, const char *key)
        {
            const std::regex pattern(std::string("\"") + key + "\"\\s*:\\s*\"((?:[^\"\\\\]|\\\\.)*)\"");
            std::smatch match;
            return std::regex_search(json, match, pattern) ? match[1].str() : std::string();
        }

        // --- the host table (urban_mod_api.h) ---
        void hostLog(const char *text)
        {
            std::cerr << "[mod " << (t_current ? t_current->name : "?") << "] " << (text ? text : "") << std::endl;
        }

        int hostRead(uint32_t address, void *out, uint32_t size)
        {
            address &= PS2_RAM_MASK;
            if (!g_rdram || !out || address + static_cast<uint64_t>(size) > kRamSize)
                return 0;
            std::memcpy(out, g_rdram + address, size);
            return 1;
        }

        int hostWrite(uint32_t address, const void *data, uint32_t size)
        {
            address &= PS2_RAM_MASK;
            if (!g_rdram || !data || address + static_cast<uint64_t>(size) > kRamSize)
                return 0;
            std::memcpy(g_rdram + address, data, size);
            return 1;
        }

        const char *hostGetSetting(const char *key, const char *fallback)
        {
            Mod *mod = t_current;
            if (!mod || !key)
                return fallback;
            std::lock_guard<std::mutex> lock(mod->settingsMutex);
            const auto it = mod->settings.find(key);
            return it != mod->settings.end() ? it->second.c_str() : fallback;
        }

        void hostSetSetting(const char *key, const char *value)
        {
            Mod *mod = t_current;
            if (!mod || !key)
                return;
            std::lock_guard<std::mutex> lock(mod->settingsMutex);
            mod->settings[key] = value ? value : "";
            saveSettings(*mod);
        }

        uint32_t hostStateLoads()
        {
            return ps2x::savestate::loadCount();
        }

        int hostAddPatches(const char *name, const char *description, const char *text, int enabled, int show)
        {
            Mod *mod = t_current;
            if (!mod || !name || !text)
                return -1;
            bool on = enabled != 0;
            const std::string key = "patch." + std::to_string(mod->shown.size());
            if (show)
            {
                // The player's last choice wins over the mod's default.
                const std::string saved = hostGetSetting(key.c_str(), "");
                if (!saved.empty())
                    on = saved == "1";
            }
            const int id = ps2x::pnach::addGroup(mod->name + ": " + name, text, on);
            if (id >= 0)
            {
                mod->ownedPatchGroups.push_back(id);
                if (show)
                    mod->shown.push_back({id, key, name, description ? description : ""});
            }
            return id;
        }

        void hostSetPatchesEnabled(int id, int enabled)
        {
            ps2x::pnach::setGroupEnabled(id, enabled != 0);
            if (Mod *mod = t_current)
                for (const PatchGroup &group : mod->shown)
                    if (group.id == id)
                        hostSetSetting(group.key.c_str(), enabled ? "1" : "0");
        }

        int hostPatchesEnabled(int id)
        {
            return ps2x::pnach::groupEnabled(id) ? 1 : 0;
        }

        void hostSetTab(UrbanModDrawFn draw, void *user)
        {
            if (Mod *mod = t_current)
            {
                mod->draw = draw;
                mod->drawUser = user;
            }
        }

#if defined(URBAN_HAS_GAME_MENU)
        void drawStandalone(Mod &mod, UrbanModDrawFn draw, void *user, const Pcsx2GsUi *ui);
        void drawHudOverlay(Mod &mod, UrbanModHudFn draw, void *user, const Pcsx2GsHudDraw *hud);
#endif

        // SDK v4: a standalone window of the calling mod, toggled by its hotkey (see urban_mod_api.h).
        void hostSetWindow(const char *title, uint32_t hotkeyMods, uint32_t hotkeyKey, UrbanModDrawFn draw, void *user)
        {
            Mod *mod = t_current;
            if (!mod)
                return;
#if defined(URBAN_HAS_GAME_MENU)
            if (!draw)
            {
                ps2x::menu::removeModWindows(mod, title ? title : "");
                return;
            }
            if (!title || !*title)
                return;
            ps2x::menu::setModWindow(mod, mod->name, title, hotkeyMods, hotkeyKey,
                                     [mod, draw, user](const Pcsx2GsUi *ui) { drawStandalone(*mod, draw, user, ui); });
#else
            (void)title;
            (void)hotkeyMods;
            (void)hotkeyKey;
            (void)draw;
            (void)user;
#endif
        }

        // SDK v5: free 2D HUD overlay drawn on the GS thread at every present, underneath the F2 menu and mod windows.
        void hostSetHudOverlay(UrbanModHudFn draw, void *user)
        {
            Mod *mod = t_current;
            if (!mod)
                return;
#if defined(URBAN_HAS_GAME_MENU)
            if (!draw)
            {
                ps2x::menu::removeModHud(mod);
                return;
            }
            ps2x::menu::setModHud(mod, [mod, draw, user](const Pcsx2GsHudDraw *hud)
                                  { drawHudOverlay(*mod, draw, user, hud); });
#else
            (void)draw;
            (void)user;
#endif
        }

        void hostOnFrame(UrbanModFrameFn frame, void *user)
        {
            if (Mod *mod = t_current)
            {
                mod->frame = frame;
                mod->frameUser = user;
            }
        }

        // SDK v5: paths & lifecycle
        const char *hostModDir()
        {
            return t_current ? t_current->modDirUtf8.c_str() : nullptr;
        }

        const char *hostModSettingsDir()
        {
            return t_current ? t_current->settingsDirUtf8.c_str() : nullptr;
        }

        uint32_t hostHotReloadSupported()
        {
            return 1u;
        }

        // Shadow-copy the mod binary to a unique temporary file before loading so the original DLL/.so can be
        // overwritten on disk while the game is running and dlopen/LoadLibrary never reuses a stale handle on reload.
        std::atomic<uint64_t> g_shadowGen{1u};

        std::filesystem::path makeShadowCopy(const Mod &mod, const std::filesystem::path &sourcePath)
        {
            std::error_code ec;
            if (!std::filesystem::is_regular_file(sourcePath, ec))
                return {};
            const std::filesystem::path tempRoot = std::filesystem::temp_directory_path(ec);
            if (ec)
                return {};
            const std::filesystem::path shadowDir = tempRoot / "urban_reign_mods";
            std::filesystem::create_directories(shadowDir, ec);
            if (ec)
                return {};

            std::string safeName;
            safeName.reserve(mod.name.size());
            for (char c : mod.name)
                safeName.push_back(std::isalnum(static_cast<unsigned char>(c)) ? c : '_');
            const uint64_t gen = g_shadowGen.fetch_add(1u, std::memory_order_relaxed);
#if defined(_WIN32)
            const unsigned long pid = static_cast<unsigned long>(GetCurrentProcessId());
            const char *ext = ".dll";
#else
            const unsigned long pid = static_cast<unsigned long>(getpid());
            const char *ext = ".so";
#endif
            const std::filesystem::path shadowPath =
                shadowDir / ("mod_" + safeName + "_" + std::to_string(pid) + "_" + std::to_string(gen) + ext);
            std::filesystem::copy_file(sourcePath, shadowPath, std::filesystem::copy_options::overwrite_existing, ec);
            if (ec)
                return {};
            return shadowPath;
        }

        void removeShadowCopy(Mod &mod)
        {
            if (!mod.loadedLibraryPath.empty() && mod.loadedLibraryPath != mod.sourceLibraryPath)
            {
                std::error_code ec;
                std::filesystem::remove(mod.loadedLibraryPath, ec);
            }
            mod.loadedLibraryPath.clear();
        }

        // The mod's library: mods/<Name>/<Name>.dll on Windows, mods/<Name>/<Name>.so elsewhere.
#if defined(_WIN32)
        constexpr const char *kLibraryExtension = ".dll";

        bool openLibrary(Mod &mod, const std::filesystem::path &path)
        {
            mod.sourceLibraryPath = path;
            std::filesystem::path loadPath = makeShadowCopy(mod, path);
            if (loadPath.empty())
                loadPath = path;
            mod.dll = LoadLibraryW(loadPath.wstring().c_str());
            if (!mod.dll)
            {
                std::cerr << "[mods] " << path.string() << " did not load (error " << GetLastError() << ")" << std::endl;
                if (loadPath != path)
                {
                    std::error_code ec;
                    std::filesystem::remove(loadPath, ec);
                }
                return false;
            }
            mod.loadedLibraryPath = std::move(loadPath);
            return true;
        }

        void *librarySymbol(Mod &mod, const char *name)
        {
            return reinterpret_cast<void *>(GetProcAddress(mod.dll, name));
        }

        void closeLibrary(Mod &mod)
        {
            if (mod.dll)
                FreeLibrary(mod.dll);
            mod.dll = nullptr;
            removeShadowCopy(mod);
        }
#else
        constexpr const char *kLibraryExtension = ".so";

        bool openLibrary(Mod &mod, const std::filesystem::path &path)
        {
            mod.sourceLibraryPath = path;
            std::filesystem::path loadPath = makeShadowCopy(mod, path);
            if (loadPath.empty())
                loadPath = path;
            mod.dll = dlopen(loadPath.c_str(), RTLD_NOW | RTLD_LOCAL);
            if (!mod.dll)
            {
                std::cerr << "[mods] " << path.string() << " did not load (" << dlerror() << ")" << std::endl;
                if (loadPath != path)
                {
                    std::error_code ec;
                    std::filesystem::remove(loadPath, ec);
                }
                return false;
            }
            mod.loadedLibraryPath = std::move(loadPath);
            return true;
        }

        void *librarySymbol(Mod &mod, const char *name)
        {
            return dlsym(mod.dll, name);
        }

        void closeLibrary(Mod &mod)
        {
            if (mod.dll)
                dlclose(mod.dll);
            mod.dll = nullptr;
            removeShadowCopy(mod);
        }

        // The structured exceptions of the Windows build, with signals: while a mod's code runs, a fault on that
        // thread jumps back to guarded(); any other fault goes to the handler that was there before (the crash
        // report, main.cpp).
        thread_local sigjmp_buf *t_guardJump = nullptr;
        struct sigaction g_previousHandlers[NSIG];

        void guardSignal(int signal, siginfo_t *info, void *context)
        {
            if (sigjmp_buf *jump = t_guardJump)
            {
                t_guardJump = nullptr;
                siglongjmp(*jump, signal);
            }
            const struct sigaction &previous = g_previousHandlers[signal];
            if (previous.sa_flags & SA_SIGINFO)
                previous.sa_sigaction(signal, info, context);
            else if (previous.sa_handler != SIG_DFL && previous.sa_handler != SIG_IGN)
                previous.sa_handler(signal);
            else
            {
                std::signal(signal, SIG_DFL);
                std::raise(signal);
            }
        }

        void installGuardHandlers()
        {
            static const bool installed = []
            {
                struct sigaction action{};
                action.sa_sigaction = guardSignal;
                action.sa_flags = SA_SIGINFO | SA_ONSTACK | SA_NODEFER;
                sigemptyset(&action.sa_mask);
                for (const int signal : {SIGSEGV, SIGBUS, SIGILL, SIGFPE})
                    sigaction(signal, &action, &g_previousHandlers[signal]);
                return true;
            }();
            (void)installed;
        }
#endif

        void releaseModControls(Mod *mod); // SDK v5 phase 5B: input capture, time scale, services

        // A crash inside a mod stops that mod, not the game (structured exceptions on Windows, signals elsewhere).
        template <typename Fn>
        bool guarded(Mod &mod, const char *what, Fn &&call)
        {
            const bool wasFailed = mod.failed;
#if defined(_WIN32)
            struct Seh
            {
                static bool run(Fn &call)
                {
                    __try
                    {
                        call();
                        return true;
                    }
                    __except (EXCEPTION_EXECUTE_HANDLER)
                    {
                        return false;
                    }
                }
            };
            if (Seh::run(call))
                return true;
            mod.failed = true;
            if (!wasFailed)
                releaseModControls(&mod);
            std::cerr << "[mod " << mod.name << "] crashed in " << what << "; the mod is stopped" << std::endl;
            return false;
#else
            sigjmp_buf jump;
            sigjmp_buf *const outer = t_guardJump;
            if (sigsetjmp(jump, 1) == 0)
            {
                t_guardJump = &jump;
                call();
                t_guardJump = outer;
                return true;
            }
            t_guardJump = outer;
            mod.failed = true;
            if (!wasFailed)
                releaseModControls(&mod);
            std::cerr << "[mod " << mod.name << "] crashed in " << what << "; the mod is stopped" << std::endl;
            return false;
#endif
        }

        void syncFromContext(const R5900Context &ctx, UrbanGuestRegs &regs)
        {
            for (int i = 0; i < 32; ++i)
            {
                uint64_t lo = 0;
                std::memcpy(&lo, &ctx.r[i], sizeof(lo));
                regs.r[i] = lo;
            }
            regs.r[0] = 0u;
            regs.pc = ctx.pc;
            regs.reserved = 0u;
            regs.hi = ctx.hi;
            regs.lo = ctx.lo;
            std::memcpy(regs.f, ctx.f, sizeof(regs.f));
        }

        void syncToContext(const UrbanGuestRegs &regs, R5900Context &ctx)
        {
            for (int i = 1; i < 32; ++i)
            {
                uint64_t words[2]{};
                std::memcpy(words, &ctx.r[i], sizeof(words));
                words[0] = regs.r[i];
                std::memcpy(&ctx.r[i], words, sizeof(words));
            }
            ctx.r[0] = _mm_setzero_si128();
            ctx.pc = regs.pc;
            ctx.hi = regs.hi;
            ctx.lo = regs.lo;
            std::memcpy(ctx.f, regs.f, sizeof(ctx.f));
        }

        // --- SDK v5 unified per-PC hook trampoline (observers + prioritized replace chain + remove_hook) ---
        struct ObserverEntry
        {
            UrbanHookId id = 0; // 0 = v3 (non-removable via remove_hook), > 0 = v5 handle
            uint64_t seq = 0;
            Mod *mod = nullptr;
            UrbanHookObserverFn fn = nullptr;
            void *user = nullptr;
            std::atomic<bool> removed{false};
        };

        struct ReplaceEntry
        {
            UrbanHookId id = 0; // 0 = v3 (non-removable via remove_hook), > 0 = v5 handle
            uint64_t seq = 0;
            int32_t priority = URBAN_MOD_HOOK_PRIORITY_DEFAULT;
            Mod *mod = nullptr;
            UrbanHookReplaceFn fn = nullptr;
            void *user = nullptr;
            std::atomic<bool> removed{false};
        };

        struct ModHookSlot
        {
            urban::GuestFunction baseFn = nullptr;
            std::vector<std::shared_ptr<ObserverEntry>> observers;
            std::vector<std::shared_ptr<ReplaceEntry>> replaces;
        };

        std::mutex g_hookMutex;
        std::unordered_map<uint32_t, ModHookSlot> g_hookSlots;
        UrbanHookId g_nextHookId = 1;
        uint64_t g_nextHookSeq = 1;

        void modHookTrampoline(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime);

        struct ChainCallContext
        {
            uint8_t *rdram = nullptr;
            R5900Context *ctx = nullptr;
            PS2Runtime *runtime = nullptr;
            UrbanGuestRegs *regs = nullptr;
            const std::vector<std::shared_ptr<ReplaceEntry>> *replaces = nullptr;
            size_t nextIndex = 0;
            urban::GuestFunction baseFn = nullptr;
            bool calledNext = false;
        };

        void invokeReplaceChainFrom(size_t index, uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime,
                                    UrbanGuestRegs *regs, const std::vector<std::shared_ptr<ReplaceEntry>> &replaces,
                                    urban::GuestFunction baseFn);

        void chainCallOriginalTrampoline(void *opaque)
        {
            auto *callCtx = static_cast<ChainCallContext *>(opaque);
            if (!callCtx)
                return;
            callCtx->calledNext = true;
            invokeReplaceChainFrom(callCtx->nextIndex, callCtx->rdram, callCtx->ctx, callCtx->runtime, callCtx->regs,
                                   *callCtx->replaces, callCtx->baseFn);
        }

        void invokeReplaceChainFrom(size_t index, uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime,
                                    UrbanGuestRegs *regs, const std::vector<std::shared_ptr<ReplaceEntry>> &replaces,
                                    urban::GuestFunction baseFn)
        {
            while (index < replaces.size())
            {
                const auto &entry = replaces[index];
                if (entry && !entry->removed.load(std::memory_order_relaxed) && entry->mod && !entry->mod->failed && entry->fn)
                {
                    ChainCallContext subCtx{rdram, ctx, runtime, regs, &replaces, index + 1u, baseFn, false};
                    int handled = 0;
                    const bool ok = guarded(*entry->mod, "replace_function hook", [&]
                    {
                        CurrentMod current(entry->mod);
                        handled = entry->fn(rdram, regs, &chainCallOriginalTrampoline, &subCtx, entry->user);
                    });
                    if (!subCtx.calledNext && (!ok || !handled))
                        invokeReplaceChainFrom(index + 1u, rdram, ctx, runtime, regs, replaces, baseFn);
                    return;
                }
                ++index;
            }
            if (baseFn)
            {
                syncToContext(*regs, *ctx);
                baseFn(rdram, ctx, runtime);
                syncFromContext(*ctx, *regs);
            }
        }

        void modHookTrampoline(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
        {
            urban::GuestFunction baseFn = nullptr;
            std::vector<std::shared_ptr<ObserverEntry>> observers;
            std::vector<std::shared_ptr<ReplaceEntry>> replaces;
            {
                std::lock_guard<std::mutex> lock(g_hookMutex);
                const auto it = g_hookSlots.find(ctx->pc);
                if (it != g_hookSlots.end())
                {
                    baseFn = it->second.baseFn;
                    observers = it->second.observers;
                    replaces = it->second.replaces;
                }
            }
            if (!baseFn)
                return;
            if (observers.empty() && replaces.empty())
            {
                baseFn(rdram, ctx, runtime);
                return;
            }

            UrbanGuestRegs regs{};
            syncFromContext(*ctx, regs);
            ScopedEeContext eeScope(ctx, runtime, &regs);

            for (const auto &obs : observers)
            {
                if (!obs || obs->removed.load(std::memory_order_relaxed) || !obs->mod || obs->mod->failed || !obs->fn)
                    continue;
                guarded(*obs->mod, "observe_function hook", [&]
                {
                    CurrentMod current(obs->mod);
                    obs->fn(rdram, &regs, obs->user);
                });
            }

            invokeReplaceChainFrom(0u, rdram, ctx, runtime, &regs, replaces, baseFn);
            syncToContext(regs, *ctx);
        }

        ModHookSlot *ensureHookSlotLocked(uint32_t guestPc) // g_hookMutex held
        {
            const auto it = g_hookSlots.find(guestPc);
            if (it != g_hookSlots.end())
                return &it->second;
            const urban::GuestFunction baseFn = urban::FunctionHooks::instance().currentSlot(guestPc);
            if (!baseFn)
                return nullptr;
            if (!urban::FunctionHooks::instance().setSlot(guestPc, &modHookTrampoline))
                return nullptr;
            ModHookSlot slot;
            slot.baseFn = baseFn;
            return &g_hookSlots.emplace(guestPc, std::move(slot)).first->second;
        }

        void cleanupEmptySlotLocked(uint32_t guestPc) // g_hookMutex held
        {
            const auto it = g_hookSlots.find(guestPc);
            if (it == g_hookSlots.end())
                return;
            if (!it->second.observers.empty() || !it->second.replaces.empty())
                return;
            if (urban::FunctionHooks::instance().currentSlot(guestPc) == &modHookTrampoline && it->second.baseFn)
            {
                urban::FunctionHooks::instance().setSlot(guestPc, it->second.baseFn);
                g_hookSlots.erase(it);
            }
        }

        UrbanHookId registerObserver(uint32_t guestPc, const char * /*tag*/, UrbanHookObserverFn fn, void *user,
                                     bool withHandle)
        {
            Mod *mod = t_current;
            if (!mod || !fn)
                return 0;
            std::lock_guard<std::mutex> lock(g_hookMutex);
            ModHookSlot *slot = ensureHookSlotLocked(guestPc);
            if (!slot)
                return 0;
            auto entry = std::make_shared<ObserverEntry>();
            entry->id = withHandle ? g_nextHookId++ : 0;
            entry->seq = g_nextHookSeq++;
            entry->mod = mod;
            entry->fn = fn;
            entry->user = user;
            slot->observers.push_back(entry);
            return withHandle ? entry->id : 1;
        }

        UrbanHookId registerReplace(uint32_t guestPc, const char * /*tag*/, UrbanHookReplaceFn fn, void *user,
                                    int32_t priority, bool withHandle)
        {
            Mod *mod = t_current;
            if (!mod || !fn)
                return 0;
            std::lock_guard<std::mutex> lock(g_hookMutex);
            ModHookSlot *slot = ensureHookSlotLocked(guestPc);
            if (!slot)
                return 0;
            auto entry = std::make_shared<ReplaceEntry>();
            entry->id = withHandle ? g_nextHookId++ : 0;
            entry->seq = g_nextHookSeq++;
            entry->priority = priority;
            entry->mod = mod;
            entry->fn = fn;
            entry->user = user;
            slot->replaces.push_back(entry);
            // Higher priority first (outermost); same priority: FIFO (lower seq first).
            std::stable_sort(slot->replaces.begin(), slot->replaces.end(),
                             [](const std::shared_ptr<ReplaceEntry> &a, const std::shared_ptr<ReplaceEntry> &b)
                             {
                                 if (a->priority != b->priority)
                                     return a->priority > b->priority;
                                 return a->seq < b->seq;
                             });
            return withHandle ? entry->id : 1;
        }

        int hostObserveFunction(uint32_t guestPc, const char *tag, UrbanHookObserverFn fn, void *user)
        {
            return registerObserver(guestPc, tag, fn, user, false) != 0 ? 1 : 0;
        }

        int hostReplaceFunction(uint32_t guestPc, const char *tag, UrbanHookReplaceFn fn, void *user)
        {
            return registerReplace(guestPc, tag, fn, user, URBAN_MOD_HOOK_PRIORITY_DEFAULT, false) != 0 ? 1 : 0;
        }

        UrbanHookId hostObserveFunctionEx(uint32_t guestPc, const char *tag, UrbanHookObserverFn fn, void *user)
        {
            return registerObserver(guestPc, tag, fn, user, true);
        }

        UrbanHookId hostReplaceFunctionEx(uint32_t guestPc, const char *tag, UrbanHookReplaceFn fn, void *user,
                                          int32_t priority)
        {
            return registerReplace(guestPc, tag, fn, user, priority, true);
        }

        int hostRemoveHook(UrbanHookId hookId)
        {
            Mod *mod = t_current;
            if (!mod || hookId <= 0)
                return 0;
            std::lock_guard<std::mutex> lock(g_hookMutex);
            for (auto &[pc, slot] : g_hookSlots)
            {
                for (auto it = slot.observers.begin(); it != slot.observers.end(); ++it)
                {
                    if ((*it)->id == hookId && (*it)->mod == mod)
                    {
                        (*it)->removed.store(true, std::memory_order_relaxed);
                        slot.observers.erase(it);
                        cleanupEmptySlotLocked(pc);
                        return 1;
                    }
                }
                for (auto it = slot.replaces.begin(); it != slot.replaces.end(); ++it)
                {
                    if ((*it)->id == hookId && (*it)->mod == mod)
                    {
                        (*it)->removed.store(true, std::memory_order_relaxed);
                        slot.replaces.erase(it);
                        cleanupEmptySlotLocked(pc);
                        return 1;
                    }
                }
            }
            return 0;
        }

        void removeHooksForMod(Mod *mod)
        {
            if (!mod)
                return;
            std::lock_guard<std::mutex> lock(g_hookMutex);
            std::vector<uint32_t> pcs;
            pcs.reserve(g_hookSlots.size());
            for (auto &[pc, slot] : g_hookSlots)
            {
                for (auto it = slot.observers.begin(); it != slot.observers.end();)
                {
                    if ((*it)->mod == mod)
                    {
                        (*it)->removed.store(true, std::memory_order_relaxed);
                        it = slot.observers.erase(it);
                    }
                    else
                        ++it;
                }
                for (auto it = slot.replaces.begin(); it != slot.replaces.end();)
                {
                    if ((*it)->mod == mod)
                    {
                        (*it)->removed.store(true, std::memory_order_relaxed);
                        it = slot.replaces.erase(it);
                    }
                    else
                        ++it;
                }
                if (slot.observers.empty() && slot.replaces.empty())
                    pcs.push_back(pc);
            }
            for (uint32_t pc : pcs)
                cleanupEmptySlotLocked(pc);
        }

        uint32_t hostEeRamSize()
        {
            return PS2_RAM_SIZE;
        }

        uint32_t hostAllocEeRam(uint32_t size, uint32_t align)
        {
            return PS2ExtRamAllocator::instance().allocOwned(t_current, size, align);
        }

        int hostFreeEeRam(uint32_t guestAddr)
        {
            return PS2ExtRamAllocator::instance().free(guestAddr) ? 1 : 0;
        }

        uint32_t hostEeRamFreeBytes()
        {
            return PS2ExtRamAllocator::instance().freeBytes();
        }

        uint32_t hostAfsOverrideCount()
        {
            const auto ov = PS2CdImage::instance().afsOverride();
            return ov ? static_cast<uint32_t>(ov->mountedOverrides().size()) : 0u;
        }

#if defined(URBAN_HAS_GAME_MENU)
        // Build the host's own UrbanModUi v5 table from Pcsx2GsUi (no direct reinterpret_cast).
        UrbanModUi buildModUi(const Pcsx2GsUi *ui)
        {
            UrbanModUi out{};
            if (!ui)
                return out;
            out.version = ui->version >= 5u ? 5u : ui->version;
            out.begin_window = ui->begin_window;
            out.end_window = ui->end_window;
            out.begin_tab_bar = ui->begin_tab_bar;
            out.end_tab_bar = ui->end_tab_bar;
            out.begin_tab = ui->begin_tab;
            out.end_tab = ui->end_tab;
            out.text = ui->text;
            out.text_wrapped = ui->text_wrapped;
            out.text_disabled = ui->text_disabled;
            out.text_colored = ui->text_colored;
            out.heading = ui->heading;
            out.checkbox = ui->checkbox;
            out.button = ui->button;
            out.same_line = ui->same_line;
            out.separator = ui->separator;
            out.spacing = ui->spacing;
            out.begin_child = ui->begin_child;
            out.end_child = ui->end_child;
            out.push_id = ui->push_id;
            out.pop_id = ui->pop_id;
            out.combo = ui->combo;
            out.radio = ui->radio;
            out.small_button = ui->small_button;
            out.separator_text = ui->separator_text;
            out.indent = ui->indent;
            out.unindent = ui->unindent;
            out.set_next_width = ui->set_next_width;
            out.begin_disabled = ui->begin_disabled;
            out.end_disabled = ui->end_disabled;
            if (ui->version >= 5u)
            {
                out.slider_float = ui->slider_float;
                out.slider_int = ui->slider_int;
                out.drag_float = ui->drag_float;
                out.color_edit3 = ui->color_edit3;
                out.color_edit4 = ui->color_edit4;
                out.input_text = ui->input_text;
                out.collapsing_header = ui->collapsing_header;
                out.tree_node = ui->tree_node;
                out.tree_pop = ui->tree_pop;
                out.is_item_hovered = ui->is_item_hovered;
                out.set_tooltip = ui->set_tooltip;
                out.set_item_tooltip = ui->set_item_tooltip;
                out.begin_table = ui->begin_table;
                out.table_setup_column = ui->table_setup_column;
                out.table_headers_row = ui->table_headers_row;
                out.table_next_column = ui->table_next_column;
                out.table_next_row = ui->table_next_row;
                out.end_table = ui->end_table;
                out.push_item_width = ui->push_item_width;
                out.pop_item_width = ui->pop_item_width;
                out.progress_bar = ui->progress_bar;
                out.avail_width = ui->avail_width;
                out.avail_height = ui->avail_height;
                out.wants_text_input = ui->wants_text_input;
            }
            return out;
        }

        UrbanModHudDraw buildModHud(const Pcsx2GsHudDraw *hud)
        {
            UrbanModHudDraw out{};
            if (!hud)
                return out;
            out.version = 5u;
            out.flags = hud->flags;
            out.screen_width = hud->screen_width;
            out.screen_height = hud->screen_height;
            out.ui_scale = hud->ui_scale;
            out.reserved0 = 0.0f;
            out.text = hud->text;
            out.text_width = hud->text_width;
            out.rect_filled = hud->rect_filled;
            out.rect_outline = hud->rect_outline;
            out.line = hud->line;
            out.circle_filled = hud->circle_filled;
            out.circle_outline = hud->circle_outline;
            out.triangle_filled = hud->triangle_filled;
            out.push_clip = hud->push_clip;
            out.pop_clip = hud->pop_clip;
            return out;
        }

        void drawStandalone(Mod &mod, UrbanModDrawFn draw, void *user, const Pcsx2GsUi *ui)
        {
            if (mod.failed)
            {
                ps2x::menu::setModWindowOwnerEnabled(&mod, false);
                return;
            }
            CurrentMod current(&mod);
            const UrbanModUi modUi = buildModUi(ui);
            if (!guarded(mod, "its window", [&] { draw(&modUi, user); }))
                ps2x::menu::setModWindowOwnerEnabled(&mod, false);
        }

        void drawHudOverlay(Mod &mod, UrbanModHudFn draw, void *user, const Pcsx2GsHudDraw *hud)
        {
            if (mod.failed)
            {
                ps2x::menu::setModHudOwnerEnabled(&mod, false);
                return;
            }
            CurrentMod current(&mod);
            const UrbanModHudDraw modHud = buildModHud(hud);
            if (!guarded(mod, "its HUD overlay", [&] { draw(&modHud, user); }))
                ps2x::menu::setModHudOwnerEnabled(&mod, false);
        }

        void drawTab(Mod &mod, const Pcsx2GsUi *ui)
        {
            const bool pt = mod.language == "pt";
            if (!mod.description.empty())
                ui->text_wrapped(mod.description.c_str());
            if (mod.failed)
            {
                ui->text_colored(0xFF4A5AFFu, pt ? "Este mod travou e foi parado (veja o log)." : "This mod crashed and was stopped (see the log).");
                return;
            }
            if (!mod.shown.empty())
            {
                ui->spacing();
                int index = 0;
                for (const PatchGroup &group : mod.shown)
                {
                    ui->push_id(index++);
                    int on = ps2x::pnach::groupEnabled(group.id) ? 1 : 0;
                    if (ui->checkbox(group.name.c_str(), &on))
                    {
                        CurrentMod current(&mod);
                        hostSetPatchesEnabled(group.id, on);
                    }
                    if (!group.description.empty())
                        ui->text_disabled(group.description.c_str());
                    ui->pop_id();
                }
            }
            if (mod.draw)
            {
                ui->separator();
                CurrentMod current(&mod);
                const UrbanModUi modUi = buildModUi(ui);
                guarded(mod, "its tab", [&] { mod.draw(&modUi, mod.drawUser); });
            }
        }
#endif

        // --- SDK v5 phase 5B: input capture, time control, service bus ---
        std::mutex g_controlsMutex;
        std::unordered_map<Mod *, uint32_t> g_captures;

        struct Service
        {
            Mod *owner = nullptr;
            uint32_t version = 0;
            const void *api = nullptr;
        };
        std::mutex g_serviceMutex;
        std::map<std::string, Service> g_services;

        void applyCaptureLocked() // g_controlsMutex held
        {
            uint32_t combined = 0u;
            for (auto it = g_captures.begin(); it != g_captures.end();)
            {
                if (!it->first || it->first->failed || it->second == 0u)
                    it = g_captures.erase(it);
                else
                {
                    combined |= it->second;
                    ++it;
                }
            }
            ps2_host_input::setModCapture(combined);
        }

        // ---- Phase 5C: Post-processing (per-mod layers, resolved per field by priority/registration order) ----
        struct PostProcessLayer
        {
            uint64_t seq = 0u;
            UrbanPostProcessParams params{};
        };
        std::mutex g_postMutex;
        uint64_t g_postSeq = 1u;
        std::unordered_map<Mod *, PostProcessLayer> g_postLayers;

        void recomputePostProcessLocked() // g_postMutex held
        {
            for (auto it = g_postLayers.begin(); it != g_postLayers.end();)
            {
                if (!it->first || it->first->failed || it->second.params.overrides == 0u)
                    it = g_postLayers.erase(it);
                else
                    ++it;
            }

            if (g_postLayers.empty())
            {
                GSPcsx2Backend::SetPostProcess(false, 0u, 1.0f, 1.0f, 1.0f, 1.0f);
                return;
            }

            auto pickBest = [&](uint32_t bit) -> const PostProcessLayer *
            {
                const PostProcessLayer *best = nullptr;
                for (const auto &[m, layer] : g_postLayers)
                {
                    if ((layer.params.overrides & bit) == 0u)
                        continue;
                    if (!best || layer.params.priority > best->params.priority ||
                        (layer.params.priority == best->params.priority && layer.seq > best->seq))
                    {
                        best = &layer;
                    }
                }
                return best;
            };

            uint32_t gsMask = 0u;
            float brightness = 1.0f;
            float contrast = 1.0f;
            float saturation = 1.0f;
            float gamma = 1.0f;

            const PostProcessLayer *expLayer = pickBest(URBAN_POST_OVERRIDE_EXPOSURE);
            const PostProcessLayer *briLayer = pickBest(URBAN_POST_OVERRIDE_BRIGHTNESS);
            if (expLayer || briLayer)
            {
                gsMask |= 1u;
                float b = briLayer ? briLayer->params.brightness : 1.0f;
                if (expLayer && std::isfinite(expLayer->params.exposure))
                    b *= std::pow(2.0f, std::clamp(expLayer->params.exposure, -4.0f, 4.0f));
                brightness = b;
            }
            if (const PostProcessLayer *cLayer = pickBest(URBAN_POST_OVERRIDE_CONTRAST))
            {
                gsMask |= 2u;
                contrast = cLayer->params.contrast;
            }
            if (const PostProcessLayer *sLayer = pickBest(URBAN_POST_OVERRIDE_SATURATION))
            {
                gsMask |= 4u;
                saturation = sLayer->params.saturation;
            }
            if (const PostProcessLayer *gLayer = pickBest(URBAN_POST_OVERRIDE_GAMMA))
            {
                gsMask |= 8u;
                gamma = gLayer->params.gamma;
            }

            GSPcsx2Backend::SetPostProcess(gsMask != 0u, gsMask, brightness, contrast, saturation, gamma);
        }

        int hostSetPostProcess(const UrbanPostProcessParams *params)
        {
            Mod *mod = t_current;
            if (!mod || mod->failed || !params || params->size < sizeof(UrbanPostProcessParams))
                return 0;
            {
                std::lock_guard<std::mutex> lock(g_postMutex);
                PostProcessLayer &layer = g_postLayers[mod];
                layer.seq = g_postSeq++;
                layer.params = *params;
                layer.params.lut_path = nullptr; // do not retain caller pointer
                recomputePostProcessLocked();
            }
            return GSPcsx2Backend::Active() ? 1 : 0;
        }

        void hostResetPostProcess()
        {
            Mod *mod = t_current;
            if (!mod)
                return;
            std::lock_guard<std::mutex> lock(g_postMutex);
            if (g_postLayers.erase(mod) > 0u)
                recomputePostProcessLocked();
        }

        // ---- Phase 5C: Runtime AFS overrides ----
        struct RuntimeAfsKey
        {
            uint32_t archiveId = 0;
            uint32_t fileIndex = 0;
            bool operator<(const RuntimeAfsKey &o) const
            {
                return archiveId != o.archiveId ? archiveId < o.archiveId : fileIndex < o.fileIndex;
            }
        };
        struct RuntimeAfsRecord
        {
            Mod *owner = nullptr;
            std::filesystem::path hostPath;
        };
        std::mutex g_afsMutex;
        std::vector<std::filesystem::path> g_afsOverrideRoots;
        std::map<RuntimeAfsKey, RuntimeAfsRecord> g_runtimeAfsOverrides;

        void rebuildAfsOverrideLocked(const std::vector<RuntimeAfsKey> &touchedKeys) // g_afsMutex held
        {
            PS2CdImage &img = PS2CdImage::instance();
            if (!img.isOpen())
                return;

            std::vector<PS2AfsOverride::RuntimeEntry> entries;
            entries.reserve(g_runtimeAfsOverrides.size());
            for (const auto &[key, rec] : g_runtimeAfsOverrides)
            {
                if (rec.owner && !rec.owner->failed)
                    entries.push_back(PS2AfsOverride::RuntimeEntry{key.archiveId, key.fileIndex, rec.hostPath});
            }

            std::shared_ptr<PS2AfsOverride> layer = PS2AfsOverride::mountWithRuntime(img, g_afsOverrideRoots, entries);
            img.setAfsOverride(layer);

            if (g_rdram)
            {
                for (const RuntimeAfsKey &key : touchedKeys)
                {
                    PS2AfsOverride::EntryInfo info{};
                    if (PS2AfsOverride::getEntryInfo(img, key.archiveId, key.fileIndex, info))
                    {
                        PS2AfsOverride::patchUrbanFnccEntry(g_rdram, kRamSize, key.archiveId, key.fileIndex, info.currentSize);
                    }
                }
            }
        }

        int hostRegisterAfsOverride(uint32_t afsArchiveId, uint32_t fileIndex, const char *hostPath)
        {
            Mod *mod = t_current;
            if (!mod || mod->failed || !hostPath || !*hostPath)
                return 0;
            if (afsArchiveId != URBAN_AFS_DVD000 && afsArchiveId != URBAN_AFS_DVD001)
                return 0;

            std::filesystem::path resolved(hostPath);
            if (resolved.is_relative() && !mod->modDirUtf8.empty())
                resolved = std::filesystem::path(mod->modDirUtf8) / resolved;

            std::error_code ec;
            if (!std::filesystem::is_regular_file(resolved, ec))
                return 0;

            PS2CdImage &img = PS2CdImage::instance();
            if (!img.isOpen())
                return 0;

            PS2AfsOverride::EntryInfo check{};
            if (!PS2AfsOverride::getEntryInfo(img, afsArchiveId, fileIndex, check))
                return 0;

            std::lock_guard<std::mutex> lock(g_afsMutex);
            const RuntimeAfsKey key{afsArchiveId, fileIndex};
            g_runtimeAfsOverrides[key] = RuntimeAfsRecord{mod, std::move(resolved)};
            rebuildAfsOverrideLocked({key});
            return 1;
        }

        int hostClearAfsOverride(uint32_t afsArchiveId, uint32_t fileIndex)
        {
            Mod *mod = t_current;
            if (!mod)
                return 0;
            std::lock_guard<std::mutex> lock(g_afsMutex);
            const RuntimeAfsKey key{afsArchiveId, fileIndex};
            const auto it = g_runtimeAfsOverrides.find(key);
            if (it == g_runtimeAfsOverrides.end() || it->second.owner != mod)
                return 0;
            g_runtimeAfsOverrides.erase(it);
            rebuildAfsOverrideLocked({key});
            return 1;
        }

        int hostGetAfsEntryInfo(uint32_t afsArchiveId, uint32_t fileIndex, UrbanAfsEntryInfo *info)
        {
            if (!info || info->size < sizeof(UrbanAfsEntryInfo))
                return 0;
            PS2AfsOverride::EntryInfo raw{};
            if (!PS2AfsOverride::getEntryInfo(PS2CdImage::instance(), afsArchiveId, fileIndex, raw))
                return 0;
            const uint32_t callerSize = info->size;
            *info = UrbanAfsEntryInfo{};
            info->size = callerSize;
            info->archive_id = raw.archiveId;
            info->file_index = raw.fileIndex;
            info->original_size = raw.originalSize;
            info->current_size = raw.currentSize;
            info->overridden = raw.overridden ? 1u : 0u;
            info->runtime = raw.runtime ? 1u : 0u;
            const size_t n = std::min(raw.name.size(), sizeof(info->name) - 1u);
            if (n > 0u)
                std::memcpy(info->name, raw.name.data(), n);
            info->name[n] = '\0';
            return 1;
        }

        int32_t hostReadAfsEntry(uint32_t afsArchiveId, uint32_t fileIndex, uint32_t offset, void *out, uint32_t capacity)
        {
            return PS2AfsOverride::readEntry(PS2CdImage::instance(), afsArchiveId, fileIndex, offset, out, capacity);
        }

        void clearRuntimeAfsForMod(Mod *mod)
        {
            if (!mod)
                return;
            std::lock_guard<std::mutex> lock(g_afsMutex);
            std::vector<RuntimeAfsKey> removed;
            for (auto it = g_runtimeAfsOverrides.begin(); it != g_runtimeAfsOverrides.end();)
            {
                if (it->second.owner == mod)
                {
                    removed.push_back(it->first);
                    it = g_runtimeAfsOverrides.erase(it);
                }
                else
                {
                    ++it;
                }
            }
            if (!removed.empty())
                rebuildAfsOverrideLocked(removed);
        }

        // ---- Phase 5C: call_guest_function & 128-bit / VU0 extended registers ----
        int hostCallGuestFunction(uint32_t guestPc, UrbanGuestRegs *regs, uint32_t flags)
        {
            Mod *mod = t_current;
            if (!mod || mod->failed || !regs || !t_eeCtx || !t_eeRuntime || !g_rdram)
                return 0;
            constexpr int kMaxGuestCallDepth = 8;
            if (t_guestCallDepth >= kMaxGuestCallDepth)
                return 0;
            if (!t_eeRuntime->hasFunction(guestPc))
                return 0;

            constexpr uint32_t kModCallSentinel = 0xFFFFFFF0u;
            const R5900Context savedCtx = *t_eeCtx;
            UrbanGuestRegs *const savedHookRegs = t_eeHookRegs;
            const uint32_t expectedReturnPc = (flags & URBAN_CALL_KEEP_RA) ? static_cast<uint32_t>(regs->r[31]) : kModCallSentinel;

            syncToContext(*regs, *t_eeCtx);
            t_eeCtx->pc = guestPc;
            if (!(flags & URBAN_CALL_KEEP_RA))
            {
                const int64_t sextSentinel = static_cast<int64_t>(static_cast<int32_t>(kModCallSentinel));
                t_eeCtx->r[31] = _mm_set_epi64x(0, sextSentinel);
            }

            ++t_guestCallDepth;
            t_eeHookRegs = nullptr;

            bool completed = false;
            const bool noCrash = guarded(*mod, "call_guest_function", [&]
            {
                constexpr uint32_t kMaxHops = 4096u;
                for (uint32_t hop = 0u; hop < kMaxHops; ++hop)
                {
                    if (t_eeCtx->pc == expectedReturnPc)
                    {
                        completed = true;
                        break;
                    }
                    if (t_eeRuntime->isStopRequested() || !t_eeRuntime->hasFunction(t_eeCtx->pc))
                        break;
                    const PS2Runtime::RecompiledFunction fn = t_eeRuntime->lookupFunction(t_eeCtx->pc);
                    if (!fn)
                        break;
                    fn(g_rdram, t_eeCtx, t_eeRuntime);
                    if (t_eeCtx->pc == expectedReturnPc)
                    {
                        completed = true;
                        break;
                    }
                }
            });

            if (noCrash && completed)
                syncFromContext(*t_eeCtx, *regs);

            *t_eeCtx = savedCtx;
            t_eeHookRegs = savedHookRegs;
            --t_guestCallDepth;
            return (noCrash && completed) ? 1 : 0;
        }

        int hostGetGuestRegsEx(UrbanGuestRegsEx *out)
        {
            if (!out || out->size < sizeof(UrbanGuestRegsEx) || !t_eeCtx)
                return 0;
            const uint32_t callerSize = out->size;
            *out = UrbanGuestRegsEx{};
            out->size = callerSize;
            out->version = 5u;

            for (int i = 0; i < 32; ++i)
                _mm_storeu_si128(reinterpret_cast<__m128i *>(out->r[i]), t_eeCtx->r[i]);
            out->pc = t_eeCtx->pc;
            out->sa = t_eeCtx->sa;
            out->hi = t_eeCtx->hi;
            out->lo = t_eeCtx->lo;
            out->hi1 = t_eeCtx->hi1;
            out->lo1 = t_eeCtx->lo1;
            std::memcpy(out->f, t_eeCtx->f, sizeof(out->f));
            out->fcr31 = t_eeCtx->fcr31;

            for (int i = 0; i < 32; ++i)
                _mm_storeu_ps(out->vu0_vf[i], t_eeCtx->vu0_vf[i]);
            std::memcpy(out->vu0_vi, t_eeCtx->vi, sizeof(out->vu0_vi));
            _mm_storeu_ps(out->vu0_acc, t_eeCtx->vu0_acc);
            out->vu0_q = t_eeCtx->vu0_q;
            out->vu0_i = t_eeCtx->vu0_i;
            out->vu0_p = t_eeCtx->vu0_p;
            out->vu0_mac_flags = t_eeCtx->vu0_mac_flags;
            out->vu0_clip_flags = t_eeCtx->vu0_clip_flags;
            out->vu0_status = t_eeCtx->vu0_status;

            // Inside a hook, include pending edits made to the hook's UrbanGuestRegs view.
            if (t_eeHookRegs)
            {
                for (int i = 1; i < 32; ++i)
                    out->r[i][0] = t_eeHookRegs->r[i];
                out->pc = t_eeHookRegs->pc;
                out->hi = t_eeHookRegs->hi;
                out->lo = t_eeHookRegs->lo;
                std::memcpy(out->f, t_eeHookRegs->f, sizeof(out->f));
            }
            return 1;
        }

        int hostSetGuestRegsEx(const UrbanGuestRegsEx *in, uint32_t mask)
        {
            if (!in || in->size < sizeof(UrbanGuestRegsEx) || !t_eeCtx)
                return 0;

            if (mask & URBAN_REGS_WRITE_GPR)
            {
                for (int i = 1; i < 32; ++i)
                {
                    t_eeCtx->r[i] = _mm_loadu_si128(reinterpret_cast<const __m128i *>(in->r[i]));
                    if (t_eeHookRegs)
                        t_eeHookRegs->r[i] = in->r[i][0];
                }
                t_eeCtx->pc = in->pc;
                t_eeCtx->sa = in->sa;
                t_eeCtx->hi = in->hi;
                t_eeCtx->lo = in->lo;
                t_eeCtx->hi1 = in->hi1;
                t_eeCtx->lo1 = in->lo1;
                if (t_eeHookRegs)
                {
                    t_eeHookRegs->pc = in->pc;
                    t_eeHookRegs->hi = in->hi;
                    t_eeHookRegs->lo = in->lo;
                }
            }

            if (mask & URBAN_REGS_WRITE_FPU)
            {
                std::memcpy(t_eeCtx->f, in->f, sizeof(t_eeCtx->f));
                t_eeCtx->fcr31 = in->fcr31;
                if (t_eeHookRegs)
                    std::memcpy(t_eeHookRegs->f, in->f, sizeof(t_eeHookRegs->f));
            }

            if (mask & URBAN_REGS_WRITE_VU0)
            {
                for (int i = 1; i < 32; ++i)
                    t_eeCtx->vu0_vf[i] = _mm_loadu_ps(in->vu0_vf[i]);
                for (int i = 1; i < 16; ++i)
                    t_eeCtx->vi[i] = in->vu0_vi[i];
                t_eeCtx->vu0_acc = _mm_loadu_ps(in->vu0_acc);
                t_eeCtx->vu0_q = in->vu0_q;
                t_eeCtx->vu0_i = in->vu0_i;
                t_eeCtx->vu0_p = in->vu0_p;
                t_eeCtx->vu0_mac_flags = in->vu0_mac_flags;
                t_eeCtx->vu0_clip_flags = in->vu0_clip_flags;
                t_eeCtx->vu0_status = static_cast<uint16_t>(in->vu0_status);
            }
            return 1;
        }

        int hostReadVu0Vf(uint32_t index, float outXyzw[4])
        {
            if (!t_eeCtx || !outXyzw || index >= 32u)
                return 0;
            _mm_storeu_ps(outXyzw, t_eeCtx->vu0_vf[index]);
            return 1;
        }

        int hostWriteVu0Vf(uint32_t index, const float xyzw[4])
        {
            if (!t_eeCtx || !xyzw || index >= 32u)
                return 0;
            if (index > 0u) // vf0 is hardwired (0, 0, 0, 1) on PS2 VU0
                t_eeCtx->vu0_vf[index] = _mm_loadu_ps(xyzw);
            return 1;
        }

        void releaseModControls(Mod *mod)
        {
            if (!mod)
                return;
            {
                std::lock_guard<std::mutex> lock(g_controlsMutex);
                g_captures.erase(mod);
                applyCaptureLocked();
            }
            ps2x::modtime::clearOwner(mod);
            {
                std::lock_guard<std::mutex> lock(g_serviceMutex);
                for (auto it = g_services.begin(); it != g_services.end();)
                {
                    if (it->second.owner == mod)
                        it = g_services.erase(it);
                    else
                        ++it;
                }
            }
            {
                std::lock_guard<std::mutex> lock(g_postMutex);
                if (g_postLayers.erase(mod) > 0u)
                    recomputePostProcessLocked();
            }
            clearRuntimeAfsForMod(mod);
            PS2ExtRamAllocator::instance().freeByOwner(mod);
            ps2x::pnach::removeFrameHooksByOwner(mod);
            for (int groupId : mod->ownedPatchGroups)
                ps2x::pnach::removeGroup(groupId);
            mod->ownedPatchGroups.clear();
            mod->shown.clear();
        }

        int hostGetPadState(int player, UrbanPadState *out)
        {
            if (!out || player < 0 || player > 7 || out->size < sizeof(UrbanPadState))
                return 0;
            ps2_host_input::ModPadSnapshot snap;
            if (!ps2_host_input::modPadSnapshot(static_cast<uint32_t>(player), snap))
                return 0;
            const uint32_t size = out->size;
            *out = UrbanPadState{};
            out->size = size;
            out->connected = snap.physical.connected ? 1u : 0u;
            out->buttons = snap.physical.buttons;
            out->pressed = snap.pressed;
            out->released = snap.released;
            out->game_buttons = snap.game.buttons;
            out->left_x = snap.physical.leftX;
            out->left_y = snap.physical.leftY;
            out->right_x = snap.physical.rightX;
            out->right_y = snap.physical.rightY;
            for (size_t i = 0; i < 12u && i < snap.physical.pressure.size(); ++i)
                out->pressure[i] = snap.physical.pressure[i];
            return 1;
        }

        int hostIsKeyDown(uint32_t key)
        {
            return ps2_host_input::modKeyDown(key) ? 1 : 0;
        }

        int hostIsKeyPressed(uint32_t key)
        {
            return ps2_host_input::modKeyPressed(key) ? 1 : 0;
        }

        int hostGetMouseState(UrbanMouseState *out)
        {
            if (!out || out->size < sizeof(UrbanMouseState))
                return 0;
            const ps2_host_input::ModMouseSnapshot snap = ps2_host_input::modMouseSnapshot();
            const uint32_t size = out->size;
            *out = UrbanMouseState{};
            out->size = size;
            out->buttons = snap.buttons;
            out->pressed = snap.pressed;
            out->released = snap.released;
            out->x = snap.x;
            out->y = snap.y;
            out->wheel = snap.wheel;
            out->captured_by_game = snap.capturedByGame ? 1 : 0;
            return 1;
        }

        void hostSetInputCapture(uint32_t flags)
        {
            Mod *mod = t_current;
            if (!mod)
                return;
            std::lock_guard<std::mutex> lock(g_controlsMutex);
            if (flags == 0u || mod->failed)
                g_captures.erase(mod);
            else
                g_captures[mod] = flags & (URBAN_INPUT_CAPTURE_PAD | URBAN_INPUT_CAPTURE_KEYBOARD | URBAN_INPUT_CAPTURE_MOUSE);
            applyCaptureLocked();
        }

        uint32_t hostInputCapture()
        {
            uint32_t flags = ps2_host_input::modCapture();
            if (ps2x::menu::isOpen())
                flags |= URBAN_INPUT_CAPTURE_PAD | URBAN_INPUT_CAPTURE_KEYBOARD | URBAN_INPUT_CAPTURE_MOUSE;
            return flags;
        }

        void hostSetTimeScale(float scale)
        {
            Mod *mod = t_current;
            if (!mod || mod->failed)
                return;
            ps2x::modtime::setScale(mod, scale);
        }

        float hostTimeScale()
        {
            return ps2x::modtime::effectiveScale();
        }

        void hostRequestFrameStep(uint32_t frames)
        {
            ps2x::modtime::requestFrameStep(frames);
        }

        uint64_t hostFrameCounter()
        {
            return ps2x::modtime::frameCounter();
        }

        int hostIsModLoaded(const char *name)
        {
            if (!name || !*name)
                return 0;
            const auto lower = [](std::string text)
            {
                for (char &c : text)
                    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                return text;
            };
            const std::string want = lower(name);
            for (const auto &mod : g_mods)
                if (mod && !mod->failed && lower(mod->name) == want)
                    return 1;
            return 0;
        }

        int hostRegisterService(const char *name, uint32_t version, const void *api)
        {
            Mod *mod = t_current;
            if (!mod || !name || !*name || !api)
                return 0;
            std::lock_guard<std::mutex> lock(g_serviceMutex);
            const auto it = g_services.find(name);
            if (it != g_services.end() && it->second.owner != mod)
                return 0;
            g_services[name] = Service{mod, version, api};
            return 1;
        }

        int hostUnregisterService(const char *name)
        {
            Mod *mod = t_current;
            if (!mod || !name)
                return 0;
            std::lock_guard<std::mutex> lock(g_serviceMutex);
            const auto it = g_services.find(name);
            if (it == g_services.end() || it->second.owner != mod)
                return 0;
            g_services.erase(it);
            return 1;
        }

        const void *hostGetService(const char *name, uint32_t minVersion)
        {
            if (!name)
                return nullptr;
            std::lock_guard<std::mutex> lock(g_serviceMutex);
            const auto it = g_services.find(name);
            if (it == g_services.end() || it->second.version < minVersion)
                return nullptr;
            if (it->second.owner && it->second.owner->failed)
                return nullptr;
            return it->second.api;
        }

        UrbanModHost buildHostTable(Mod &mod)
        {
            UrbanModHost host{};
            host.version = URBAN_MOD_API_VERSION;
            host.mod_name = mod.name.c_str();
            host.language = mod.language.c_str();
            host.log = hostLog;
            host.read = hostRead;
            host.write = hostWrite;
            host.add_patches = hostAddPatches;
            host.set_patches_enabled = hostSetPatchesEnabled;
            host.patches_enabled = hostPatchesEnabled;
            host.set_tab = hostSetTab;
            host.on_frame = hostOnFrame;
            host.get_setting = hostGetSetting;
            host.set_setting = hostSetSetting;
            // v2
            host.state_loads = hostStateLoads;
            // v3
            host.observe_function = hostObserveFunction;
            host.replace_function = hostReplaceFunction;
            host.ee_ram_size = hostEeRamSize;
            host.alloc_ee_ram = hostAllocEeRam;
            host.free_ee_ram = hostFreeEeRam;
            host.ee_ram_free_bytes = hostEeRamFreeBytes;
            host.afs_override_count = hostAfsOverrideCount;
            // v4
            host.set_window = hostSetWindow;
            // v5 Phase 5A (future 5B/5C pointers stay nullptr until implemented)
            host.mod_dir = hostModDir;
            host.mod_settings_dir = hostModSettingsDir;
            host.hot_reload_supported = hostHotReloadSupported;
            host.observe_function_ex = hostObserveFunctionEx;
            host.replace_function_ex = hostReplaceFunctionEx;
            host.remove_hook = hostRemoveHook;
            host.set_hud_overlay = hostSetHudOverlay;
            // v5 Phase 5B
            host.is_mod_loaded = hostIsModLoaded;
            host.register_service = hostRegisterService;
            host.unregister_service = hostUnregisterService;
            host.get_service = hostGetService;
            host.get_pad_state = hostGetPadState;
            host.is_key_down = hostIsKeyDown;
            host.is_key_pressed = hostIsKeyPressed;
            host.get_mouse_state = hostGetMouseState;
            host.set_input_capture = hostSetInputCapture;
            host.input_capture = hostInputCapture;
            host.set_time_scale = hostSetTimeScale;
            host.time_scale = hostTimeScale;
            host.request_frame_step = hostRequestFrameStep;
            host.frame_counter = hostFrameCounter;
            // v5 Phase 5C
            host.set_post_process = hostSetPostProcess;
            host.reset_post_process = hostResetPostProcess;
            host.register_afs_override = hostRegisterAfsOverride;
            host.clear_afs_override = hostClearAfsOverride;
            host.get_afs_entry_info = hostGetAfsEntryInfo;
            host.read_afs_entry = hostReadAfsEntry;
            host.call_guest_function = hostCallGuestFunction;
            host.get_guest_regs_ex = hostGetGuestRegsEx;
            host.set_guest_regs_ex = hostSetGuestRegsEx;
            host.read_vu0_vf = hostReadVu0Vf;
            host.write_vu0_vf = hostWriteVu0Vf;
            return host;
        }
    }

    size_t loadAll(const std::vector<std::filesystem::path> &modsDirs, const std::string &dlls, const std::string &language,
                   uint8_t *rdram)
    {
#if !defined(_WIN32)
        installGuardHandlers();
#endif
        g_rdram = rdram;
        std::istringstream list(dlls);
        std::string name;
        while (std::getline(list, name, ';'))
        {
            name.erase(0, name.find_first_not_of(" \t"));
            name.erase(name.find_last_not_of(" \t") + 1);
            if (name.empty())
                continue;
            std::filesystem::path folder = modsDirs.empty() ? std::filesystem::path(name) : modsDirs.front() / name;
            for (const std::filesystem::path &dir : modsDirs)
            {
                std::error_code error;
                if (std::filesystem::is_directory(dir / name, error))
                {
                    folder = dir / name;
                    break;
                }
            }
            const std::filesystem::path dllPath = folder / (name + kLibraryExtension);
            auto mod = std::make_unique<Mod>();
            mod->name = name;
            mod->language = language;
            mod->modDirUtf8 = canonicalUtf8(folder);
            // The mod's options are the player's: in the first folder (the user's mods), even for a mod installed with
            // the game in a read-only folder.
            const std::filesystem::path settingsDir = modsDirs.empty() ? folder : modsDirs.front() / name;
            mod->settingsDirUtf8 = canonicalUtf8(settingsDir);
            mod->settingsPath = settingsDir / "settings.ini";
            {
                std::ifstream json(folder / "mod.json");
                std::stringstream text;
                text << json.rdbuf();
                mod->description = jsonString(text.str(), language == "pt" ? "description_pt" : "description");
                if (mod->description.empty())
                    mod->description = jsonString(text.str(), "description");
            }
            loadSettings(*mod);
            if (!openLibrary(*mod, dllPath))
                continue;
            const auto init = reinterpret_cast<int (*)(const UrbanModHost *)>(librarySymbol(*mod, "urban_mod_init"));
            if (!init)
            {
                std::cerr << "[mods] " << name << ": no urban_mod_init export" << std::endl;
                closeLibrary(*mod);
                continue;
            }
            mod->shutdownFn = reinterpret_cast<UrbanModShutdownFn>(librarySymbol(*mod, "urban_mod_shutdown"));
            mod->host = buildHostTable(*mod);
            int kept = 0;
            {
                CurrentMod current(mod.get());
                guarded(*mod, "urban_mod_init", [&] { kept = init(&mod->host); });
            }
            if (!kept)
            {
                std::cerr << "[mods] " << name << " declined to load" << std::endl;
                removeHooksForMod(mod.get());
                releaseModControls(mod.get());
#if defined(URBAN_HAS_GAME_MENU)
                ps2x::menu::removeModHud(mod.get());
                ps2x::menu::removeModWindows(mod.get(), ""); // windows it registered before declining
#endif
                closeLibrary(*mod);
                continue;
            }
            std::cerr << "[mods] " << name << " loaded (" << mod->shown.size() << " patch option(s)"
                      << (mod->draw ? ", own tab" : "") << (mod->frame ? ", frame code" : "")
                      << (mod->shutdownFn ? ", shutdown" : "") << ")" << std::endl;
            Mod *raw = mod.get();
#if defined(URBAN_HAS_GAME_MENU)
            ps2x::menu::addPanel(name, [raw](const Pcsx2GsUi *ui) { drawTab(*raw, ui); });
#endif
            if (raw->frame)
                ps2x::pnach::addFrameHookOwned(raw, [raw]
                {
                    if (raw->failed)
                        return;
                    PS2Runtime *rt = urban::FunctionHooks::instance().runtime();
                    R5900Context *ctx = rt ? &rt->cpu() : nullptr;
                    ScopedEeContext eeScope(ctx, rt, nullptr);
                    CurrentMod current(raw);
                    guarded(*raw, "its frame code", [raw] { raw->frame(raw->frameUser); });
                });
            g_mods.push_back(std::move(mod));
        }
        return g_mods.size();
    }

    void setAfsOverrideRoots(std::vector<std::filesystem::path> roots)
    {
        std::lock_guard<std::mutex> lock(g_afsMutex);
        g_afsOverrideRoots = std::move(roots);
    }

    namespace
    {
        bool reloadOneMod(Mod &mod)
        {
            // 1. Graceful shutdown callback on MAIN thread at safe point.
            if (mod.shutdownFn && !mod.failed)
            {
                CurrentMod current(&mod);
                guarded(mod, "urban_mod_shutdown", [&mod] { mod.shutdownFn(); });
            }

            // 2. Complete automatic teardown of all mod-owned resources.
            removeHooksForMod(&mod);
            releaseModControls(&mod);
#if defined(URBAN_HAS_GAME_MENU)
            ps2x::menu::removeModHud(&mod);
            ps2x::menu::removeModWindows(&mod, "");
            ps2x::menu::removePanel(mod.name);
#endif
            mod.draw = nullptr;
            mod.drawUser = nullptr;
            mod.frame = nullptr;
            mod.frameUser = nullptr;
            mod.shutdownFn = nullptr;
            closeLibrary(mod);

            // 3. Reload settings & open fresh shadow copy of the library.
            {
                std::lock_guard<std::mutex> lock(mod.settingsMutex);
                mod.settings.clear();
            }
            loadSettings(mod);
            mod.failed = false;

            const std::filesystem::path srcPath = mod.sourceLibraryPath;
            if (!openLibrary(mod, srcPath))
            {
                mod.failed = true;
                return false;
            }
            const auto init = reinterpret_cast<int (*)(const UrbanModHost *)>(librarySymbol(mod, "urban_mod_init"));
            if (!init)
            {
                std::cerr << "[mods] " << mod.name << ": no urban_mod_init export on reload" << std::endl;
                closeLibrary(mod);
                mod.failed = true;
                return false;
            }
            mod.shutdownFn = reinterpret_cast<UrbanModShutdownFn>(librarySymbol(mod, "urban_mod_shutdown"));
            mod.host = buildHostTable(mod);

            int kept = 0;
            {
                CurrentMod current(&mod);
                guarded(mod, "urban_mod_init", [&] { kept = init(&mod.host); });
            }
            if (!kept || mod.failed)
            {
                std::cerr << "[mods] " << mod.name << " declined to reload" << std::endl;
                removeHooksForMod(&mod);
                releaseModControls(&mod);
#if defined(URBAN_HAS_GAME_MENU)
                ps2x::menu::removeModHud(&mod);
                ps2x::menu::removeModWindows(&mod, "");
#endif
                closeLibrary(mod);
                mod.failed = true;
                return false;
            }

            Mod *raw = &mod;
#if defined(URBAN_HAS_GAME_MENU)
            ps2x::menu::addPanel(mod.name, [raw](const Pcsx2GsUi *ui) { drawTab(*raw, ui); });
#endif
            if (raw->frame)
            {
                ps2x::pnach::addFrameHookOwned(raw, [raw]
                {
                    if (raw->failed)
                        return;
                    PS2Runtime *rt = urban::FunctionHooks::instance().runtime();
                    R5900Context *ctx = rt ? &rt->cpu() : nullptr;
                    ScopedEeContext eeScope(ctx, rt, nullptr);
                    CurrentMod current(raw);
                    guarded(*raw, "its frame code", [raw] { raw->frame(raw->frameUser); });
                });
            }
            std::cerr << "[mods] " << mod.name << " hot-reloaded" << std::endl;
            return true;
        }
    }

    bool reloadMod(const std::string &name)
    {
        if (name.empty())
            return false;
        const auto toLower = [](std::string text)
        {
            for (char &c : text)
                c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            return text;
        };
        const std::string needle = toLower(name);
        for (auto &mod : g_mods)
        {
            if (mod && toLower(mod->name) == needle)
                return reloadOneMod(*mod);
        }
        return false;
    }

    size_t reloadAll()
    {
        size_t ok = 0u;
        for (auto &mod : g_mods)
        {
            if (mod && reloadOneMod(*mod))
                ++ok;
        }
        return ok;
    }

    void unloadAll()
    {
        for (auto it = g_mods.rbegin(); it != g_mods.rend(); ++it)
        {
            Mod *mod = it->get();
            if (!mod)
                continue;
            if (mod->shutdownFn && !mod->failed)
            {
                CurrentMod current(mod);
                guarded(*mod, "urban_mod_shutdown", [mod] { mod->shutdownFn(); });
            }
            removeHooksForMod(mod);
            releaseModControls(mod);
#if defined(URBAN_HAS_GAME_MENU)
            ps2x::menu::removeModHud(mod);
            ps2x::menu::removeModWindows(mod, "");
            ps2x::menu::removePanel(mod->name);
#endif
            closeLibrary(*mod);
        }
        g_mods.clear();
    }
}
