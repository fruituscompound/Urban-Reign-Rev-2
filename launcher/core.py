"""Urban Reign PC Fork launcher: settings files, mods, disc images, folders and build tools.

Pure standard library (Python 3.8+), so it can be tested without pywebview. The window and the JavaScript bridge are in
urban_launcher.py.

Author: Suco de Fruta/FruitusMaximus. Launcher version 0.1.
"""
import hashlib
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import threading
import time
from pathlib import Path

LAUNCHER_VERSION = "0.1"
LAUNCHER_AUTHOR = "Suco de Fruta/FruitusMaximus"

WINDOWS = os.name == "nt"
EXE_NAME = "urban.exe" if WINDOWS else "urban"
LIB_EXT = ".dll" if WINDOWS else ".so"

BOOT_ELF = "SLUS_212.09"
SERIAL = "SLUS-21209"
VANILLA_BOOT_SHA256 = "60399090fc69ffdb4c39afd30977ab50890b0e33ed6bd9374e4d9497f4246081"

VS_BUILDTOOLS_URL = "https://aka.ms/vs/17/release/vs_BuildTools.exe"
WINGET_VS_COMMAND = ('winget install Microsoft.VisualStudio.2022.BuildTools --override '
                     '"--quiet --wait --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended"')


# ---------------------------------------------------------------------------------------------------------------
# Default settings files (the same templates urban.exe writes when they are missing; src/main.cpp and
# runtime/ps2xRuntime/src/lib/ps2_host_input.cpp defaultPadSettings).
# ---------------------------------------------------------------------------------------------------------------

DEFAULT_CONFIG = r"""# Urban Reign settings (read when urban.exe starts; a launcher edits this file).
# An environment variable with the same effect (e.g. PS2X_GS_SCALE) wins over this file.

[Game]
# The disc image (.iso) of Urban Reign (SLUS-21209). Empty = look for one in the "game" folder.
Iso=

[Mods]
# PCSX2 patches (.pnach) from the "mods" folder next to urban.exe that are on, separated by ";".
Enabled=
# DLL mods that are on (folders of the "mods" folder: mods\<Name>\<Name>.dll, <Name>.so on Linux), separated by ";".
# Their options are in the in-game menu (F2).
Dlls=
# Allow modded/rebuilt disc images whose SLUS_212.09 SHA-256 differs from vanilla: 1 = allow with warning, 0 = strict.
AllowModdedDisc=1
# Loose-file AFS overrides (e.g. overrides\DVD000\chr74.vmd, overrides\DVD001\...): 1 = on, 0 = off.
AssetOverrides=1
# Custom folder for loose-file AFS overrides (empty = "overrides" and "mods\overrides" next to urban.exe).
AssetOverridesFolder=

[Video]
# Internal resolution: 1 = native PS2 (640x448), 2 = 1280x896, 3 = 1920x1344, 4 = 2560x1792 (up to 8).
# Each step multiplies the graphics card's work (2 = 4 times, 3 = 9 times, 4 = 16 times).
InternalResolution=1
# Window maximized at start: 1 = yes, 0 = no.
StartMaximized=0
# Fullscreen (borderless) at start, like F11: 1 = yes, 0 = no.
StartFullscreen=0
# Renderer: pcsx2 = PCSX2's GS (pcsx2gs.dll, DX11; default); native = the port's own GS (the options below only apply
# to pcsx2).
Renderer=pcsx2
# FXAA anti-aliasing (light): 1 = on, 0 = off.
FXAA=1
# Texture filtering: 0 = nearest (pixels), 1 = forced bilinear, 2 = as the PS2 (default), 3 = forced except sprites.
TextureFiltering=2
# Trilinear filtering: -1 = automatic (default), 0 = off, 1 = as the PS2, 2 = forced.
TrilinearFiltering=-1
# Anisotropic filtering: 0 = off, 2, 4, 8 or 16.
AnisotropicFiltering=0
# Sharpening (AMD CAS): 0 = off, 1 = sharpen only, 2 = sharpen and resize; SharpeningStrength = 0 to 100.
Sharpening=0
SharpeningStrength=50
# Color correction: 1 = applies Brightness/Contrast/Saturation/Gamma (1 to 100; 50 = unchanged).
ColorCorrection=0
Brightness=50
Contrast=50
Saturation=50
Gamma=50
# TV shader: 0 = none, 1 = scanlines, 2 = diagonal, 3 = triangular, 4 = wave, 5 = CRT (Lottes), 6 = 4xRGSS, 7 = NxAGSS.
TVShader=0
# Screen filter (the image scaled to the window): 0 = none (sharp pixels), 1 = smooth (default), 2 = sharp.
ScreenFilter=1
# Dithering: 0 = off, 1 = scaled, 2 = unscaled, 3 = force 32 bit (default; 2 made faint stripes in a window that
# scales the image by a fraction).
Dithering=3
# Blending accuracy: 0 = minimum ... 1 = basic (default) ... 5 = maximum (heavier).
BlendingAccuracy=1
# Stretch the image to the window: 1 = yes, 0 = keep the aspect ratio below with black bars.
Stretch=0
# Aspect ratio: 16:9 = real widescreen (the game's own 16:9 mode: the camera shows more of the scene), 4:3 = the
# original picture, auto = as the game's option (Options > 4:3 / 16:9). Ultrawide: 21:9 (or 64:27, or a ratio
# like 2.37): the game stays in 16:9 mode and the camera shows more of the scene on the sides (Hor+).
AspectRatio=16:9
# Ultrawide HUD: corners = HUD keeps its proportions, edge elements stay at the screen edges, centred ones centred
# (default); safezone = the 16:9 HUD layout kept in the centred 16:9 area; stretch = HUD stretched with the picture.
HudUltrawide=corners
# HUD size: 1 = the game's own, 0.75 = smaller HUD (0.5 to 1.25). Scaled HUD elements shrink towards their own
# edge: left ones towards their left edge, right ones towards their right edge, centred ones stay centred, top ones
# towards their top edge (the 1P bars stay in the top-left corner).
HudScale=1
# Field of view scale: 1 = the game's own, 1.2 = wider view, 0.8 = narrower.
FovScale=1
# HD textures (PCSX2 texture packs, PNG/DDS): 1 = use them, 0 = no.
HDTextures=1
# Pack folder (the one with the "replacements" subfolder); empty = textures\SLUS-21209 next to urban.exe or in the repository.
HDTexturesFolder=
# Load every HD texture at start (1; uses a lot of memory) or as the game uses them (0).
PreloadHDTextures=0

[Runtime]
# FPS counter (F3 toggles it in game). 1 = on at start.
PS2X_SHOW_FPS=0

# Progressive scan (480p, up to 60 FPS), Michael's "Force Progressive Scan" patch. On by default.
# 0 = back to the interlaced mode (30 FPS).
URBAN_PROGRESSIVE=1

# IOP on its own thread (on by default). Remove the # below to go back to the old mode and compare.
#PS2X_IOP_THREAD=0

# VU1 and GS on their own threads (like PCSX2's "MTVU"): on by default. Remove the # below to go back to the old mode
# (everything on the game thread) and compare.
#PS2X_MTVU=0

# EE cycles per loop iteration (default 16). With 32 (the old value) frames alternated around the vblank: the counter
# said ~60 but only ~37-40 different images per second in the heliport. Remove the # to compare.
#PS2X_EE_LOOP_CYCLES=32

# PCSX2 patches (.pnach): files separated by ";". patch=1 lines are applied at every vblank (also after loading a save
# state). Remove the # and set the path to turn them on.
#PS2X_PNACH=
"""

