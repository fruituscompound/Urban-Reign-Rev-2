# Urban Reign PC Fork launcher v0.1

Open-source launcher for the Urban Reign PC Port fork, by **Suco de Fruta/FruitusMaximus**.
It follows the structure of thiagordsfx's launcher (pywebview window, `Urban Reign.exe` next to `game/urban.exe` in a
release) and edits the same files the game reads: `config.ini` and `controls.ini` (PCSX2 format) next to `urban.exe`.

## Tabs

- **Game**: choose your disc image (checks that it is Urban Reign USA and whether it is the original or a modded/Redux
  disc), **Play**, status of the game program, disc image, mods and loose-file overrides, and buttons to open the game,
  mods and overrides folders.
- **Controls**: multitap on port 1 / port 2, controller support switch, Pad 1 to Pad 8, connected yes/no, controller used
  by the player, stick dead zone, vibration and its strength, click-to-rebind (press a key, a mouse button or a gamepad
  button), several bindings per button, and the presets *Default keyboard*, *Default gamepad* and *Reset this player*.
- **Mods**: DLL mods (`mods/<Name>/<Name>.dll`) and `.pnach` patches on/off, plus the fork options *Allow Modded / Redux
  ISOs*, *Enable loose-file overrides* and the overrides folder.
- **Graphics**: all `[Video]` settings of `config.ini`.
- **Setup & Build**: checks Python, Visual Studio C++ tools (or Clang on Linux), CMake, Ninja, the recompiler and the
  generated code; one click installs the Visual Studio Build Tools with winget; **Generate & Build** runs
  `build.py generate` (only when needed) and `build.py build`, with a live log and Cancel.

English by default; **PT-BR** switch at the top right.

## Running

From the repository (the game folder is `build/port/bin` on Windows, `build/linux/bin` on Linux):

    pip install pywebview
    python launcher/urban_launcher.py
    python launcher/urban_launcher.py --browser      (no pywebview: opens in the web browser)

`python build.py` also lists "Launcher: run it from the source" and "Launcher: build Urban Reign.exe".

Packaged: `python build.py launcher` builds `build/launcher/dist/Urban Reign.exe` (PyInstaller, one file), and
`python build.py release` puts it next to `game/` in the release ZIP.

Options: `--game-dir DIR` or `URBAN_LAUNCHER_GAME_DIR=DIR` to choose the folder of `urban.exe`.

## Files

- `urban_launcher.py`: window, browser fallback and the functions the page calls.
- `core.py`: settings files (keeps comments, order and unknown keys), disc image check, mods, folders, build jobs.
- `ui/`: the page (`index.html`, `style.css`, `app.js`, `img/icon.ico`).
- `requirements.txt`: pywebview and PyInstaller, used by `tools/release.py`.
- `test_launcher.py`: `python launcher/test_launcher.py`.

---

# Launcher do fork Urban Reign PC v0.1 (PT-BR)

Launcher open source do fork do Urban Reign PC Port, por **Suco de Fruta/FruitusMaximus**, seguindo a estrutura do
launcher do thiagordsfx. Abas: **Jogo** (imagem do disco, Jogar, status), **Controles** (multitap, pads 1 a 8, vibração,
zona morta, clique para remapear, presets), **Mods** (ligar/desligar mods e patches, ISOs modificadas/Redux, overrides),
**Gráficos** e **Instalação e Build** (verifica as ferramentas, instala o Visual Studio Build Tools e gera/compila com log
ao vivo).

Para abrir a partir do repositório: `pip install pywebview` e `python launcher/urban_launcher.py`.

## Winlator Lite launcher (Tkinter, no WebView2)

`winlator_launcher.py` is a small Tkinter window for Winlator (Wine + Box64 on Android) and low-RAM PCs. It does not use
pywebview or Edge WebView2. Tabs: Game (disc image, PLAY, Apply Winlator Lite Preset), Graphics / Winlator (resolution,
aspect ratio, fullscreen, FXAA, renderer, audio sample memory, Winlator/Box64 notes), Mods (DLL mods, .pnach patches,
Allow Modded / Redux ISOs, loose-file overrides) and Controls (Multitap, players 1-8, presets, bindings). EN / PT-BR.

The preset `winlator/config.winlator.ini` and the guide `winlator/WINLATOR_ANDROID.md` come from the `optimized-android`
branch. Applying the preset keeps your disc image, enabled mods and overrides folder.

Both launchers are built by `.github/workflows/build-launchers.yml` (Actions -> Build launchers (Windows)).
Tests: `python launcher/test_launcher.py` and `python launcher/test_winlator_launcher.py`.
