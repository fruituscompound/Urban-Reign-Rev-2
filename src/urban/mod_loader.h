#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

// DLL mods (modsdk/include/urban_mod_api.h): game\mods\<Name>\<Name>.dll (<Name>.so on Linux), switched on by
// config.ini [Mods] Dlls.
// Each loaded mod gets a tab in the F2 menu ("MODS / PATCHES") with its patch groups and its own options.
namespace urban::modloader
{
    // Loads the mods named in `dlls` ("A;B"), each from the first of modsDirs that has its folder. rdram = the PS2's main
    // memory (32 MB). Call after the ELF is loaded and before the game starts. Returns how many loaded.
    size_t loadAll(const std::vector<std::filesystem::path> &modsDirs, const std::string &dlls, const std::string &language,
                   uint8_t *rdram);

    // Records the startup loose-file AFS override root directories so runtime AFS overrides (SDK v5)
    // preserve them when rebuilding the virtual AFS layer.
    void setAfsOverrideRoots(std::vector<std::filesystem::path> roots);

    // Hot-reloads a single loaded mod by folder name (case-insensitive) on the MAIN thread at a safe point:
    // calls urban_mod_shutdown, tears down all mod resources, unloads the shadow-copied library, reloads from
    // disk, and calls urban_mod_init. Returns true if the mod was found and reloaded successfully.
    bool reloadMod(const std::string &name);

    // Hot-reloads all currently loaded mods. Returns how many reloaded successfully.
    size_t reloadAll();

    // Calls urban_mod_shutdown() (SDK v5) on all loaded mods, removes their hooks/UI/HUD registrations, and unloads
    // their libraries. Call on the main thread after the EE thread has stopped (at app exit).
    void unloadAll();
}
