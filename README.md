<div align="center">

# Urban Reign — PC Port

<a id="english"></a>
**English** · [Bahasa Indonesia](#bahasa-indonesia) · [हिन्दी (Hindi)](#hindi) · [Português (Brasil)](#portugues-brasil) ([full PT-BR doc](README.pt-BR.md))

**Urban Reign (PS2) running natively on Windows and Linux: 60 FPS, high resolution, HD textures, up to 8 players.**

![Platform](https://img.shields.io/badge/platform-Windows%20x64-0078D6?logo=windows&logoColor=white)
![Platform](https://img.shields.io/badge/platform-Linux%20x86--64-FCC624?logo=linux&logoColor=black)
![Version](https://img.shields.io/badge/Rev2-v0.1-d9261c)
![Status](https://img.shields.io/badge/status-beta-yellowgreen)
![Based on](https://img.shields.io/badge/based%20on-PS2Recomp-8A2BE2)
![License](https://img.shields.io/badge/license-GPL--3.0-blue)

### [⬇ Download the latest release](../../releases/latest)

</div>

---

> [!IMPORTANT]
> The game is **not included**. You need **your own copy** of Urban Reign for the PS2 (USA, `SLUS-21209`) as a disc
> image (`.iso`).

## What is this?

A PC port of *Urban Reign* made by **static recompilation**: the game's PS2 code was translated into C++ and compiled
as a Windows and Linux program, instead of being emulated. The graphics use PCSX2's renderer (DirectX 11 on Windows,
Vulkan on Linux), so you get high internal resolutions, texture filters and HD texture packs.

This **Rev2 fork** (v0.1) is based on thiagordsfx's original Urban Reign PC Port (version 1.4.1), with additional
changes and packaging by Suco de Fruta/FruitusMaximus.

- 60 FPS (progressive scan), including 8-fighter brawls
- Real widescreen (16:9) and ultrawide (21:9 / custom Hor+ camera) via hybrid decomp overrides, with configurable `FovScale`, `HudUltrawide` (`corners` / `safezone` / `stretch`), and `HudScale` (or the original 4:3)
- **Mod SDK v5** (ABI-compatible with v1–v4): extended ImGui widgets, 2D HUD overlays, chained function hooks, input capture, time-scale / frame-step, inter-mod service bus, post-processing layers, runtime AFS overrides, `call_guest_function`, 128-bit/VU0 registers, and hot-reload
- 1x to 8x internal resolution, FXAA, sharpening, TV shaders
- HD texture packs (PCSX2 format)
- Xbox, PlayStation and other controllers, with vibration; multitap for up to 8 players
- Memory card and save states (F5 / F9)

## Status

<a href="docs/status/details.en.md"><img src="docs/status/map.en.svg" alt="Port status map: Sony SDK library functions and PS2 hardware components, colored by status" width="100%"></a>

Every Sony SDK library the game links and every PS2 hardware component it uses, by status. Click the map for the
details.

## Download and play

### Windows

1. Download the ZIP from the [**latest release**](../../releases/latest) and extract it anywhere.
2. Open **`Urban Reign.exe`**.
3. In the **Game** tab, pick your Urban Reign disc image (`.iso`).
4. Press **PLAY**.

**HD textures (optional):** download the
[Urban Reign Enhanced HD Textures Pack](https://gbatemp.net/threads/urban-reign-enhanced-hd-textures-pack-updated.665094/)
and extract it into the `game\textures` folder (it should end up as `game\textures\SLUS-21209\replacements`).

**Mods:** put mods (a folder with a `.dll`) or PCSX2 `.pnach` patches in `game\mods` and turn them on in the
**Mods** tab; their options are in the in-game menu (**F2**). To make your own: the [mod kit](modsdk/README.md).
The **CoopTool** mod comes with the game (`mods/CoopTool`): Multiplayer with up to 8 fighters (up to 8 humans, the
rest bots, every one for himself or custom teams, Free Mode stages) and Free Mode missions with up to 4 players (number
of enemies, objective, each fighter's character / AI / strength / health, optional partner, enhanced camera with
L3 / R3). Its **How to use** tab explains each part.

### Linux

From the [**latest release**](../../releases/latest), pick one:

- **`.deb`** (Debian, Ubuntu, Mint...): `sudo apt install ./urban-reign_1.4.1_amd64.deb` and open **Urban Reign** from
  the applications menu. Settings, saves and your own mods are in `~/.local/share/urban-reign` (HD textures go in
  `~/.local/share/urban-reign/textures/SLUS-21209`).
- **`.tar.gz`** (any distribution): extract it and run **`urban-reign`**; everything stays in that folder, as with the
  Windows ZIP (`./install-shortcut.sh` adds it to the menu).

Both open the same launcher as on Windows (pick the `.iso` in the **Game** tab and press **PLAY**). The launcher uses
the system's GTK with WebKit; when it is missing it says what to install (`sudo apt install python3-gi
gir1.2-webkit2-4.1`), and `urban-reign --game` starts the game directly. Details in the [Linux guide](docs/LINUX.md).

### Requirements

- **Windows:** Windows 10 or 11, 64-bit, and a DirectX 11 graphics card
- **Linux:** 64-bit with glibc 2.30 or newer (Ubuntu 20.04+, Debian 11+, Fedora, Arch...) and a Vulkan graphics driver;
  the window is X11 (XWayland on Wayland desktops)
- A processor with SSE4.1 (any PC from the last ~12 years)

## Controls

| PS2 | Keyboard |
|---|---|
| ✕ / ○ / □ / △ | ↓ / → / ← / ↑ (arrow keys) |
| Left stick | W A S D |
| L1 / R1 / L2 / R2 | Q / E / 1 / 3 |
| L3 / R3 | F / G |
| START / SELECT | Enter / Tab |

Controllers work out of the box. Buttons, controllers per player and the multitap are set in the **Controls** tab.

| Key | In game |
|---|---|
| F11 | Fullscreen |
| F3 | FPS counter |
| F5 / F9 | Quick save / load state |
| F2 | In-game menu: MODS / PATCHES |
| F4 | Reload the mods (.pnach) |

**Recording with OBS:** use *Window Capture* with **Capture Method: Windows 10 (1903 and up)** (the default
"Automatic"/BitBlt shows a blank window), or *Display Capture*.

## Build from source

For those who want to change the code. You need Windows, Visual Studio 2022 (C++ with CMake), Python 3.10+ and your
disc image.

```bat
git clone <this repository>
cd <repository folder>
:: copy your Urban Reign (USA) .iso into the game\ folder
python build.py
```

The menu walks you through it: **Step 1** generates the game code from your disc, **Step 2** builds (the first time
takes over an hour), **Step 3** plays.

**On Linux** (Clang; the game code compiles in a few minutes):

```sh
sh tools/linux/install_deps.sh   # apt, dnf or pacman (uses sudo)
./build.py
```

`./build.py release` makes the `.tar.gz` and `.deb` packages (needs podman or docker). Everything about Linux:
[`docs/LINUX.md`](docs/LINUX.md).

➡ **Everything else** (repository layout, settings files, how it works, debugging tools, full credits) is in the
[**advanced guide**](docs/ADVANCED.md).

## Credits

- Original PC port by **thiagordsfx** — [GitHub](https://github.com/thiagordsfx) · [YouTube](https://www.youtube.com/@thiagordsfx)
- Rev2 fork and additional changes by **Suco de Fruta/FruitusMaximus**
- [PS2Recomp](https://github.com/ran-j/PS2Recomp) (recompiler and runtime), [PCSX2](https://pcsx2.net/) (GS renderer),
  [Shadow of the Colossus PC port](https://github.com/LightVelox/sotc-vibe-pc),
  [God of War PS2 recomp](https://github.com/KIexster/god-of-war-recomp),
  [Ace Combat 5 static recompilation](https://github.com/sal063/Ace-Combat-5-Static-recompilation) and Michael's
  "Force Progressive Scan" patch. Full list in the [advanced guide](docs/ADVANCED.md#credits-and-license).
- *Urban Reign* © Namco / Paradigm Entertainment. This is a fan project, not affiliated with or endorsed by Bandai
  Namco. No game content is distributed.

The code in this repository is released under the **GPL-3.0** license. See [`LICENSE`](LICENSE).

---

<a id="bahasa-indonesia"></a>

## 🇮🇩 Bahasa Indonesia

> **Catatan penting:** File game **tidak disertakan**. Kamu tetap memerlukan salinan disc image (`.iso`) *Urban Reign* PS2 (USA, `SLUS-21209`) milikmu sendiri.

### Tentang Proyek Ini

Ini adalah **fork PC port native** dari *Urban Reign* (game legendaris anak **Rental PS2**) yang dibuat lewat **static recompilation** — bukan emulator. Kode PS2-nya diterjemahkan ke C++ dan dikompilasi langsung untuk Windows dan Linux, sehingga jauh lebih ringan dan responsif, lengkap dengan dukungan mod **Urban Reign Redux** serta berbagai peningkatan kustom.

### Fitur Utama

- **60 FPS mulus** (progressive scan), tetap stabil bahkan saat **mabar 8 pemain** sekaligus
- **Widescreen asli (16:9)** atau rasio klasik 4:3
- **Resolusi internal 1x–8x**, FXAA, sharpening, shader TV, dan dukungan **HD Texture Pack** (format PCSX2)
- **Dukungan stick Xbox, PlayStation, dan gamepad lain** (termasuk getar dan multitap hingga 8 pemain)
- **Save state (F5 / F9)** dan Memory Card bawaan
- **Dukungan Urban Reign Redux & peningkatan fork:** bisa memuat ISO modifikasi (`AllowModdedDisc`), override aset file lepas, ekspansi memori EE, dan dukungan mod kustom

### Cara Instal & Main

**Windows:**
1. Unduh file ZIP dari [**rilis terbaru**](../../releases/latest) lalu ekstrak ke folder mana saja.
2. Buka **`Urban Reign.exe`**.
3. Di tab **Game**, pilih file `.iso` *Urban Reign* milikmu.
4. Klik **PLAY** — siap main!

**Linux:**
- Pilih paket **`.deb`** (Ubuntu/Debian/Mint: `sudo apt install ./urban-reign_1.4.1_amd64.deb`) atau **`.tar.gz`** (ekstrak dan jalankan `./urban-reign`). Info lengkap ada di [`docs/LINUX.md`](docs/LINUX.md).

**Build dari Source (opsional):**
```bat
git clone <repository-ini>
cd <folder-repository>
:: salin file Urban Reign (USA) .iso ke folder game\
python build.py
```
Pilih **Step 1** untuk generate kode dari ISO, **Step 2** untuk compile (Windows memerlukan Visual Studio 2022 + Python 3.10+), lalu **Step 3** untuk main.

### Cara Pasang Mod & Tekstur HD

- **Mod (`.dll` / `.so`) & Patch `.pnach`:** masukkan folder mod atau file `.pnach` ke `game\mods` (Windows) atau `~/.local/share/urban-reign/mods` (Linux), lalu aktifkan di tab **Mods** pada launcher. Pengaturan mod di dalam game dibuka lewat tombol **F2** (dan **F4** untuk reload `.pnach`).
- **CoopTool** sudah tersedia bawaan untuk mabar Free Mode / Multiplayer sampai 8 petarung.
- **Tekstur HD:** ekstrak paket tekstur ke `game\textures\SLUS-21209\replacements`.

[⬆ Kembali ke atas](#english)

---

<a id="hindi"></a>

## 🇮🇳 हिन्दी (Hindi)

> **ज़रूरी जानकारी:** इस रिपॉज़िटरी में गेम की फाइल **शामिल नहीं** है। खेलने के लिए आपके पास अपनी *Urban Reign* PS2 (USA, `SLUS-21209`) की `.iso` डिस्क इमेज होनी चाहिए।

### इस प्रोजेक्ट के बारे में

यह PS2 के क्लासिक एक्शन गेम *Urban Reign* का **नेटिव PC पोर्ट फोर्क** है, जिसे **static recompilation** से बनाया गया है — यानी यह किसी एम्युलेटर पर नहीं बल्कि सीधे Windows और Linux पर चलता है। इस फोर्क में **Urban Reign Redux** मॉड सपोर्ट और कई कस्टम सुधार जोड़े गए हैं ताकि PC खिलाड़ियों को बेस्ट परफॉर्मेंस और मॉडिंग का पूरा अनुभव मिले।

### मुख्य फीचर्स

- **स्मूथ 60 FPS गेमप्ले** (progressive scan), 8-प्लेयर फाइट्स में भी बिना लैग के
- **असली 16:9 वाइडस्क्रीन** या क्लासिक 4:3 डिस्प्ले
- **1x से 8x इंटरनल रेज़ोल्यूशन**, FXAA, शार्पनिंग, TV शेडर्स और **HD टेक्सचर पैक्स** (PCSX2 फॉर्मेट)
- **Xbox, PlayStation और अन्य कंट्रोलर्स का प्लग-एंड-प्ले सपोर्ट**, वाइब्रेशन और 8 प्लेयर्स तक मल्टीटैप के साथ
- **क्विक सेव / लोड स्टेट (F5 / F9)** और मेमोरी कार्ड सपोर्ट
- **Urban Reign Redux और कस्टम एनहांसमेंट्स:** मॉडेड ISO सपोर्ट (`AllowModdedDisc`), लूज़-फाइल एसेट ओवरराइड, बढ़ी हुई EE मेमोरी और कस्टम मॉड्स

### इंस्टॉलेशन और खेलने का तरीका

**Windows:**
1. [**लेटेस्ट रिलीज़**](../../releases/latest) से ZIP डाउनलोड करके किसी भी फोल्डर में एक्सट्रैक्ट करें।
2. **`Urban Reign.exe`** खोलें।
3. **Game** टैब में अपनी *Urban Reign* `.iso` फाइल चुनें।
4. **PLAY** दबाएं और गेम शुरू करें।

**Linux:**
- **`.deb`** (Ubuntu/Debian/Mint: `sudo apt install ./urban-reign_1.4.1_amd64.deb`) या **`.tar.gz`** (एक्सट्रैक्ट करके `./urban-reign` चलाएं) का उपयोग करें। पूरी गाइड [`docs/LINUX.md`](docs/LINUX.md) में है।

**सोर्स से बिल्ड करना (वैकल्पिक):**
```bat
git clone <this-repository>
cd <repository-folder>
:: अपनी Urban Reign (USA) .iso को game\ फोल्डर में कॉपी करें
python build.py
```
मेनू में **Step 1** से गेम कोड जनरेट करें, **Step 2** से बिल्ड करें (Windows के लिए Visual Studio 2022 + Python 3.10+ ज़रूरी है), और **Step 3** से खेलें।

### मॉड्स और HD टेक्सचर सेटअप

- **मॉड्स (`.dll` / `.so`) और `.pnach` पैच:** मॉड फोल्डर या `.pnach` फाइल्स को `game\mods` (Windows) या `~/.local/share/urban-reign/mods` (Linux) में रखें और लॉन्चर के **Mods** टैब से चालू करें। गेम के अंदर **F2** से मॉड मेनू खुलता है और **F4** से `.pnach` रीलोड होते हैं।
- **CoopTool** मॉड पहले से शामिल है (8 फाइटर्स तक मल्टीप्लेयर और 4 प्लेयर्स तक फ्री मोड मिशन)।
- **HD टेक्सचर्स:** टेक्सचर पैक को `game\textures\SLUS-21209\replacements` में एक्सट्रैक्ट करें।

[⬆ ऊपर जाएं](#english)

---

<a id="portugues-brasil"></a>

## 🇧🇷 Português (Brasil)

> **Aviso importante:** O jogo **não está incluído**. Você precisa da **sua própria cópia** de *Urban Reign* de PS2 (USA, `SLUS-21209`) em imagem de disco (`.iso`).

### Sobre o Projeto

Este é um **fork do port nativo para PC** de *Urban Reign* — o clássico da porradaria das **locadoras de PS2** — feito por **recompilação estática** (sem emulador). O código original de PS2 foi traduzido para C++ e compilado nativamente para Windows e Linux, trazendo suporte ao **Urban Reign Redux** e melhorias extras feitas para a comunidade de mods.

### Principais Recursos

- **60 FPS cravados** (progressive scan), inclusive nas brigas com **até 8 jogadores**
- **Widescreen real (16:9) e ultrawide (21:9 / proporções customizadas Hor+)** via overrides híbridos de decomp, com `FovScale`, `HudUltrawide` (`corners` / `safezone` / `stretch`) e `HudScale` configuráveis (ou o formato clássico 4:3)
- **Resolução interna de 1x a 8x**, FXAA, nitidez, shaders de TV e **pacotes de texturas em HD** (formato PCSX2)
- **Controles de Xbox, PlayStation e genéricos** com vibração e multitap para até 8 jogadores
- **Memory Card e save states rápidos (F5 / F9)**
- **Suporte ao Urban Reign Redux e Mod SDK v5:** carregamento de ISOs modificadas (`AllowModdedDisc`), substituição de arquivos soltos e AFS em runtime, expansão de memória EE, widgets ImGui avançados, HUD 2D livre, encadeamento real de hooks, captura de input, controle de tempo, service bus entre mods, pós-processamento, `call_guest_function`, registradores 128-bit/VU0 e hot-reload

### Como Instalar e Jogar

**Windows:**
1. Baixe o ZIP da [**versão mais recente**](../../releases/latest) e extraia em qualquer pasta.
2. Abra o **`Urban Reign.exe`**.
3. Na aba **Game**, selecione a sua `.iso` de *Urban Reign*.
4. Clique em **PLAY** e bom jogo!

**Linux:**
- Escolha **`.deb`** (Ubuntu/Debian/Mint: `sudo apt install ./urban-reign_1.4.1_amd64.deb`) ou **`.tar.gz`** (extraia e rode `./urban-reign`). Guia completo em [`docs/LINUX.md`](docs/LINUX.md).

**Compilar do código-fonte (opcional):**
```bat
git clone <este-repositorio>
cd <pasta-do-repositorio>
:: copie sua .iso de Urban Reign (USA) para a pasta game\
python build.py
```
O menu guia passo a passo: **Step 1** gera o código a partir da sua ISO, **Step 2** compila (no Windows precisa do Visual Studio 2022 + Python 3.10+) e **Step 3** abre o jogo.

### Configuração de Mods e Texturas HD

- **Mods (`.dll` / `.so`) e patches `.pnach`:** coloque a pasta do mod ou o arquivo `.pnach` em `game\mods` (Windows) ou `~/.local/share/urban-reign/mods` (Linux) e ative na aba **Mods** do launcher. Dentro do jogo, aperte **F2** para abrir o menu de mods e **F4** para recarregar `.pnach`.
- O **CoopTool** já vem incluso para jogar Multiplayer com até 8 lutadores ou missões do Free Mode com até 4 jogadores.
- **Texturas HD:** extraia o pacote em `game\textures\SLUS-21209\replacements`.

[⬆ Voltar ao topo](#english)
