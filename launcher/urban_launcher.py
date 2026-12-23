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
    "Game/Iso": "", "Mods/Enabled": "", "Mods/Dlls": "", "Mods/AllowModdedDisc": "0", "Mods/AssetOverrides": "1",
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


class Api:
    """Methods called from the page (window.pywebview.api.<name>, or POST /api/<name> in browser mode)."""

    def __init__(self, layout):
        self.layout = layout
        self.window = None
        self.job = core.BuildJob()
        self.game_proc = None
        self.lock = threading.RLock()
        self._settings_written = False

    # -- settings files ------------------------------------------------------------------------------------------
    def ensure_settings(self):
        """Lets urban.exe write/complete the files once (--write-settings), else writes the default templates."""
        if self._settings_written:
            return
        self._settings_written = True
        lay = self.layout
        if not lay.game_dir.exists():
            return
        exe = lay.exe
        if exe.exists() and (not lay.config.exists() or not lay.controls.exists()):
            try:
                subprocess.run([str(exe), "--write-settings"], cwd=str(lay.game_dir), timeout=60,
                               stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            except Exception:
                pass
        if not lay.config.exists():
            lay.config.write_bytes(core.DEFAULT_CONFIG.encode("utf-8"))  # keep LF, as urban.exe writes it
        if not lay.controls.exists():
            lay.controls.write_bytes(core.default_controls().encode("utf-8"))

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
        if self.window is not None:
            try:
                import webview
                dialog = webview.FileDialog.FOLDER if kind == "folder" else webview.FileDialog.OPEN
                result = self.window.create_file_dialog(dialog, allow_multiple=False, file_types=file_types)
                return str(result[0]) if result else ""
            except AttributeError:
                try:
                    import webview
                    dialog = webview.FOLDER_DIALOG if kind == "folder" else webview.OPEN_DIALOG
                    result = self.window.create_file_dialog(dialog, allow_multiple=False, file_types=file_types)
                    return str(result[0]) if result else ""
                except Exception:
                    return ""
            except Exception:
                return ""
        # Browser mode: tkinter dialog when available.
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
        except Exception:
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
        if info["kind"] == "modded" and not core.as_bool(cfg.get("Mods", "AllowModdedDisc", "0")):
            return {"ok": False, "needs_modded": True,
                    "error": "This is a modded / Redux disc. Turn on \"Allow Modded / Redux ISOs\" in the Mods tab."}
        try:
            self.game_proc = subprocess.Popen([str(exe)], cwd=str(lay.game_dir))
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
    if not args.browser:
        try:
            import webview
        except ImportError:
            webview = None
        if webview is not None:
            api.window = webview.create_window(
                "Urban Reign PC (Fork launcher v%s)" % core.LAUNCHER_VERSION, str(ui_folder() / "index.html"),
                js_api=api, width=1180, height=800, min_size=(900, 620), background_color="#0f1115")
            webview.start()
            return 0
    serve_browser(api)
    return 0


if __name__ == "__main__":
    sys.exit(main())