CONTROLS_HEADER = """# Urban Reign controllers (read when urban.exe starts; a launcher edits this file).
# Same format as PCSX2's controller settings: the [Pad] and [Pad1]...[Pad8] sections of PCSX2.ini can be copied here.
#   <Button> = <Source>/<Element>; several lines with the same button = any of them presses it; "a & b" = both held.
#   Keyboard/<Key>: A-Z, 0-9, F1-F12, Up, Down, Left, Right, Space, Return, Tab, Backspace, Escape, Shift, Control,
#                   Alt, LeftShift, RightShift, LeftControl, RightControl, LeftAlt, RightAlt, Insert, Delete, Home, End,
#                   PageUp, PageDown, Comma, Period, Minus, Equal, Slash, Semicolon, Keypad+0 ... Keypad+9
#   Pointer-0/LeftButton, RightButton, MiddleButton: mouse buttons.
#   SDL-<n>/<Element>: controller n. Like PCSX2, an Xbox controller keeps its XInput number and the others take the
#                   lowest free one; urban.exe prints "SDL-<n>: <name>" in the console when a controller connects.
#     Buttons: FaceSouth (Cross / A), FaceEast (Circle / B), FaceWest (Square / X), FaceNorth (Triangle / Y), DPadUp,
#              DPadDown, DPadLeft, DPadRight, Back, Start, Guide, LeftShoulder, RightShoulder, LeftStick, RightStick,
#              Misc1, Paddle1-4, Touchpad
#     Axes: +LeftTrigger, +RightTrigger, -LeftX, +LeftX, -LeftY (up), +LeftY (down), -RightX, +RightX, -RightY, +RightY
#   LargeMotor / SmallMotor = SDL-<n>/LargeMotor / SmallMotor: the controller that vibrates (remove the line = no
#   vibration); LargeMotorScale / SmallMotorScale: strength (1 = normal, 0 = off).
#   Deadzone (0-0.95) and AxisScale (1.33 = PCSX2's default) for the sticks; InvertL / InvertR: 1 = X, 2 = Y, 3 = both.
#   Type = None: no controller in that port/slot. Without a multitap only Pad1 and Pad2 are used.

[InputSources]
# Controllers through SDL (vibration; PlayStation controllers without Steam/DS4Windows): true. false = the old input
# (GLFW, no vibration; SDL-<n> is then GLFW's gamepad n).
SDL = true

[Pad]
# Multitap (four controllers on one port), like PCSX2's. Urban Reign reads the extra players on port 2; for 5-8
# human players (CoopTool) switch both ports on.
# Players: Pad1 = port 1, Pad2 = port 2, then the multitap slots (port 2 B-D, then port 1 B-D).
MultitapPort1 = false
MultitapPort2 = true
"""

# PS2 input -> (keyboard binding for player 1 or None, SDL element)
PAD_BUTTONS = [
    ("Up", None, "DPadUp"), ("Right", None, "DPadRight"), ("Down", None, "DPadDown"), ("Left", None, "DPadLeft"),
    ("Triangle", "Keyboard/Up", "FaceNorth"), ("Circle", "Keyboard/Right", "FaceEast"),
    ("Cross", "Keyboard/Down", "FaceSouth"), ("Square", "Keyboard/Left", "FaceWest"),
    ("Select", "Keyboard/Tab", "Back"), ("Start", "Keyboard/Return", "Start"),
    ("L1", "Keyboard/Q", "LeftShoulder"), ("L2", "Keyboard/1", "+LeftTrigger"),
    ("R1", "Keyboard/E", "RightShoulder"), ("R2", "Keyboard/3", "+RightTrigger"),
    ("L3", "Keyboard/F", "LeftStick"), ("R3", "Keyboard/G", "RightStick"),
    ("LUp", "Keyboard/W", "-LeftY"), ("LRight", "Keyboard/D", "+LeftX"),
    ("LDown", "Keyboard/S", "+LeftY"), ("LLeft", "Keyboard/A", "-LeftX"),
    ("RUp", None, "-RightY"), ("RRight", None, "+RightX"), ("RDown", None, "+RightY"), ("RLeft", None, "-RightX"),
]
BUTTON_KEYS = [b[0] for b in PAD_BUTTONS]
PAD_OPTIONS = ["Type", "InvertL", "InvertR", "Deadzone", "AxisScale", "ButtonDeadzone", "LargeMotorScale",
               "SmallMotorScale"]
