#!/usr/bin/env python3
"""Urban Reign PC Fork launcher (open source) v0.1, by Suco de Fruta/FruitusMaximus.

Game / disc image, controllers (controls.ini, PCSX2 format), mods (DLL/.pnach on/off, fork modding options), graphics
(config.ini [Video]) and Setup & Build (generate + build from your own disc image).

    python launcher/urban_launcher.py                 window (pywebview)
    python launcher/urban_launcher.py --browser       same page in your web browser (no pywebview needed)
    python launcher/urban_launcher.py --game-dir DIR  use DIR as the folder of urban.exe

Based on the structure of thiagordsfx's launcher: "Urban Reign.exe" next to game/urban.exe in a release.
"""
import argparse
import functools
import json
import os
import re
import shutil
import subprocess
import sys
import threading
import time
import webbrowser
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import core  # noqa: E402

HERE = Path(__file__).resolve().parent


def ui_folder():
    base = Path(getattr(sys, "_MEIPASS", HERE))
    for candidate in (base / "ui", HERE / "ui"):
        if (candidate / "index.html").is_file():
            return candidate
    return HERE / "ui"


# config.ini keys the launcher edits, with how their on/off values are written.
CONFIG_KEYS = {
    ("Game", "Iso"), ("Mods", "Enabled"), ("Mods", "Dlls"), ("Mods", "AllowModdedDisc"), ("Mods", "AssetOverrides"),
    ("Mods", "AssetOverridesFolder"), ("Launcher", "Language"),
    *{("Video", k) for k in ("InternalResolution", "StartMaximized", "StartFullscreen", "Renderer", "FXAA",
                             "TextureFiltering", "TrilinearFiltering", "AnisotropicFiltering", "Sharpening",
                             "SharpeningStrength", "ColorCorrection", "Brightness", "Contrast", "Saturation", "Gamma",
                             "TVShader", "ScreenFilter", "Dithering", "BlendingAccuracy", "Stretch", "AspectRatio",
                             "HDTextures", "HDTexturesFolder", "PreloadHDTextures")},
    ("Runtime", "PS2X_SHOW_FPS"), ("Runtime", "URBAN_PROGRESSIVE"), ("Runtime", "URBAN_AUDIO_SAMPLE_BANK_MB"),
}
CONFIG_DEFAULTS = {
    "Game/Iso": "", "Mods/Enabled": "", "Mods/Dlls": "", "Mods/AllowModdedDisc": "1", "Mods/AssetOverrides": "1",
    "Mods/AssetOverridesFolder": "", "Launcher/Language": "en",
    "Video/InternalResolution": "1", "Video/StartMaximized": "0", "Video/StartFullscreen": "0",
    "Video/Renderer": "pcsx2", "Video/FXAA": "1", "Video/TextureFiltering": "2", "Video/TrilinearFiltering": "-1",
    "Video/AnisotropicFiltering": "0", "Video/Sharpening": "0", "Video/SharpeningStrength": "50",
    "Video/ColorCorrection": "0", "Video/Brightness": "50", "Video/Contrast": "50", "Video/Saturation": "50",
    "Video/Gamma": "50", "Video/TVShader": "0", "Video/ScreenFilter": "1", "Video/Dithering": "3",
    "Video/BlendingAccuracy": "1", "Video/Stretch": "0", "Video/AspectRatio": "16:9", "Video/HDTextures": "1",
    "Video/HDTexturesFolder": "", "Video/PreloadHDTextures": "0", "Runtime/PS2X_SHOW_FPS": "0",
    "Runtime/URBAN_PROGRESSIVE": "1", "Runtime/URBAN_AUDIO_SAMPLE_BANK_MB": "",
}


