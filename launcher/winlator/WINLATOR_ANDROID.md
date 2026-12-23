# Winlator / Android: lightweight build (branch `optimized-android`)

By Suco de Fruta/FruitusMaximus.

This branch adds a lightweight build preset, `URBAN_LITE_BUILD`, for running the Windows build of Urban Reign PC
inside **Winlator** (Box64 + Wine + DXVK/Turnip on Android) and on low-RAM / low-end PCs, plus a `config.winlator.ini`
preset. It does not change the normal build: `URBAN_LITE_BUILD` is `OFF` by default.

## 1. Build the lightweight version

```
python build.py build --lite
```

or, the same thing:

```
set URBAN_LITE=1          (Windows cmd)      $env:URBAN_LITE="1"   (PowerShell)      URBAN_LITE=1 python build.py build   (Linux)
python build.py build
```

`python build.py build --no-lite` (or `URBAN_LITE=0`) goes back to the normal build in the same build folder.

What `URBAN_LITE_BUILD=ON` changes:

| Area | Normal build | Lite build |
|---|---|---|
| Build type (`build.py`) | `RelWithDebInfo` (debug info / PDBs) | `Release` (no debug info / PDBs) |
| Generated game code (~10k functions, most of `.text`) | `-O2` / MSVC default `/O2` | compiled for size: `-Os` on Clang/GCC, `/O1` on MSVC |
| Runtime, IOP, VU, GS, port sources, VU1 AOT code | unchanged | unchanged (full speed) |
| ImGui runtime debugger (`URBAN_DEBUG_UI`) | ON | OFF by default |
| FFmpeg MPEG decoder (`URBAN_FFMPEG`, Windows) | ON | OFF by default (the FMVs go through the emulated IPU anyway) |
| Decoded audio sample bank (`m_sampleBank` LRU) | 32 MB | 8 MB (`URBAN_AUDIO_SAMPLE_BANK_MB=<n>` overrides either) |
| Async VIF/GIF spare buffers | GIF 4 x 512 KB, VIF 16 x 256 KB | GIF 2 x 256 KB, VIF 4 x 128 KB |
| Symbols (Clang/GCC) | kept | stripped (`-s`) |

The generated code is compiled with the same flags otherwise (SSE4.1, no strict aliasing, wrapping arithmetic), so
the lite build runs the same game code, only smaller.

On GitHub Actions: **Actions -> Build Urban Reign PC (Windows) -> Run workflow**, tick **lite_winlator**, and download
the artifact. With it on, `config.winlator.ini` and this guide are also added to the release ZIP, in the folder of
`urban.exe`.

## 2. Set up Winlator

1. Copy the release folder (lite `urban.exe`, `pcsx2gs.dll`, the DLLs and `mods\`) into a Winlator container drive.
2. Copy `config.winlator.ini` next to `urban.exe` and rename it to `config.ini`. Set `Iso=` to your ISO
   (a Windows path inside the container, e.g. `Iso=D:\\Urban Reign (USA).iso`).
3. Start `urban.exe` from the container.

Main settings of `config.winlator.ini`: `Renderer=pcsx2` (PCSX2's GS on Direct3D 11, translated by DXVK),
`InternalResolution=1`, `FXAA=0`, `Dithering=0`, `BlendingAccuracy=0`, `AnisotropicFiltering=0`,
`HDTextures=0`, `AllowModdedDisc=1`, `AssetOverrides=1`, `StartFullscreen=1`.

Renderer notes:

- On Windows, `pcsx2gs.dll` contains the **Direct3D 11 and Direct3D 12** devices; the bridge always picks
  **Direct3D 11** (`thirdparty/pcsx2-gs/compat/Bridge.cpp`). There is no Vulkan device in the Windows DLL (Vulkan is
  only built into the Linux `libpcsx2gs.so`). Under Winlator, DX11 goes through DXVK to the phone's Vulkan driver.
- `Renderer=native` is the port's own GS on OpenGL (Windows), drawn through Wine's OpenGL instead of DXVK. It is
  less tested on Winlator; keep `pcsx2`.

## 3. Winlator / Box64 settings (starting points, not yet measured on a phone)

- Graphics driver: **Turnip** (Adreno GPUs) with **DXVK** 2.x. Use a DXVK version that supports the driver.
- Box64 preset: **Performance**. Useful variables if you edit them:
  - `BOX64_DYNAREC=1`
  - `BOX64_DYNAREC_BIGBLOCK=1`
  - `BOX64_DYNAREC_STRONGMEM=0` (try `1` only if the game hangs or behaves oddly)
  - `BOX64_DYNAREC_CALLRET=1`
- `DXVK_HUD=fps` to see the frame rate.
- Give the container as much RAM as the phone allows; close other apps first.
- If the phone cannot keep 60 FPS, set `URBAN_PROGRESSIVE=0` (interlaced 30 FPS mode) in `config.ini`.

## 4. Native Android (ARM64) - status

There is no native Android build yet. See the audit in the branch notes: the runtime, the port and PCSX2's GS use
x86 SSE/SSE2/SSE4.1 intrinsics, and the generated game code uses `_mm_blendv_ps` (SSE4.1). A native ARM64 APK needs
an SSE-to-NEON translation layer (SIMDe or sse2neon), an Android host window (SDL3 / raylib Android activity), and a
Vulkan GS. Until then, Winlator is the Android path.