PAD_COUNT = 8


def default_pad_settings(pad):
    """[(key, value)] exactly as ps2_host_input::defaultPadSettings(pad)."""
    settings = [("Type", "DualShock2"), ("InvertL", "0"), ("InvertR", "0"), ("Deadzone", "0"), ("AxisScale", "1.33"),
                ("ButtonDeadzone", "0"), ("LargeMotorScale", "1"), ("SmallMotorScale", "1")]
    sdl = "SDL-%d/" % pad
    keyboard = pad == 0
    for key, kb, element in PAD_BUTTONS:
        if keyboard and kb:
            settings.append((key, kb))
        settings.append((key, sdl + element))
    settings.append(("LargeMotor", sdl + "LargeMotor"))
    settings.append(("SmallMotor", sdl + "SmallMotor"))
    return settings


def default_controls():
    text = CONTROLS_HEADER
    for pad in range(PAD_COUNT):
        text += "\n[Pad%d]\n" % (pad + 1)
        for key, value in default_pad_settings(pad):
            text += "%s = %s\n" % (key, value)
    return text


# ---------------------------------------------------------------------------------------------------------------
# INI document that keeps comments, blank lines, order, spacing and unknown keys.
# ---------------------------------------------------------------------------------------------------------------

_SECTION_RE = re.compile(r"^\s*\[([^\]]*)\]\s*$")
_KEY_RE = re.compile(r"^(\s*)([#;]?)(\s*)([^\s=][^=]*?)(\s*=\s*)(.*?)(\s*)$")


class IniDocument:
    def __init__(self, text):
        self.bom = text.startswith("\ufeff")
        if self.bom:
            text = text[1:]
        self.newline = "\r\n" if "\r\n" in text else "\n"
        self.trailing_newline = text.endswith("\n")
        if self.trailing_newline:
            text = text[:-len(self.newline)] if text.endswith(self.newline) else text[:-1]
        self.lines = text.split(self.newline) if text != "" else []
        self.lines = [l[:-1] if l.endswith("\r") else l for l in self.lines]

    @classmethod
    def load(cls, path, default_text=""):
        path = Path(path)
        if path.exists():
            raw = path.read_bytes()
            try:
                text = raw.decode("utf-8")
            except UnicodeDecodeError:
                text = raw.decode("cp1252", "replace")
            return cls(text)
        return cls(default_text)

    def text(self):
        out = self.newline.join(self.lines) + (self.newline if self.trailing_newline and self.lines else "")
        return ("\ufeff" if self.bom else "") + out

    def save(self, path):
        path = Path(path)
        path.parent.mkdir(parents=True, exist_ok=True)
        tmp = path.with_name(path.name + ".launcher-tmp")
        tmp.write_bytes(self.text().encode("utf-8"))
        os.replace(str(tmp), str(path))

    @staticmethod
    def _section_name(line):
        m = _SECTION_RE.match(line)
        return m.group(1).strip().lower() if m else None

    @staticmethod
    def _key_of(line, include_commented=False):
        """(key, value, commented) for 'key = value' lines, else None."""
        text = line.strip()
        commented = False
        if text.startswith("#") or text.startswith(";"):
            if not include_commented:
                return None
            commented = True
            text = text[1:].strip()
        if "=" not in text:
            return None
        key, value = text.split("=", 1)
        key = key.strip()
        # A name starts with a letter or '_' (a comment like "# 0 = off" is not a switched-off key), as in main.cpp.
        if not key or not (key[0].isalpha() or key[0] == "_") or not all(c.isalnum() or c == "_" for c in key):
            return None
        return key, value.strip(), commented

    def _section_bounds(self, section):
        section = section.lower()
        start = None
        for i, line in enumerate(self.lines):
            name = self._section_name(line)
            if name is None:
                continue
            if start is not None:
                return start, i
            if name == section:
                start = i + 1
        return (start, len(self.lines)) if start is not None else None

    def sections(self):
        return [self._section_name(l) for l in self.lines if self._section_name(l) is not None]

    def _ensure_section(self, section):
        bounds = self._section_bounds(section)
        if bounds is not None:
            return bounds
        if self.lines and self.lines[-1].strip():
            self.lines.append("")
        self.lines.append("[%s]" % section)
        self.trailing_newline = True
        return len(self.lines), len(self.lines)

    def get_all(self, section, key):
        bounds = self._section_bounds(section)
        if bounds is None:
            return []
        values = []
        for line in self.lines[bounds[0]:bounds[1]]:
            parsed = self._key_of(line)
            if parsed and parsed[0].lower() == key.lower():
                values.append(parsed[1])
        return values

    def get(self, section, key, default=None):
        values = self.get_all(section, key)
        return values[-1] if values else default

    def items(self, section):
        """[(key, value)] of active lines in order (repeated keys kept)."""
        bounds = self._section_bounds(section)
        out = []
        if bounds is None:
            return out
        for line in self.lines[bounds[0]:bounds[1]]:
            parsed = self._key_of(line)
            if parsed:
                out.append((parsed[0], parsed[1]))
        return out

    @staticmethod
    def _rewrite(line, value):
        """Same line with a new value: keeps indentation, comment marker removed, key spelling and '=' spacing."""
        m = _KEY_RE.match(line)
        if not m:
            return line
        return "%s%s%s%s%s%s" % (m.group(1), m.group(3) if m.group(2) else "", m.group(4), m.group(5), value,
                                 m.group(7))

    def set(self, section, key, value, spaced=False):
        """Sets the last active line of key; uncomments '#key=...' if that is all there is; else appends."""
        value = "" if value is None else str(value)
        start, end = self._ensure_section(section)
        last_active = last_commented = None
        for i in range(start, end):
            parsed = self._key_of(self.lines[i], include_commented=True)
            if parsed and parsed[0].lower() == key.lower():
                if parsed[2]:
                    last_commented = i
                else:
                    last_active = i
        target = last_active if last_active is not None else last_commented
        if target is not None:
            self.lines[target] = self._rewrite(self.lines[target], value)
            return
        self._insert_lines(start, end, ["%s = %s" % (key, value) if spaced else "%s=%s" % (key, value)])

    def _insert_lines(self, start, end, new_lines):
        at = end
        while at > start and not self.lines[at - 1].strip():
            at -= 1
        self.lines[at:at] = new_lines
        self.trailing_newline = True

    def set_many(self, section, key, values, spaced=True):
        """Replaces every line of a repeatable key (a button with several bindings) with `values`, in place."""
        start, end = self._ensure_section(section)
        idx = [i for i in range(start, end)
               if (self._key_of(self.lines[i]) or (None,))[0] is not None
               and self._key_of(self.lines[i])[0].lower() == key.lower()]
        values = [str(v).strip() for v in values if str(v).strip()]
        if idx:
            template = self.lines[idx[0]]
            rewritten = [self._rewrite(template, v) for v in values]
            first = idx[0]
            for i in reversed(idx):
                del self.lines[i]
            self.lines[first:first] = rewritten
            return
        sep = " = " if spaced else "="
        self._insert_lines(start, end, ["%s%s%s" % (key, sep, v) for v in values])

    def replace_section_body(self, section, new_lines):
        """Replaces the body of a section, keeping its header and the blank lines before the next section."""
        start, end = self._ensure_section(section)
        at = end
        while at > start and not self.lines[at - 1].strip():
            at -= 1
        self.lines[start:at] = list(new_lines)
        self.trailing_newline = True