def open_path(path):
    path = Path(path)
    try:
        if core.WINDOWS:
            os.startfile(str(path))  # type: ignore[attr-defined]
        elif sys.platform == "darwin":
            subprocess.Popen(["open", str(path)])
        else:
            subprocess.Popen(["xdg-open", str(path)], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        return True
    except Exception:
        return False


# ---------------------------------------------------------------------------------------------------------------
# Native file / folder dialogs (Windows): comdlg32 / shell32 through ctypes, on a private STA thread.
#
# pywebview 6.2.1 runs every js_api call on a plain Python worker thread and its Windows create_file_dialog() calls
# WinForms OpenFileDialog.ShowDialog() straight from that thread, without marshalling to the WinForms UI thread and
# without an owner window. A common dialog needs an STA thread with a message loop, and without an owner it can open
# behind the launcher, which then looks frozen. This dialog runs on its own STA thread, is owned by the launcher
# window (modal, always in front) and never touches the WebView2 / WinForms UI thread.
# ---------------------------------------------------------------------------------------------------------------

_dialog_lock = threading.Lock()


def _launcher_hwnd(title_part="Urban Reign"):
    """Handle of the launcher's top window (0 if not found)."""
    if not core.WINDOWS:
        return 0
    try:
        import ctypes
        from ctypes import wintypes
        user32 = ctypes.windll.user32
        pid = os.getpid()
        found = []

        @ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
        def callback(hwnd, _lparam):
            owner_pid = wintypes.DWORD()
            user32.GetWindowThreadProcessId(hwnd, ctypes.byref(owner_pid))
            if owner_pid.value == pid and user32.IsWindowVisible(hwnd):
                length = user32.GetWindowTextLengthW(hwnd)
                buf = ctypes.create_unicode_buffer(length + 1)
                user32.GetWindowTextW(hwnd, buf, length + 1)
                if title_part.lower() in buf.value.lower():
                    found.append(hwnd)
                    return False
            return True

        user32.EnumWindows(callback, 0)
        if found:
            return found[0]
        hwnd = user32.GetForegroundWindow()
        return hwnd or 0
    except Exception as error:
        core.debug_log("launcher window handle not found: %s" % error)
        return 0


def _win_open_file(title, owner):
    import ctypes
    from ctypes import wintypes

    class OPENFILENAMEW(ctypes.Structure):
        _fields_ = [("lStructSize", wintypes.DWORD), ("hwndOwner", wintypes.HWND), ("hInstance", wintypes.HINSTANCE),
                    ("lpstrFilter", wintypes.LPCWSTR), ("lpstrCustomFilter", wintypes.LPWSTR),
                    ("nMaxCustFilter", wintypes.DWORD), ("nFilterIndex", wintypes.DWORD),
                    ("lpstrFile", wintypes.LPWSTR), ("nMaxFile", wintypes.DWORD),
                    ("lpstrFileTitle", wintypes.LPWSTR), ("nMaxFileTitle", wintypes.DWORD),
                    ("lpstrInitialDir", wintypes.LPCWSTR), ("lpstrTitle", wintypes.LPCWSTR),
                    ("Flags", wintypes.DWORD), ("nFileOffset", wintypes.WORD), ("nFileExtension", wintypes.WORD),
                    ("lpstrDefExt", wintypes.LPCWSTR), ("lCustData", wintypes.LPARAM), ("lpfnHook", wintypes.LPVOID),
                    ("lpTemplateName", wintypes.LPCWSTR), ("pvReserved", wintypes.LPVOID),
                    ("dwReserved", wintypes.DWORD), ("FlagsEx", wintypes.DWORD)]

    OFN_HIDEREADONLY = 0x4
    OFN_NOCHANGEDIR = 0x8
    OFN_PATHMUSTEXIST = 0x800
    OFN_FILEMUSTEXIST = 0x1000
    OFN_EXPLORER = 0x80000
    buf = ctypes.create_unicode_buffer(32768)
    ofn = OPENFILENAMEW()
    ofn.lStructSize = ctypes.sizeof(OPENFILENAMEW)
    ofn.hwndOwner = owner or None
    ofn.lpstrFilter = "Disc images (*.iso;*.bin;*.img)\0*.iso;*.ISO;*.bin;*.img\0All files (*.*)\0*.*\0\0"
    ofn.nFilterIndex = 1
    ofn.lpstrFile = ctypes.cast(buf, wintypes.LPWSTR)
    ofn.nMaxFile = 32768
    ofn.lpstrTitle = title
    ofn.Flags = OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY
    comdlg32 = ctypes.windll.comdlg32
    comdlg32.GetOpenFileNameW.argtypes = [ctypes.POINTER(OPENFILENAMEW)]
    comdlg32.GetOpenFileNameW.restype = wintypes.BOOL
    if owner:
        ctypes.windll.user32.SetForegroundWindow(owner)
    ok = comdlg32.GetOpenFileNameW(ctypes.byref(ofn))
    return buf.value if ok else ""


def _win_pick_folder(title, owner):
    import ctypes
    from ctypes import wintypes

    ole32 = ctypes.windll.ole32
    shell32 = ctypes.windll.shell32
    FOS_PICKFOLDERS = 0x20
    FOS_FORCEFILESYSTEM = 0x40
    SIGDN_FILESYSPATH = 0x80058000

    class GUID(ctypes.Structure):
        _fields_ = [("Data1", wintypes.DWORD), ("Data2", wintypes.WORD), ("Data3", wintypes.WORD),
                    ("Data4", ctypes.c_ubyte * 8)]

    def guid(text):
        import uuid
        u = uuid.UUID(text)
        g = GUID()
        g.Data1, g.Data2, g.Data3 = u.fields[0], u.fields[1], u.fields[2]
        rest = u.bytes[8:]
        for i in range(8):
            g.Data4[i] = rest[i]
        return g

    def method(ptr, index, *argtypes):
        vtable = ctypes.cast(ptr, ctypes.POINTER(ctypes.POINTER(ctypes.c_void_p))).contents
        proto = ctypes.WINFUNCTYPE(ctypes.HRESULT, ctypes.c_void_p, *argtypes)
        return proto(vtable[index])

    clsid = guid("DC1C5A9C-E88A-4DDE-A5A1-60F82A20AEF7")  # FileOpenDialog
    iid = guid("D57C7288-D4AD-4768-BE02-9D969532D960")    # IFileOpenDialog
    dialog = ctypes.c_void_p()
    ole32.CoCreateInstance.argtypes = [ctypes.POINTER(GUID), ctypes.c_void_p, wintypes.DWORD, ctypes.POINTER(GUID),
                                       ctypes.POINTER(ctypes.c_void_p)]
    hr = ole32.CoCreateInstance(ctypes.byref(clsid), None, 1, ctypes.byref(iid), ctypes.byref(dialog))
    if hr != 0 or not dialog:
        raise OSError("FileOpenDialog not available (0x%08x)" % (hr & 0xFFFFFFFF))
    try:
        options = wintypes.DWORD()
        method(dialog, 10, ctypes.POINTER(wintypes.DWORD))(dialog, ctypes.byref(options))  # GetOptions
        method(dialog, 9, wintypes.DWORD)(dialog, options.value | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM)  # SetOptions
        method(dialog, 17, wintypes.LPCWSTR)(dialog, title)  # SetTitle
        if owner:
            ctypes.windll.user32.SetForegroundWindow(owner)
        hr = method(dialog, 3, wintypes.HWND)(dialog, owner or None)  # Show
        if hr != 0:
            return ""  # cancelled
        item = ctypes.c_void_p()
        hr = method(dialog, 20, ctypes.POINTER(ctypes.c_void_p))(dialog, ctypes.byref(item))  # GetResult
        if hr != 0 or not item:
            return ""
        try:
            name = wintypes.LPWSTR()
            hr = method(item, 5, wintypes.DWORD, ctypes.POINTER(wintypes.LPWSTR))(item, SIGDN_FILESYSPATH,
                                                                                 ctypes.byref(name))  # GetDisplayName
            if hr != 0 or not name:
                return ""
            value = name.value or ""
            ole32.CoTaskMemFree(name)
            return value
        finally:
            method(item, 2)(item)  # Release
    finally:
        method(dialog, 2)(dialog)  # Release


def native_dialog(kind, title):
    """Windows file (kind='file') or folder (kind='folder') dialog on its own STA thread. Returns '' if cancelled."""
    import ctypes
    result = {"path": ""}
    owner = _launcher_hwnd()

    def run():
        ole32 = ctypes.windll.ole32
        hr = ole32.CoInitializeEx(None, 0x2 | 0x4)  # STA, disable OLE1 DDE
        try:
            if kind == "folder":
                try:
                    result["path"] = _win_pick_folder(title, owner)
                except Exception as error:
                    core.debug_log("folder dialog (IFileOpenDialog) failed: %s" % error)
                    result["path"] = _tk_dialog(kind, title)
            else:
                result["path"] = _win_open_file(title, owner)
        except Exception as error:
            core.debug_log("native dialog failed: %s" % error)
            result["error"] = error
        finally:
            if hr in (0, 1):
                ole32.CoUninitialize()

    thread = threading.Thread(target=run, name="ur-file-dialog", daemon=True)
    started = time.time()
    thread.start()
    thread.join()
    core.debug_log("native %s dialog closed after %.1fs: %s" % (kind, time.time() - started, result["path"] or "-"))
    if "error" in result:
        return _tk_dialog(kind, title)
    return result["path"]


def _tk_dialog(kind, title):
    try:
        import tkinter
        from tkinter import filedialog
        root = tkinter.Tk()
        root.withdraw()
        root.attributes("-topmost", True)
        if kind == "folder":
            chosen = filedialog.askdirectory(title=title)
        else:
            chosen = filedialog.askopenfilename(title=title, filetypes=[("Disc images", "*.iso *.ISO *.bin *.img"),
                                                                        ("All files", "*.*")])
        root.destroy()
        return chosen or ""
    except Exception as error:
        core.debug_log("tk dialog failed: %s" % error)
        return ""


class Api:
    """Methods called from the page (window.pywebview.api.<name>, or POST /api/<name> in browser mode)."""

    def __init__(self, layout):
        self.layout = layout
        self._window = None
        self.job = core.BuildJob()
        self.game_proc = None
        self.lock = threading.RLock()
        self._settings_written = False

    # -- settings files ------------------------------------------------------------------------------------------
    def ensure_settings(self):
        """Writes the default config.ini / controls.ini templates when they are missing.

        urban.exe writes (or completes) the same files with the same defaults when it starts, so the launcher does not
        run "urban.exe --write-settings" here: starting the 79 MB game program made the first load slow on some PCs."""
        if self._settings_written:
            return
        self._settings_written = True
        lay = self.layout
        try:
            if not lay.game_dir.exists():
                return
            if not lay.config.exists():
                lay.config.write_bytes(core.DEFAULT_CONFIG.encode("utf-8"))  # keep LF, as urban.exe writes it
            if not lay.controls.exists():
                lay.controls.write_bytes(core.default_controls().encode("utf-8"))
        except OSError as error:
            core.debug_log("could not write default settings: %s" % error)

    def config_doc(self):
        self.ensure_settings()
        return core.IniDocument.load(self.layout.config, core.DEFAULT_CONFIG)

    def controls_doc(self):
        self.ensure_settings()
        return core.IniDocument.load(self.layout.controls, core.default_controls())

    # -- state ---------------------------------------------------------------------------------------------------
    def get_state(self):
        with self.lock:
            lay = self.layout
            cfg = self.config_doc()
            ctl = self.controls_doc()
            config = {}
            for section, key in sorted(CONFIG_KEYS):
                value = cfg.get(section, key)
                config["%s/%s" % (section, key)] = CONFIG_DEFAULTS.get("%s/%s" % (section, key), "") \
                    if value is None else value

            iso_value = config["Game/Iso"]
            iso_path = core.resolve_iso(lay, iso_value)
            auto_iso = None
            if iso_path is None:
                auto_iso = core.find_iso_near(lay)
                iso_path = auto_iso
            iso = core.inspect_iso(iso_path) if iso_path else core.inspect_iso(None)
            iso["auto"] = auto_iso is not None
            iso["configured"] = iso_value

            mods = core.scan_mods(lay.mods)
            dlls_on = core.split_list(config["Mods/Dlls"])
            pnach_on = core.split_list(config["Mods/Enabled"])
            for m in mods["dll"]:
                m["enabled"] = m["id"].lower() in [x.lower() for x in dlls_on]
            for m in mods["pnach"]:
                m["enabled"] = m["id"].lower() in [x.lower() for x in pnach_on]
            known_dll = {m["id"].lower() for m in mods["dll"]}
            known_pnach = {m["id"].lower() for m in mods["pnach"]}
            missing = [x for x in dlls_on if x.lower() not in known_dll] + \
                      [x for x in pnach_on if x.lower() not in known_pnach]

            overrides = core.count_overrides(core.override_roots(lay, config["Mods/AssetOverridesFolder"]))
            exe = lay.exe
            return {
                "launcher": {"version": core.LAUNCHER_VERSION, "author": core.LAUNCHER_AUTHOR,
                             "windows": core.WINDOWS, "frozen": bool(getattr(sys, "frozen", False))},
                "layout": {"kind": lay.kind, "game_dir": str(lay.game_dir), "repo_root": str(lay.repo_root or ""),
                           "exe": str(exe), "exe_name": exe.name, "exe_ready": exe.exists(),
                           "config": str(lay.config), "controls": str(lay.controls), "mods_dir": str(lay.mods)},
                "config": config,
                "iso": iso,
                "mods": mods,
                "mods_missing": missing,
                "active_mods": sum(1 for m in mods["dll"] if m["enabled"]) + sum(1 for m in mods["pnach"]
                                                                              if m["enabled"]),
                "overrides": overrides,
                "controls": self.controls_state(ctl),
                "game_running": self.game_running(),
            }

    def controls_state(self, ctl):
        pads = []
        for n in range(1, core.PAD_COUNT + 1):
            section = "Pad%d" % n
            items = ctl.items(section)
            options, bindings = {}, {}
            motors = {}
            for key, value in items:
                lk = key.lower()
                match_button = next((b for b in core.BUTTON_KEYS if b.lower() == lk), None)
                if match_button:
                    bindings.setdefault(match_button, []).append(value)
                elif lk in ("largemotor", "smallmotor"):
                    motors[lk] = value
                else:
                    opt = next((o for o in core.PAD_OPTIONS if o.lower() == lk), None)
                    if opt:
                        options[opt] = value
            device = ""
            for values in list(bindings.values()) + [[v] for v in motors.values()]:
                for v in values:
                    m = re.match(r"SDL-(\d+)/", v)
                    if m:
                        device = "SDL-%s" % m.group(1)
                        break
                if device:
                    break
            if not device:
                device = "SDL-%d" % (n - 1)
            pads.append({"index": n, "options": options, "bindings": bindings, "motors": motors,
                         "vibration": "largemotor" in motors or "smallmotor" in motors, "device": device,
                         "present": bool(items)})
        return {
            "sdl": core.as_bool(ctl.get("InputSources", "SDL", "true"), True),
            "multitap1": core.as_bool(ctl.get("Pad", "MultitapPort1", "false")),
            "multitap2": core.as_bool(ctl.get("Pad", "MultitapPort2", "true"), True),
            "pads": pads,
        }

    # -- config.ini ----------------------------------------------------------------------------------------------
    def set_config(self, section, key, value):
        if (section, key) not in CONFIG_KEYS:
            return {"ok": False, "error": "Unknown setting %s/%s" % (section, key)}
        with self.lock:
            doc = self.config_doc()
            doc.set(section, key, "" if value is None else str(value))
            doc.save(self.layout.config)
        return {"ok": True}

    def set_iso(self, path):
        info = core.inspect_iso(path)
        if not info["ok"]:
            return {"ok": False, "iso": info, "error": info["message"]}
        self.set_config("Game", "Iso", str(Path(path).resolve()))
        return {"ok": True, "iso": info}

    def toggle_mod(self, kind, name, enabled):
        key = "Dlls" if kind == "dll" else "Enabled"
        with self.lock:
            doc = self.config_doc()
            items = core.set_list_member(doc, "Mods", key, name, bool(enabled))
            doc.save(self.layout.config)
        return {"ok": True, "list": items}

    def remove_missing_mods(self):
        with self.lock:
            mods = core.scan_mods(self.layout.mods)
            doc = self.config_doc()
            for key, kind in (("Dlls", "dll"), ("Enabled", "pnach")):
                known = {m["id"].lower() for m in mods[kind]}
                kept = [x for x in core.split_list(doc.get("Mods", key, "")) if x.lower() in known]
                doc.set("Mods", key, core.join_list(kept))
            doc.save(self.layout.config)
        return {"ok": True}

    # -- controls.ini --------------------------------------------------------------------------------------------
    def set_control(self, section, key, value):
        allowed = {("InputSources", "SDL"), ("Pad", "MultitapPort1"), ("Pad", "MultitapPort2")}
        ok = (section, key) in allowed or (re.fullmatch(r"Pad[1-8]", section) and key in core.PAD_OPTIONS)
        if not ok:
            return {"ok": False, "error": "Unknown control setting"}
        with self.lock:
            doc = self.controls_doc()
            doc.set(section, key, value, spaced=True)
            doc.save(self.layout.controls)
        return {"ok": True}

    def set_bindings(self, pad, button, bindings):
        pad = int(pad)
        if not 1 <= pad <= core.PAD_COUNT or button not in core.BUTTON_KEYS:
            return {"ok": False, "error": "Unknown pad or button"}
        with self.lock:
            doc = self.controls_doc()
            doc.set_many("Pad%d" % pad, button, list(bindings or []))
            doc.save(self.layout.controls)
        return {"ok": True}

    def add_binding(self, pad, button, binding):
        pad = int(pad)
        if not 1 <= pad <= core.PAD_COUNT or button not in core.BUTTON_KEYS or not str(binding).strip():
            return {"ok": False, "error": "Unknown pad or button"}
        with self.lock:
            doc = self.controls_doc()
            current = doc.get_all("Pad%d" % pad, button)
            if binding not in current:
                current.append(binding)
            doc.set_many("Pad%d" % pad, button, current)
            doc.save(self.layout.controls)
        return {"ok": True}

    def set_device(self, pad, device):
        """Moves this pad's controller bindings and vibration to another controller (SDL-0..SDL-7)."""
        pad = int(pad)
        m = re.fullmatch(r"SDL-([0-7])", str(device))
        if not 1 <= pad <= core.PAD_COUNT or not m:
            return {"ok": False, "error": "Unknown pad or controller"}
        with self.lock:
            doc = self.controls_doc()
            section = "Pad%d" % pad
            for key in core.BUTTON_KEYS + ["LargeMotor", "SmallMotor"]:
                values = doc.get_all(section, key)
                if values:
                    doc.set_many(section, key, [re.sub(r"^SDL-\d+/", "SDL-%s/" % m.group(1), v) for v in values])
            doc.save(self.layout.controls)
        return {"ok": True}

    def set_vibration(self, pad, enabled, device=None):
        pad = int(pad)
        if not 1 <= pad <= core.PAD_COUNT:
            return {"ok": False}
        with self.lock:
            doc = self.controls_doc()
            section = "Pad%d" % pad
            if enabled:
                dev = device if device and re.fullmatch(r"SDL-[0-7]", str(device)) else None
                if not dev:
                    for key in core.BUTTON_KEYS:
                        for v in doc.get_all(section, key):
                            mm = re.match(r"SDL-(\d+)/", v)
                            if mm:
                                dev = "SDL-%s" % mm.group(1)
                                break
                        if dev:
                            break
                dev = dev or "SDL-%d" % (pad - 1)
                doc.set(section, "LargeMotor", dev + "/LargeMotor", spaced=True)
                doc.set(section, "SmallMotor", dev + "/SmallMotor", spaced=True)
            else:
                bounds_keys = [k for k, _ in doc.items(section)]
                for key in ("LargeMotor", "SmallMotor"):
                    if key in bounds_keys:
                        # Removing the line turns vibration off (controls.ini comment).
                        lines = doc.lines
                        start, end = doc._section_bounds(section)
                        for i in reversed(range(start, end)):
                            parsed = doc._key_of(lines[i])
                            if parsed and parsed[0].lower() == key.lower():
                                del lines[i]
            doc.save(self.layout.controls)
        return {"ok": True}

    def apply_preset(self, pad, preset, device=None):
        """preset: 'keyboard' (player 1 keyboard defaults + controller), 'gamepad' (controller only) or 'reset'."""
        pad = int(pad)
        if not 1 <= pad <= core.PAD_COUNT:
            return {"ok": False}
        n = None
        if device and re.fullmatch(r"SDL-[0-7]", str(device)):
            n = int(str(device)[-1])
        with self.lock:
            doc = self.controls_doc()
            section = "Pad%d" % pad
            if preset == "reset" or n is None:
                settings = core.default_pad_settings(pad - 1)
            else:
                settings = core.default_pad_settings(n)
                if preset == "keyboard":
                    merged = []
                    for key, kb, element in core.PAD_BUTTONS:
                        if kb:
                            merged.append((key, kb))
                        merged.append((key, "SDL-%d/%s" % (n, element)))
                    settings = [s for s in settings if s[0] not in core.BUTTON_KEYS]
                    # keep the option order of the defaults: options first, then buttons, then motors
                    head = [s for s in settings if s[0] in core.PAD_OPTIONS]
                    tail = [s for s in settings if s[0] not in core.PAD_OPTIONS]
                    settings = head + merged + tail
                elif preset == "gamepad":
                    settings = [s for s in settings if not s[1].startswith("Keyboard/")]
            lines = ["%s = %s" % (k, v) for k, v in settings]
            if section.lower() not in doc.sections():
                doc.lines.append("")
            doc.replace_section_body(section, lines)
            doc.save(self.layout.controls)
        return {"ok": True}

    # -- dialogs and folders -------------------------------------------------------------------------------------
    def _dialog(self, kind, title, file_types=()):
        core.debug_log("dialog %s: open" % kind)
        if core.WINDOWS:
            # Own STA thread + native dialog owned by the launcher window (see native_dialog).
            with _dialog_lock:
                chosen = native_dialog(kind, title)
        elif self._window is not None and not core.WINDOWS:
            chosen = self._pywebview_dialog(kind, file_types)
        else:
            chosen = _tk_dialog(kind, title)
        core.debug_log("dialog %s: chosen %s" % (kind, chosen or "(cancelled)"))
        return chosen

    def _pywebview_dialog(self, kind, file_types=()):
        try:
            import webview
            try:
                dialog = webview.FileDialog.FOLDER if kind == "folder" else webview.FileDialog.OPEN
            except AttributeError:
                dialog = webview.FOLDER_DIALOG if kind == "folder" else webview.OPEN_DIALOG
            result = self._window.create_file_dialog(dialog, allow_multiple=False, file_types=file_types)
            return str(result[0]) if result else ""
        except Exception as error:
            core.debug_log("pywebview dialog failed: %s" % error)
            return ""

    def pick_iso(self):
        chosen = self._dialog("file", "Choose your Urban Reign disc image", ("Disc images (*.iso;*.bin;*.img)",
                                                                            "All files (*.*)"))
        if not chosen:
            return {"ok": False, "cancelled": True}
        return self.set_iso(chosen)

    def pick_folder(self, section, key):
        chosen = self._dialog("folder", "Choose a folder")
        if not chosen:
            return {"ok": False, "cancelled": True}
        self.set_config(section, key, str(Path(chosen).resolve()))
        return {"ok": True, "path": chosen}

    def open_folder(self, which):
        lay = self.layout
        cfg = self.config_doc()
        if which == "game":
            path = lay.game_dir
        elif which == "mods":
            path = lay.mods
        elif which == "overrides":
            roots = core.override_roots(lay, cfg.get("Mods", "AssetOverridesFolder", ""))
            path = roots[0]
            for sub in ("DVD000", "DVD001"):
                (path / sub).mkdir(parents=True, exist_ok=True)
        elif which == "repo":
            path = lay.repo_root
        elif which == "textures":
            path = lay.game_dir / "textures"
        else:
            return {"ok": False}
        if path is None:
            return {"ok": False, "error": "Folder not available"}
        path = Path(path)
        path.mkdir(parents=True, exist_ok=True)
        return {"ok": open_path(path), "path": str(path)}

    def open_url(self, url):
        if url in (core.VS_BUILDTOOLS_URL,):
            webbrowser.open(url)
            return {"ok": True}
        return {"ok": False}

    # -- play ----------------------------------------------------------------------------------------------------
    def debug_log(self, message):
        """The page reports slow or failed calls here (launcher_debug.log)."""
        core.debug_log("page: %s" % str(message)[:500])
        return {"ok": True}

    def game_running(self):
        return self.game_proc is not None and self.game_proc.poll() is None

    def play(self):
        lay = self.layout
        exe = lay.exe
        if not exe.exists():
            return {"ok": False, "error": "%s is not built yet. Use the Setup & Build tab." % exe.name}
        if self.game_running():
            return {"ok": False, "error": "The game is already running."}
        cfg = self.config_doc()
        iso_value = cfg.get("Game", "Iso", "")
        iso_path = core.resolve_iso(lay, iso_value) if iso_value else core.find_iso_near(lay)
        info = core.inspect_iso(iso_path) if iso_path else core.inspect_iso(None)
        if not info["ok"]:
            return {"ok": False, "error": "Choose your Urban Reign disc image first." if info["kind"] == "missing"
                    else info["message"]}
        if info["kind"] == "modded" and not core.as_bool(cfg.get("Mods", "AllowModdedDisc", "1")):
            return {"ok": False, "needs_modded": True,
                    "error": "This is a modded / Redux disc. Turn on \"Allow Modded / Redux ISOs\" in the Mods tab."}
        try:
            flags = {"creationflags": getattr(subprocess, "CREATE_NO_WINDOW", 0x08000000)} if core.WINDOWS else {}
            self.game_proc = subprocess.Popen([str(exe)], cwd=str(lay.game_dir), stdin=subprocess.DEVNULL, **flags)
        except Exception as error:
            return {"ok": False, "error": "Could not start the game: %s" % error}
        return {"ok": True}

    # -- build ---------------------------------------------------------------------------------------------------
    def prerequisites(self):
        return {"checks": core.check_prerequisites(self.layout), "winget": bool(shutil.which("winget")),
                "windows": core.WINDOWS, "winget_command": core.WINGET_VS_COMMAND,
                "vs_url": core.VS_BUILDTOOLS_URL}

    def install_build_tools(self):
        if not core.WINDOWS:
            return {"ok": False, "error": "Only on Windows."}
        if not shutil.which("winget"):
            webbrowser.open(core.VS_BUILDTOOLS_URL)
            return {"ok": True, "manual": True}
        script = ("winget install --id Microsoft.VisualStudio.2022.BuildTools -e --accept-source-agreements "
                  "--accept-package-agreements --override \"--quiet --wait --add "
                  "Microsoft.VisualStudio.Workload.VCTools --includeRecommended\" & echo. & "
                  "echo Done. You can close this window and press Check again in the launcher. & pause")
        try:
            subprocess.Popen(["cmd.exe", "/c", "start", "Install Visual Studio C++ tools", "cmd.exe", "/k", script],
                             cwd=str(self.layout.repo_root or self.layout.game_dir))
        except Exception as error:
            return {"ok": False, "error": str(error)}
        return {"ok": True}

    def start_build(self, force_generate=False):
        lay = self.layout
        repo = lay.repo_root
        if not repo:
            return {"ok": False, "error": "Building needs the source folder (the repository with build.py)."}
        if self.job.running:
            return {"ok": False, "error": "A build is already running."}
        python = core.python_for_build()
        if not python:
            return {"ok": False, "error": "Python 3.10 or newer is needed to build."}
        cfg = self.config_doc()
        iso_value = cfg.get("Game", "Iso", "")
        iso_path = core.resolve_iso(lay, iso_value) if iso_value else core.find_iso_near(lay)
        generated = (repo / "generated" / "register_functions.cpp").exists()
        commands = []
        env = dict(os.environ, PYTHONUNBUFFERED="1", PYTHONIOENCODING="utf-8")
        if force_generate or not generated:
            info = core.inspect_iso(iso_path) if iso_path else core.inspect_iso(None)
            if not info["ok"]:
                return {"ok": False, "error": "Choose your Urban Reign (USA) disc image first."}
            if info["kind"] != "vanilla":
                return {"ok": False, "error": "The game code must be generated from the original Urban Reign (USA) "
                                             "disc. Modded / Redux discs can be played afterwards."}
            commands.append(("Generate the game code from your disc image", [*python, "build.py", "generate", "--iso",
                                                                         str(iso_path)]))
        commands.append(("Build the game", [*python, "build.py", "build"]))
        self.job.start(commands, repo, env)
        return {"ok": True}

    def build_log(self, since=0):
        snap = self.job.snapshot(since)
        snap["exe_ready"] = self.layout.exe.exists()
        return snap

    def cancel_build(self):
        return {"ok": self.job.cancel()}


# ---------------------------------------------------------------------------------------------------------------
# Browser fallback (no pywebview): serves ui/ and forwards POST /api/<method>.
# ---------------------------------------------------------------------------------------------------------------

def _logged(name, func):
    @functools.wraps(func)
    def wrapper(*args, **kwargs):
        started = time.time()
        core.debug_log("call %s start" % name)
        try:
            return func(*args, **kwargs)
        except Exception as error:
            core.debug_log("call %s failed: %r" % (name, error))
            raise
        finally:
            took = time.time() - started
            core.debug_log("call %s end %.2fs%s" % (name, took, " (SLOW)" if took > 2 else ""))
    return wrapper


def install_api_logging(api):
    """Wraps the API methods of this instance so every call is timed in launcher_debug.log."""
    for name in dir(api):
        if name.startswith("_") or name == "debug_log":
            continue
        attr = getattr(api, name)
        if callable(attr):
            setattr(api, name, _logged(name, attr))
    return api


PUBLIC = {name for name in dir(Api) if not name.startswith("_") and callable(getattr(Api, name))}


def serve_browser(api, open_browser=True):
    ui = ui_folder()

    class Handler(SimpleHTTPRequestHandler):
        def log_message(self, *args):
            pass

        def do_POST(self):
            name = self.path[len("/api/"):] if self.path.startswith("/api/") else ""
            length = int(self.headers.get("Content-Length") or 0)
            body = self.rfile.read(length) if length else b"[]"
            if name not in PUBLIC:
                self.send_error(404)
                return
            try:
                args = json.loads(body or b"[]")
                result = getattr(api, name)(*args)
                data = json.dumps(result).encode("utf-8")
                self.send_response(200)
            except Exception as error:
                data = json.dumps({"ok": False, "error": str(error)}).encode("utf-8")
                self.send_response(500)
            self.send_header("Content-Type", "application/json")
            self.send_header("Content-Length", str(len(data)))
            self.end_headers()
            self.wfile.write(data)

    handler = functools.partial(Handler, directory=str(ui))
    server = ThreadingHTTPServer(("127.0.0.1", 0), handler)
    url = "http://127.0.0.1:%d/index.html" % server.server_address[1]
    print("Urban Reign launcher: %s" % url, flush=True)
    if open_browser:
        webbrowser.open(url)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass


def main(argv=None):
    parser = argparse.ArgumentParser(description="Urban Reign PC Fork launcher")
    parser.add_argument("--browser", action="store_true", help="open in the web browser instead of a window")
    parser.add_argument("--game-dir", help="folder of urban.exe (settings, mods)")
    parser.add_argument("--print-layout", action="store_true", help="print the detected folders and exit")
    args = parser.parse_args(argv)

    layout = core.detect_layout(override=args.game_dir)
    if args.print_layout:
        print(repr(layout))
        return 0
    api = Api(layout)
    core.debug_log("=== launcher start: %s, layout %r" % (sys.executable, layout))
    install_api_logging(api)
    if not args.browser:
        try:
            import webview
        except ImportError:
            webview = None
        if webview is not None:
            api._window = webview.create_window(
                "Urban Reign PC (Fork launcher v%s)" % core.LAUNCHER_VERSION, str(ui_folder() / "index.html"),
                js_api=api, width=1180, height=800, min_size=(900, 620), background_color="#0f1115")
            webview.start()
            return 0
    serve_browser(api)
    return 0


if __name__ == "__main__":
    sys.exit(main())