def split_list(value):
    return [x.strip() for x in (value or "").split(";") if x.strip()]


def join_list(items):
    return ";".join(items)


def as_bool(value, default=False):
    if value is None:
        return default
    v = str(value).strip().lower()
    if v in ("1", "true", "yes", "on"):
        return True
    if v in ("0", "false", "no", "off", ""):
        return False
    return default


# ---------------------------------------------------------------------------------------------------------------
# Folders: where urban.exe and its settings are, in the repository and in a packaged release.
# ---------------------------------------------------------------------------------------------------------------

class Layout:
    """game_dir: folder of urban.exe (settings, mods, overrides live there).
    repo_root: the source folder (build.py), or None in a packaged release.
    kind: 'release' | 'repo' | 'custom'."""

    def __init__(self, game_dir, repo_root=None, kind="custom", launcher_dir=None):
        self.game_dir = Path(game_dir)
        self.repo_root = Path(repo_root) if repo_root else None
        self.kind = kind
        self.launcher_dir = Path(launcher_dir) if launcher_dir else None

    @property
    def exe(self):
        for name in ("urban.exe", "urban"):
            if (self.game_dir / name).exists():
                return self.game_dir / name
        return self.game_dir / EXE_NAME

    @property
    def config(self):
        return self.game_dir / "config.ini"

    @property
    def controls(self):
        return self.game_dir / "controls.ini"

    @property
    def mods(self):
        return self.game_dir / "mods"

    def __repr__(self):
        return "Layout(%s, repo=%s, kind=%s)" % (self.game_dir, self.repo_root, self.kind)


def _is_repo(folder):
    return (folder / "build.py").is_file() and (folder / "src").is_dir()


def repo_game_dir(repo):
    order = ["port", "linux"] if WINDOWS else ["linux", "port"]
    candidates = [repo / "build" / b / "bin" for b in order]
    for c in candidates:
        if (c / "urban.exe").exists() or (c / "urban").exists():
            return c
    for c in candidates:
        if c.is_dir():
            return c
    return candidates[0]


def detect_layout(start=None, override=None):
    """Finds the game folder.

    override (URBAN_LAUNCHER_GAME_DIR or --game-dir) wins. Otherwise, from the launcher's own folder:
      * packaged release: <release>/game/urban.exe next to "Urban Reign.exe" (tools/release.py layout);
      * launcher copied next to urban.exe (build/port/bin, build/linux/bin or a release game folder);
      * repository: launcher/ inside the repo -> build/port/bin (Windows) or build/linux/bin (Linux).
    """
    override = override or os.environ.get("URBAN_LAUNCHER_GAME_DIR")
    if start is None:
        if getattr(sys, "frozen", False):
            start = Path(sys.executable).resolve().parent
        else:
            start = Path(__file__).resolve().parent
    start = Path(start).resolve()
    if override:
        g = Path(override).resolve()
        repo = next((p for p in [g, *g.parents] if _is_repo(p)), None)
        return Layout(g, repo, "custom", start)
    has_game = lambda d: (d / "urban.exe").exists() or (d / "urban").exists()
    if has_game(start / "game"):
        return Layout(start / "game", None, "release", start)
    if has_game(start):
        repo = next((p for p in start.parents if _is_repo(p)), None)
        return Layout(start, repo, "repo" if repo else "release", start)
    for folder in (start, start.parent):
        if _is_repo(folder):
            return Layout(repo_game_dir(folder), folder, "repo", start)
    if (start / "game").is_dir():
        return Layout(start / "game", None, "release", start)
    return Layout(start, None, "custom", start)


# ---------------------------------------------------------------------------------------------------------------
# Disc images (ISO9660): SYSTEM.CNF + SLUS_212.09 and its SHA-256, like src/urban/game_disc.cpp.
# ---------------------------------------------------------------------------------------------------------------

def _iso_reader(f):
    """read(lba, size) for 2048-byte sectors and 2352-byte raw sectors (MODE1 / MODE2)."""
    for sector, offset in ((2048, 0), (2352, 16), (2352, 24)):
        f.seek(16 * sector + offset)
        if f.read(6)[1:6] == b"CD001":
            def read(lba, size, sector=sector, offset=offset):
                out = bytearray()
                while len(out) < size:
                    f.seek(lba * sector + offset)
                    chunk = f.read(min(2048, size - len(out)))
                    if not chunk:
                        break
                    out += chunk
                    lba += 1
                return bytes(out)
            return read
    return None


def inspect_iso(path):
    """{'ok', 'kind': 'vanilla'|'modded'|'other'|'unreadable'|'missing', 'message', 'sha256', 'size', 'path'}"""
    if not path or not str(path).strip():
        return {"ok": False, "kind": "missing", "message": "No disc image selected.", "sha256": "", "size": 0,
                "path": ""}
    path = Path(str(path))
    if not path.is_file():
        return {"ok": False, "kind": "missing", "message": "The disc image file was not found.", "sha256": "",
                "size": 0, "path": str(path)}
    result = {"ok": False, "kind": "unreadable", "message": "", "sha256": "", "size": path.stat().st_size,
              "path": str(path)}
    try:
        with open(path, "rb") as f:
            read = _iso_reader(f)
            if read is None:
                result["message"] = "This file is not a PS2 disc image."
                return result
            pvd = read(16, 2048)
            root = pvd[156:156 + 34]
            data = read(struct.unpack("<I", root[2:6])[0], struct.unpack("<I", root[10:14])[0])
            entries = {}
            i = 0
            while i < len(data):
                length = data[i]
                if length == 0:
                    i = (i // 2048 + 1) * 2048
                    continue
                entry = data[i:i + length]
                if len(entry) < 34:
                    break
                name = entry[33:33 + entry[32]].decode("ascii", "replace").split(";")[0]
                entries[name.upper()] = (struct.unpack("<I", entry[2:6])[0], struct.unpack("<I", entry[10:14])[0])
                i += length
            if "SYSTEM.CNF" not in entries:
                result.update(kind="other", message="SYSTEM.CNF not found: this is not a PS2 game disc.")
                return result
            cnf = read(*entries["SYSTEM.CNF"]).decode("ascii", "replace")
            if BOOT_ELF not in cnf:
                result.update(kind="other", message="This disc is not Urban Reign (USA, %s)." % SERIAL)
                return result
            if BOOT_ELF not in entries:
                result.update(kind="other", message="The game program %s is missing from this disc." % BOOT_ELF)
                return result
            elf = read(*entries[BOOT_ELF])
    except (OSError, struct.error, IndexError) as error:
        result["message"] = "Cannot read the file: %s" % error
        return result
    digest = hashlib.sha256(elf).hexdigest()
    result["sha256"] = digest
    result["ok"] = True
    if digest == VANILLA_BOOT_SHA256:
        result.update(kind="vanilla", message="Urban Reign (USA), original disc.")
    else:
        result.update(kind="modded", message="Modded / Redux Urban Reign disc (its game program differs from the "
                                             "original). Turn on \"Allow Modded / Redux ISOs\" in the Mods tab.")
    return result


def resolve_iso(layout, value):
    """The [Game] Iso value as a path (relative paths are relative to the game folder)."""
    if not value:
        return None
    p = Path(value.strip().strip('"'))
    return p if p.is_absolute() else (layout.game_dir / p)


def find_iso_near(layout):
    """The disc image the game picks when [Game] Iso is empty (the game folders it searches)."""
    g = layout.game_dir
    folders = [g / "game", g.parent / "game", g.parent.parent / "game", g.parent.parent.parent / "game", g]
    if layout.repo_root:
        folders.insert(0, layout.repo_root / "game")
    seen = set()
    for folder in folders:
        try:
            folder = folder.resolve()
        except OSError:
            continue
        if folder in seen or not folder.is_dir():
            continue
        seen.add(folder)
        for p in sorted(folder.glob("*")):
            if p.suffix.lower() == ".iso" and inspect_iso(p)["ok"]:
                return p
    return None


# ---------------------------------------------------------------------------------------------------------------
# Mods
# ---------------------------------------------------------------------------------------------------------------

def _read_mod_json(path):
    try:
        data = json.loads(path.read_text(encoding="utf-8-sig"))
        return data if isinstance(data, dict) else {}
    except Exception:
        return {}


def scan_mods(mods_dir):
    """{'dll': [...], 'pnach': [...]} from mods/."""
    mods_dir = Path(mods_dir)
    dll, pnach = [], []
    if mods_dir.is_dir():
        for folder in sorted((p for p in mods_dir.iterdir() if p.is_dir()), key=lambda p: p.name.lower()):
            library = None
            for ext in (LIB_EXT, ".dll", ".so"):
                if (folder / (folder.name + ext)).is_file():
                    library = folder / (folder.name + ext)
                    break
            if library is None:
                continue
            meta = _read_mod_json(folder / "mod.json")
            dll.append({
                "id": folder.name,
                "name": str(meta.get("name") or folder.name),
                "version": str(meta.get("version") or ""),
                "author": str(meta.get("author") or ""),
                "description": str(meta.get("description") or ""),
                "description_pt": str(meta.get("description_pt") or meta.get("description") or ""),
                "library": library.name,
            })
        for p in sorted(mods_dir.iterdir(), key=lambda p: p.name.lower()):
            if p.is_file() and p.suffix.lower() == ".pnach":
                title, author = p.stem, ""
                try:
                    for line in p.read_text(encoding="utf-8", errors="replace").splitlines()[:40]:
                        s = line.strip()
                        if s.lower().startswith("gametitle="):
                            title = s.split("=", 1)[1].strip() or title
                        elif s.lower().startswith("author="):
                            author = s.split("=", 1)[1].strip()
                except OSError:
                    pass
                pnach.append({"id": p.name, "name": title, "author": author})
    return {"dll": dll, "pnach": pnach}


def set_list_member(doc, section, key, name, enabled):
    """Adds/removes `name` in a ';'-separated list, keeping the order of the others."""
    items = split_list(doc.get(section, key, ""))
    if enabled and name.lower() not in [x.lower() for x in items]:
        items.append(name)
    elif not enabled:
        items = [x for x in items if x.lower() != name.lower()]
    doc.set(section, key, join_list(items))
    return items


def override_roots(layout, custom):
    if custom and custom.strip():
        p = Path(custom.strip().strip('"'))
        return [p if p.is_absolute() else layout.game_dir / p]
    return [layout.game_dir / "overrides", layout.game_dir / "mods" / "overrides"]


OVERRIDE_SCAN_LIMIT = 20000  # never walk a huge / cloud folder forever while the window refreshes


def count_overrides(roots):
    counts = {"DVD000": 0, "DVD001": 0, "other": 0}
    seen = []
    scanned = 0
    for root in roots:
        root = Path(root)
        if not root.is_dir():
            continue
        real = root.resolve()
        if real in seen:
            continue
        seen.append(real)
        for p in root.rglob("*"):
            scanned += 1
            if scanned > OVERRIDE_SCAN_LIMIT:
                break
            if not p.is_file():
                continue
            parts = [x.lower() for x in p.relative_to(root).parts[:-1]]
            if any(x in ("dvd000", "dvd000.afs") for x in parts):
                counts["DVD000"] += 1
            elif any(x in ("dvd001", "dvd001.afs") for x in parts):
                counts["DVD001"] += 1
            else:
                counts["other"] += 1
    counts["total"] = counts["DVD000"] + counts["DVD001"] + counts["other"]
    counts["roots"] = [str(r) for r in seen]
    return counts


# ---------------------------------------------------------------------------------------------------------------
# Build prerequisites and jobs (Setup & Build tab)
# ---------------------------------------------------------------------------------------------------------------

def _version_of(cmd):
    try:
        out = run_hidden(cmd, timeout=10, capture=True)
        if out is None:
            return None
        text = (out.stdout or "") + (out.stderr or "")
        m = re.search(r"(\d+\.\d+(\.\d+)?)", text)
        return m.group(1) if m and out.returncode == 0 else None
    except Exception:
        return None


def find_visual_studio():
    """Windows: the Visual Studio 2022/2026 folder with the C++ tools (VSROOT, vswhere, then the usual folders)."""
    if not WINDOWS:
        return None
    vcvars = lambda root: (Path(root) / "VC/Auxiliary/Build/vcvars64.bat").exists()
    if os.environ.get("VSROOT") and vcvars(os.environ["VSROOT"]):
        return os.environ["VSROOT"]
    vswhere = Path(os.environ.get("ProgramFiles(x86)", r"C:\Program Files (x86)")) / \
        "Microsoft Visual Studio/Installer/vswhere.exe"
    if vswhere.exists():
        try:
            res = run_hidden([str(vswhere), "-latest", "-products", "*", "-requires",
                              "Microsoft.VisualStudio.Component.VC.Tools.x86.x64", "-property",
                              "installationPath"], timeout=15, capture=True)
            out = res.stdout if res is not None else ""
            lines = [l.strip() for l in out.splitlines() if l.strip()]
            if lines and vcvars(lines[0]):
                return lines[0]
        except Exception:
            pass
    for version in ("18", "2022"):
        for edition in ("Enterprise", "Professional", "Community", "BuildTools"):
            root = Path(r"C:\Program Files\Microsoft Visual Studio") / version / edition
            if vcvars(root):
                return str(root)
    return None


def check_prerequisites(layout):
    repo = layout.repo_root
    checks = []

    def add(key, label, ok, detail, required=True):
        checks.append({"key": key, "label": label, "ok": bool(ok), "detail": str(detail), "required": required})

    if getattr(sys, "frozen", False):
        found = shutil.which("python") or shutil.which("py")
        ver = _version_of([found, "--version"]) if found else None
        ok = bool(ver and tuple(int(x) for x in ver.split(".")[:2]) >= (3, 10))
        add("python", "Python 3.10 or newer", ok,
            ("Python " + ver) if ver else "Python not found on this PC (needed to run build.py)")
    else:
        ok = sys.version_info >= (3, 10)
        add("python", "Python 3.10 or newer", ok,
            "Python %d.%d.%d" % sys.version_info[:3] + ("" if ok else " (too old)"))

    if WINDOWS:
        vs = find_visual_studio()
        add("vs", "Visual Studio 2022/2026 C++ tools", vs, vs or "Not found")
        cmake, ninja = shutil.which("cmake"), shutil.which("ninja")
        if vs:
            vs_cmake = Path(vs) / "Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe"
            vs_ninja = Path(vs) / "Common7/IDE/CommonExtensions/Microsoft/CMake/Ninja/ninja.exe"
            cmake = cmake or (str(vs_cmake) if vs_cmake.exists() else None)
            ninja = ninja or (str(vs_ninja) if vs_ninja.exists() else None)
        add("cmake", "CMake", cmake, cmake or "Comes with the Visual Studio C++ tools")
        add("ninja", "Ninja", ninja, ninja or "Comes with the Visual Studio C++ tools")
    else:
        clang = shutil.which(os.environ.get("URBAN_CXX", "clang++"))
        add("clang", "Clang compiler", clang, clang or "Not found (see tools/linux/install_deps.sh)")
        cmake, ninja = shutil.which("cmake"), shutil.which("ninja")
        add("cmake", "CMake", cmake, cmake or "Not found")
        add("ninja", "Ninja", ninja, ninja or "Not found")

    if repo:
        candidates = [repo / "build" / "port" / "runtime" / "ps2xRecomp" / "ps2_recomp.exe",
                      repo / "tools" / "ps2_recomp.exe",
                      repo / "build" / "linux" / "runtime" / "ps2xRecomp" / "ps2_recomp",
                      repo / "build" / "linux-recomp" / "runtime" / "ps2xRecomp" / "ps2_recomp"]
        recomp = next((p for p in candidates if p.exists()), None)
        add("recomp", "Game code recompiler (ps2_recomp)", True,
            str(recomp) if recomp else "Not built yet: it is built automatically on the first Generate",
            required=False)
        gen = (repo / "generated" / "register_functions.cpp").exists()
        add("generated", "Recompiled game code", gen, "Ready" if gen else "Not generated yet", required=False)
    exe = layout.exe
    add("urban", "Game program (%s)" % exe.name, exe.exists(), "Ready" if exe.exists() else "Not built yet",
        required=False)
    add("repo", "Source folder (build.py)", repo, str(repo) if repo else
        "Not available: this is a packaged copy without the source code", required=False)
    return checks


def python_for_build():
    """The Python that runs build.py (the launcher's own, or a system Python when frozen)."""
    if not getattr(sys, "frozen", False):
        return [sys.executable]
    for name in ("python", "py"):
        found = shutil.which(name)
        if found:
            return [found, "-3"] if name == "py" else [found]
    return None


class BuildJob:
    """Runs build steps one after another, keeping the output lines for the UI."""

    def __init__(self):
        self.lock = threading.Lock()
        self.lines = []
        self.running = False
        self.cancelled = False
        self.exit_code = None
        self.step = ""
        self.proc = None

    def log(self, text):
        with self.lock:
            for line in str(text).splitlines() or [""]:
                self.lines.append(line)
            if len(self.lines) > 20000:
                del self.lines[:5000]

    def snapshot(self, since=0):
        with self.lock:
            since = max(0, min(int(since), len(self.lines)))
            return {"lines": self.lines[since:], "next": len(self.lines), "running": self.running,
                    "exit_code": self.exit_code, "step": self.step, "cancelled": self.cancelled}

    def start(self, commands, cwd, env=None):
        if self.running:
            return False
        with self.lock:
            self.lines = []
        self.running, self.cancelled, self.exit_code = True, False, None
        threading.Thread(target=self._run, args=(commands, cwd, env), daemon=True).start()
        return True

    def _run(self, commands, cwd, env):
        code = 0
        try:
            for label, cmd in commands:
                if self.cancelled:
                    break
                self.step = label
                self.log("")
                self.log("=== %s ===" % label)
                self.log("+ " + " ".join(str(c) for c in cmd))
                kwargs = {"creationflags": subprocess.CREATE_NEW_PROCESS_GROUP} if WINDOWS else \
                    {"start_new_session": True}
                self.proc = subprocess.Popen([str(c) for c in cmd], cwd=str(cwd), env=env, stdout=subprocess.PIPE,
                                             stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL, **kwargs)
                for raw in iter(self.proc.stdout.readline, b""):
                    self.log(raw.decode("utf-8", "replace").rstrip("\r\n"))
                code = self.proc.wait()
                self.proc.stdout.close()
                if self.cancelled:
                    self.log("--- Cancelled ---")
                    break
                if code:
                    self.log("--- %s failed (exit code %s) ---" % (label, code))
                    break
            else:
                self.log("")
                self.log("=== All done ===")
        except Exception as error:
            self.log("Error: %s" % error)
            code = 1
        finally:
            self.proc = None
            self.running = False
            self.exit_code = code
            self.step = ""

    def cancel(self):
        proc = self.proc
        if not self.running or proc is None:
            return False
        self.cancelled = True
        try:
            if WINDOWS:
                run_hidden(["taskkill", "/T", "/F", "/PID", str(proc.pid)], timeout=15)
            else:
                import signal
                os.killpg(os.getpgid(proc.pid), signal.SIGTERM)
                time.sleep(0.5)
                if proc.poll() is None:
                    os.killpg(os.getpgid(proc.pid), signal.SIGKILL)
        except Exception:
            try:
                proc.kill()
            except Exception:
                pass
        return True


# ---------------------------------------------------------------------------------------------------------------
# Winlator Lite preset (config.winlator.ini of the optimized-android branch)
# ---------------------------------------------------------------------------------------------------------------

# Used when no config.winlator.ini is found next to the launcher, the game or in the bundle.
WINLATOR_PRESET_FALLBACK = """[Mods]
AllowModdedDisc=1
AssetOverrides=1

[Video]
InternalResolution=1
StartMaximized=0
StartFullscreen=1
Renderer=pcsx2
FXAA=0
TextureFiltering=2
TrilinearFiltering=-1
AnisotropicFiltering=0
Sharpening=0
SharpeningStrength=50
ColorCorrection=0
Brightness=50
Contrast=50
Saturation=50
Gamma=50
TVShader=0
ScreenFilter=1
Dithering=0
BlendingAccuracy=0
Stretch=0
AspectRatio=16:9
HDTextures=0
PreloadHDTextures=0

[Runtime]
PS2X_SHOW_FPS=0
URBAN_PROGRESSIVE=1
"""

# Settings the preset never overwrites: the player's disc image, chosen mods and override folder.
PRESET_KEEP = {("game", "iso"), ("mods", "dlls"), ("mods", "enabled"), ("mods", "assetoverridesfolder")}


def find_winlator_preset(layout):
    """Path of config.winlator.ini, or None."""
    here = Path(__file__).resolve().parent
    candidates = []
    if getattr(sys, "frozen", False):
        candidates.append(Path(sys.executable).resolve().parent / "config.winlator.ini")
        meipass = getattr(sys, "_MEIPASS", None)
        if meipass:
            candidates += [Path(meipass) / "config.winlator.ini", Path(meipass) / "winlator" / "config.winlator.ini"]
    candidates += [here / "winlator" / "config.winlator.ini", here / "config.winlator.ini",
                   layout.game_dir / "config.winlator.ini"]
    if layout.launcher_dir:
        candidates.append(Path(layout.launcher_dir) / "config.winlator.ini")
    if layout.repo_root:
        candidates.append(layout.repo_root / "config.winlator.ini")
    for c in candidates:
        if c.is_file():
            return c
    return None


def winlator_preset_values(layout):
    """[(section, key, value)] of the preset, in file order."""
    path = find_winlator_preset(layout)
    text = path.read_text(encoding="utf-8-sig") if path else WINLATOR_PRESET_FALLBACK
    doc = IniDocument(text)
    out = []
    for section in doc.sections():
        for key, value in doc.items(section):
            out.append((section, key, value))
    return out, (str(path) if path else "")


def apply_winlator_preset(layout):
    """Writes the preset values into config.ini (creates it from the default template when missing).
    Keeps Iso, Dlls, Enabled, AssetOverridesFolder, comments and unknown keys. Returns the list of changes."""
    path = layout.config
    doc = IniDocument.load(path, DEFAULT_CONFIG)
    values, source = winlator_preset_values(layout)
    changes = []
    for section, key, value in values:
        if (section.lower(), key.lower()) in PRESET_KEEP:
            continue
        before = doc.get(section, key)
        # Use the section names of config.ini (capitalised like the template) when the section is new.
        section_name = {"game": "Game", "mods": "Mods", "video": "Video", "runtime": "Runtime"}.get(
            section.lower(), section)
        if before != value:
            doc.set(section_name, key, value)
            changes.append((section_name, key, before, value))
    doc.save(path)
    return {"changes": changes, "source": source}


# ---------------------------------------------------------------------------------------------------------------
# Diagnostics and safe subprocesses (launcher_debug.log)
# ---------------------------------------------------------------------------------------------------------------

_debug_lock = threading.Lock()
_debug_path = None
DEBUG_LOG_MAX = 256 * 1024


def debug_log_path():
    """launcher_debug.log next to the launcher program (or in launcher/ when run from source)."""
    global _debug_path
    if _debug_path is None:
        if getattr(sys, "frozen", False):
            folder = Path(sys.executable).resolve().parent
        else:
            folder = Path(__file__).resolve().parent
        _debug_path = folder / "launcher_debug.log"
    return _debug_path


def debug_log(message):
    """Appends one line to launcher_debug.log. Never raises; keeps the file capped (starts again when too big)."""
    if os.environ.get("URBAN_LAUNCHER_NO_LOG"):
        return
    try:
        path = debug_log_path()
        stamp = time.strftime("%Y-%m-%d %H:%M:%S")
        line = "%s.%03d [%s] %s\n" % (stamp, int((time.time() % 1) * 1000), threading.current_thread().name,
                                     str(message).replace("\n", " ")[:2000])
        with _debug_lock:
            mode = "a"
            try:
                if path.stat().st_size > DEBUG_LOG_MAX:
                    mode = "w"
            except OSError:
                pass
            with open(path, mode, encoding="utf-8", errors="replace") as f:
                f.write(line)
    except Exception:
        pass


def hidden_subprocess_kwargs():
    """Keyword arguments so a child process never waits for input and never opens a console window.

    In a PyInstaller windowed (--noconsole) program sys.stdin/stdout/stderr are None, so children get DEVNULL."""
    kwargs = {"stdin": subprocess.DEVNULL, "stdout": subprocess.DEVNULL, "stderr": subprocess.DEVNULL}
    if WINDOWS:
        kwargs["creationflags"] = getattr(subprocess, "CREATE_NO_WINDOW", 0x08000000)
    return kwargs


def run_hidden(cmd, timeout=20, capture=False, cwd=None):
    """subprocess.run that cannot hang a windowed launcher: DEVNULL streams, no console window, always a timeout.

    Returns the CompletedProcess, or None on error / timeout."""
    kwargs = hidden_subprocess_kwargs()
    if capture:
        kwargs.update(stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, errors="replace")
    started = time.time()
    try:
        return subprocess.run([str(c) for c in cmd], timeout=timeout, cwd=cwd, **kwargs)
    except subprocess.TimeoutExpired:
        debug_log("timeout after %.1fs: %s" % (time.time() - started, cmd))
        return None
    except Exception as error:
        debug_log("could not run %s: %s" % (cmd, error))
        return None


# Disc image checks are cached by (path, size, modification time): refreshing the window never re-reads a disc.
_iso_cache = {}
_iso_cache_lock = threading.Lock()
_inspect_iso_uncached = inspect_iso


def inspect_iso(path):  # noqa: F811
    if not path or not str(path).strip():
        return _inspect_iso_uncached(path)
    try:
        st = os.stat(str(path))
        key = (os.path.normcase(os.path.abspath(str(path))), st.st_size, st.st_mtime_ns)
    except (OSError, ValueError):
        return _inspect_iso_uncached(path)
    with _iso_cache_lock:
        hit = _iso_cache.get(key)
    if hit is not None:
        return dict(hit)
    started = time.time()
    result = _inspect_iso_uncached(path)
    took = time.time() - started
    if took > 1.0:
        debug_log("inspect_iso %s took %.1fs" % (path, took))
    with _iso_cache_lock:
        if len(_iso_cache) > 64:
            _iso_cache.clear()
        _iso_cache[key] = dict(result)
    return result
