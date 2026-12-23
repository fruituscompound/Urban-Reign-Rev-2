"""Tests for the Urban Reign PC Fork launcher (python -m unittest launcher/test_launcher.py or run this file).

Uses the real disc images in /workspace/iso when they are there (skipped otherwise).
"""
import html.parser
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time
import unittest
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPO = HERE.parent
sys.path.insert(0, str(HERE))
import core  # noqa: E402
import urban_launcher  # noqa: E402

VANILLA_ISO = Path("/workspace/iso/Urban Reign (USA).iso")
REDUX_ISO = Path("/workspace/iso/Urban Reign Redux 0.5 (V97).iso")


def read_templates_from_main():
    src = (REPO / "src" / "main.cpp").read_text(encoding="utf-8")
    cfg = re.search(r'kDefaultConfig = R"\((.*?)\)";', src, re.S)
    ctl = re.search(r'kControlsHeader = R"\((.*?)\)";', src, re.S)
    return cfg.group(1) if cfg else None, ctl.group(1) if ctl else None


class TempGame(unittest.TestCase):
    def setUp(self):
        self.tmp = Path(tempfile.mkdtemp(prefix="ur-launcher-test-"))
        self.game = self.tmp / "bin"
        self.game.mkdir()
        self.layout = core.Layout(self.game, None, "custom", HERE)
        self.api = urban_launcher.Api(self.layout)

    def tearDown(self):
        shutil.rmtree(self.tmp, ignore_errors=True)


class TestTemplates(unittest.TestCase):
    def test_templates_match_urban_exe(self):
        if not (REPO / "src" / "main.cpp").exists():
            self.skipTest("source not here")
        cfg, ctl = read_templates_from_main()
        self.assertEqual(cfg, core.DEFAULT_CONFIG)
        self.assertEqual(ctl, core.CONTROLS_HEADER)

    def test_default_controls_match_written_file(self):
        written = REPO / "build" / "linux" / "bin" / "controls.ini"
        if not written.exists():
            self.skipTest("no controls.ini written by urban")
        text = written.read_text(encoding="utf-8")
        if "Keyboard/Up" not in text:
            self.skipTest("not a default file")
        self.assertEqual(text, core.default_controls())


class TestConfig(TempGame):
    def test_roundtrip_unchanged(self):
        doc = core.IniDocument(core.DEFAULT_CONFIG)
        self.assertEqual(doc.text(), core.DEFAULT_CONFIG)
        crlf = core.DEFAULT_CONFIG.replace("\n", "\r\n")
        self.assertEqual(core.IniDocument(crlf).text(), crlf)

    def test_config_keys_preserve_comments_and_unknown(self):
        text = core.DEFAULT_CONFIG + "\n[Custom]\nMyKey=42\n"
        (self.game / "config.ini").write_bytes((text).encode("utf-8"))
        api = self.api
        self.assertTrue(api.set_config("Game", "Iso", r"D:\Games\Urban Reign (USA).iso")["ok"])
        api.set_config("Mods", "Dlls", "MovesetChanger;Rebalanced")
        api.set_config("Mods", "Enabled", "coop.pnach")
        api.set_config("Mods", "AllowModdedDisc", "1")
        api.set_config("Mods", "AssetOverrides", "0")
        api.set_config("Mods", "AssetOverridesFolder", r"E:\My Overrides")
        api.set_config("Video", "InternalResolution", "3")
        api.set_config("Video", "AspectRatio", "4:3")
        api.set_config("Video", "SharpeningStrength", "75")
        out = (self.game / "config.ini").read_text(encoding="utf-8")
        doc = core.IniDocument(out)
        self.assertEqual(doc.get("Game", "Iso"), r"D:\Games\Urban Reign (USA).iso")
        self.assertEqual(doc.get("Mods", "Dlls"), "MovesetChanger;Rebalanced")
        self.assertEqual(doc.get("Mods", "Enabled"), "coop.pnach")
        self.assertEqual(doc.get("Mods", "AllowModdedDisc"), "1")
        self.assertEqual(doc.get("Mods", "AssetOverrides"), "0")
        self.assertEqual(doc.get("Mods", "AssetOverridesFolder"), r"E:\My Overrides")
        self.assertEqual(doc.get("Video", "InternalResolution"), "3")
        self.assertEqual(doc.get("Video", "AspectRatio"), "4:3")
        self.assertEqual(doc.get("Video", "SharpeningStrength"), "75")
        self.assertEqual(doc.get("Custom", "MyKey"), "42")
        # every comment line is still there, in the same order
        comments = lambda s: [l for l in s.splitlines() if l.lstrip().startswith("#")]
        self.assertEqual(comments(out), comments(text))
        self.assertEqual(len(out.splitlines()), len(text.splitlines()))
        # untouched keys keep their defaults
        self.assertEqual(doc.get("Video", "FXAA"), "1")

    def test_commented_runtime_key_is_uncommented_not_duplicated(self):
        (self.game / "config.ini").write_bytes((core.DEFAULT_CONFIG).encode("utf-8"))
        doc = core.IniDocument.load(self.game / "config.ini")
        doc.set("Runtime", "PS2X_MTVU", "0")
        self.assertIn("\nPS2X_MTVU=0\n", doc.text())
        self.assertNotIn("#PS2X_MTVU", doc.text())

    def test_missing_section_and_key_are_added(self):
        (self.game / "config.ini").write_bytes(("[Video]\nFXAA=1\n").encode("utf-8"))
        self.api.set_config("Mods", "Dlls", "Rebalanced")
        doc = core.IniDocument.load(self.game / "config.ini")
        self.assertEqual(doc.get("Mods", "Dlls"), "Rebalanced")
        self.assertEqual(doc.get("Video", "FXAA"), "1")

    def test_unknown_key_refused(self):
        self.assertFalse(self.api.set_config("Video", "NotAKey", "1")["ok"])

    def test_mod_toggle_keeps_order(self):
        (self.game / "config.ini").write_bytes((core.DEFAULT_CONFIG).encode("utf-8"))
        api = self.api
        api.toggle_mod("dll", "CoopTool", True)
        api.toggle_mod("dll", "MovesetChanger", True)
        api.toggle_mod("dll", "Rebalanced", True)
        api.toggle_mod("dll", "MovesetChanger", False)
        api.toggle_mod("dll", "cooptool", True)  # already on, case-insensitive: no duplicate
        doc = core.IniDocument.load(self.game / "config.ini")
        self.assertEqual(doc.get("Mods", "Dlls"), "CoopTool;Rebalanced")
        api.toggle_mod("pnach", "a.pnach", True)
        api.toggle_mod("pnach", "b.pnach", True)
        doc = core.IniDocument.load(self.game / "config.ini")
        self.assertEqual(doc.get("Mods", "Enabled"), "a.pnach;b.pnach")
        self.assertEqual(doc.get("Mods", "Dlls"), "CoopTool;Rebalanced")


class TestControls(TempGame):
    def test_roundtrip_unchanged(self):
        text = core.default_controls()
        self.assertEqual(core.IniDocument(text).text(), text)

    def test_defaults_written_when_missing(self):
        self.api.ensure_settings()
        self.assertEqual((self.game / "controls.ini").read_text(encoding="utf-8"), core.default_controls())

    def test_multitap_vibration_deadzone_bindings(self):
        api = self.api
        api.ensure_settings()
        before = (self.game / "controls.ini").read_text(encoding="utf-8")
        self.assertTrue(api.set_control("Pad", "MultitapPort1", "true")["ok"])
        api.set_control("Pad", "MultitapPort2", "false")
        api.set_control("InputSources", "SDL", "false")
        api.set_control("Pad3", "Deadzone", "0.15")
        api.set_control("Pad3", "Type", "None")
        api.set_bindings(2, "Cross", ["Keyboard/K", "SDL-1/FaceSouth"])
        api.add_binding(2, "Cross", "Pointer-0/LeftButton")
        api.set_bindings(2, "Triangle", [])
        api.set_vibration(4, False)
        after = (self.game / "controls.ini").read_text(encoding="utf-8")
        doc = core.IniDocument(after)
        self.assertEqual(doc.get("Pad", "MultitapPort1"), "true")
        self.assertEqual(doc.get("Pad", "MultitapPort2"), "false")
        self.assertEqual(doc.get("InputSources", "SDL"), "false")
        self.assertEqual(doc.get("Pad3", "Deadzone"), "0.15")
        self.assertEqual(doc.get("Pad3", "Type"), "None")
        self.assertEqual(doc.get_all("Pad2", "Cross"), ["Keyboard/K", "SDL-1/FaceSouth", "Pointer-0/LeftButton"])
        self.assertEqual(doc.get_all("Pad2", "Triangle"), [])
        self.assertEqual(doc.get_all("Pad4", "LargeMotor"), [])
        self.assertEqual(doc.get_all("Pad4", "SmallMotor"), [])
        self.assertEqual(doc.get_all("Pad5", "LargeMotor"), ["SDL-4/LargeMotor"])
        # spacing style of PCSX2 format kept ("Key = value")
        self.assertIn("\nMultitapPort1 = true\n", after)
        self.assertIn("\nCross = Keyboard/K\n", after)
        comments = lambda s: [l for l in s.splitlines() if l.lstrip().startswith("#")]
        self.assertEqual(comments(before), comments(after))
        state = api.get_state()["controls"]
        self.assertTrue(state["multitap1"])
        self.assertFalse(state["multitap2"])
        self.assertFalse(state["sdl"])
        self.assertFalse(state["pads"][3]["vibration"])
        self.assertEqual(state["pads"][1]["bindings"]["Cross"],
                         ["Keyboard/K", "SDL-1/FaceSouth", "Pointer-0/LeftButton"])

    def test_unknown_lines_kept(self):
        text = core.default_controls().replace("[Pad1]\n", "[Pad1]\nMyUnknown = 5\n") + "\n[Extra]\nFoo = bar\n"
        (self.game / "controls.ini").write_bytes((text).encode("utf-8"))
        self.api.set_bindings(1, "Start", ["Keyboard/P"])
        out = (self.game / "controls.ini").read_text(encoding="utf-8")
        self.assertIn("MyUnknown = 5", out)
        self.assertIn("[Extra]\nFoo = bar", out)

    def test_device_change(self):
        api = self.api
        api.ensure_settings()
        api.set_device(2, "SDL-6")
        doc = core.IniDocument.load(self.game / "controls.ini")
        self.assertEqual(doc.get_all("Pad2", "Cross"), ["SDL-6/FaceSouth"])
        self.assertEqual(doc.get_all("Pad2", "LargeMotor"), ["SDL-6/LargeMotor"])
        self.assertEqual(doc.get_all("Pad1", "Cross"), ["Keyboard/Down", "SDL-0/FaceSouth"])
        self.assertEqual(api.get_state()["controls"]["pads"][1]["device"], "SDL-6")
        self.assertFalse(api.set_device(2, "SDL-9")["ok"])

    def test_vibration_back_on(self):
        api = self.api
        api.ensure_settings()
        api.set_vibration(3, False)
        api.set_vibration(3, True, "SDL-3")
        doc = core.IniDocument.load(self.game / "controls.ini")
        self.assertEqual(doc.get_all("Pad3", "LargeMotor"), ["SDL-3/LargeMotor"])

    def test_presets(self):
        api = self.api
        api.ensure_settings()
        api.set_bindings(5, "Cross", ["Keyboard/Z"])
        api.apply_preset(5, "reset")
        doc = core.IniDocument.load(self.game / "controls.ini")
        expected = [v for k, v in core.default_pad_settings(4)]
        got = [v for _, v in doc.items("Pad5")]
        self.assertEqual(got, expected)

        api.apply_preset(5, "gamepad", "SDL-2")
        doc = core.IniDocument.load(self.game / "controls.ini")
        self.assertEqual(doc.get_all("Pad5", "Cross"), ["SDL-2/FaceSouth"])
        self.assertEqual(doc.get_all("Pad5", "LargeMotor"), ["SDL-2/LargeMotor"])

        api.apply_preset(5, "keyboard", "SDL-2")
        doc = core.IniDocument.load(self.game / "controls.ini")
        self.assertEqual(doc.get_all("Pad5", "Cross"), ["Keyboard/Down", "SDL-2/FaceSouth"])
        self.assertEqual(doc.get_all("Pad5", "LUp"), ["Keyboard/W", "SDL-2/-LeftY"])
        # other pads untouched
        self.assertEqual(doc.get_all("Pad6", "Cross"), ["SDL-5/FaceSouth"])


class TestMods(TempGame):
    def test_discovery(self):
        mods = self.game / "mods"
        (mods / "MovesetChanger").mkdir(parents=True)
        (mods / "MovesetChanger" / ("MovesetChanger" + core.LIB_EXT)).write_bytes(b"x")
        (mods / "MovesetChanger" / "mod.json").write_bytes((
            '{"name": "Moveset Changer", "version": "0.4", "author": "Suco de Fruta/FruitusMaximus",'
            ' "description": "Swap movesets.", "description_pt": "Troca movesets."}').encode("utf-8"))
        (mods / "NoJson").mkdir()
        (mods / "NoJson" / ("NoJson" + core.LIB_EXT)).write_bytes(b"x")
        (mods / "NotAMod").mkdir()
        (mods / "NotAMod" / "readme.txt").write_bytes(("x").encode("utf-8"))
        (mods / "coop.pnach").write_bytes(("gametitle=Co-op Story\nauthor=Someone\n").encode("utf-8"))
        (mods / "plain.PNACH").write_bytes(("patch=1,EE,0,word,0\n").encode("utf-8"))
        found = core.scan_mods(mods)
        ids = [m["id"] for m in found["dll"]]
        self.assertEqual(ids, ["MovesetChanger", "NoJson"])
        self.assertEqual(found["dll"][0]["name"], "Moveset Changer")
        self.assertEqual(found["dll"][0]["description_pt"], "Troca movesets.")
        self.assertEqual(found["dll"][1]["name"], "NoJson")
        self.assertEqual(sorted(p["id"].lower() for p in found["pnach"]), ["coop.pnach", "plain.pnach"])
        self.assertIn("Co-op Story", [p["name"] for p in found["pnach"]])

        self.api.toggle_mod("dll", "MovesetChanger", True)
        self.api.toggle_mod("dll", "Gone", True)
        state = self.api.get_state()
        self.assertTrue([m for m in state["mods"]["dll"] if m["id"] == "MovesetChanger"][0]["enabled"])
        self.assertEqual(state["mods_missing"], ["Gone"])
        self.api.remove_missing_mods()
        self.assertEqual(core.IniDocument.load(self.game / "config.ini").get("Mods", "Dlls"), "MovesetChanger")

    def test_overrides_count(self):
        (self.game / "overrides" / "DVD000").mkdir(parents=True)
        (self.game / "overrides" / "DVD001" / "sub").mkdir(parents=True)
        (self.game / "overrides" / "DVD000" / "a.vmd").write_bytes(("x").encode("utf-8"))
        (self.game / "overrides" / "DVD001" / "sub" / "b.bin").write_bytes(("x").encode("utf-8"))
        counts = core.count_overrides(core.override_roots(self.layout, ""))
        self.assertEqual((counts["DVD000"], counts["DVD001"], counts["total"]), (1, 1, 2))


class TestIso(unittest.TestCase):
    @unittest.skipUnless(VANILLA_ISO.exists(), "vanilla ISO not on this machine")
    def test_vanilla(self):
        info = core.inspect_iso(VANILLA_ISO)
        self.assertTrue(info["ok"])
        self.assertEqual(info["kind"], "vanilla")
        self.assertEqual(info["sha256"], core.VANILLA_BOOT_SHA256)

    @unittest.skipUnless(REDUX_ISO.exists(), "redux ISO not on this machine")
    def test_redux(self):
        info = core.inspect_iso(REDUX_ISO)
        self.assertTrue(info["ok"])
        self.assertEqual(info["kind"], "modded")
        self.assertNotEqual(info["sha256"], core.VANILLA_BOOT_SHA256)

    def test_not_iso(self):
        with tempfile.NamedTemporaryFile(suffix=".iso") as f:
            f.write(b"not an iso" * 10000)
            f.flush()
            self.assertEqual(core.inspect_iso(f.name)["kind"], "unreadable")
        self.assertEqual(core.inspect_iso("/does/not/exist.iso")["kind"], "missing")
        self.assertEqual(core.inspect_iso("")["kind"], "missing")


class TestIsoApi(TempGame):
    @unittest.skipUnless(REDUX_ISO.exists(), "redux ISO not on this machine")
    def test_set_iso_and_play_checks(self):
        r = self.api.set_iso(str(REDUX_ISO))
        self.assertTrue(r["ok"])
        self.assertEqual(core.IniDocument.load(self.game / "config.ini").get("Game", "Iso"), str(REDUX_ISO))
        state = self.api.get_state()
        self.assertEqual(state["iso"]["kind"], "modded")
        self.assertFalse(self.api.play()["ok"])  # urban not built in this temp folder
        bad = self.tmp / "bad.iso"
        bad.write_bytes(b"0" * 40000)
        self.assertFalse(self.api.set_iso(str(bad))["ok"])


class TestLayout(unittest.TestCase):
    def setUp(self):
        # resolve(): on Windows the temp folder can be an 8.3 short name (RUNNER~1) while detect_layout resolves it.
        self.tmp = Path(tempfile.mkdtemp(prefix="ur-layout-")).resolve()

    def tearDown(self):
        shutil.rmtree(self.tmp, ignore_errors=True)

    def test_release_layout(self):
        rel = self.tmp / "UrbanReignPC-1.4.1"
        (rel / "game").mkdir(parents=True)
        (rel / "game" / "urban.exe").write_bytes(b"")
        lay = core.detect_layout(rel)
        self.assertEqual(lay.game_dir, rel / "game")
        self.assertEqual(lay.kind, "release")

    def test_release_layout_before_build(self):
        rel = self.tmp / "UrbanReignPC-1.4.1"
        (rel / "game").mkdir(parents=True)
        lay = core.detect_layout(rel)
        self.assertEqual(lay.game_dir, rel / "game")

    def test_repo_layout(self):
        repo = self.tmp / "urban-reign-fork"
        (repo / "launcher").mkdir(parents=True)
        (repo / "src").mkdir()
        (repo / "build.py").write_bytes(b"")
        lay = core.detect_layout(repo / "launcher")
        self.assertEqual(lay.repo_root, repo)
        self.assertEqual(lay.kind, "repo")
        self.assertIn(lay.game_dir, [repo / "build" / "port" / "bin", repo / "build" / "linux" / "bin"])
        (repo / "build" / ("port" if core.WINDOWS else "linux") / "bin").mkdir(parents=True)
        (repo / "build" / ("port" if core.WINDOWS else "linux") / "bin" / core.EXE_NAME).write_bytes(b"")
        self.assertTrue(core.detect_layout(repo / "launcher").exe.exists())

    def test_next_to_exe(self):
        b = self.tmp / "bin"
        b.mkdir()
        (b / "urban.exe").write_bytes(b"")
        self.assertEqual(core.detect_layout(b).game_dir, b)


class TestBuildJob(unittest.TestCase):
    def test_job_streams_and_cancels(self):
        job = core.BuildJob()
        job.start([("one", [sys.executable, "-c", "print('hello'); print('world')"])], Path.cwd())
        for _ in range(100):
            if not job.running:
                break
            time.sleep(0.05)
        snap = job.snapshot()
        self.assertEqual(snap["exit_code"], 0)
        self.assertIn("hello", snap["lines"])
        job.start([("slow", [sys.executable, "-c", "import time; print('start', flush=True); time.sleep(60)"])],
                  Path.cwd())
        time.sleep(1.0)
        self.assertTrue(job.running)
        self.assertTrue(job.cancel())
        for _ in range(100):
            if not job.running:
                break
            time.sleep(0.05)
        self.assertFalse(job.running)
        self.assertTrue(job.snapshot()["cancelled"])


class _HtmlCheck(html.parser.HTMLParser):
    VOID = {"meta", "link", "input", "br", "img", "hr"}

    def __init__(self):
        super().__init__()
        self.stack = []
        self.errors = []
        self.ids = []

    def handle_starttag(self, tag, attrs):
        for k, v in attrs:
            if k == "id":
                self.ids.append(v)
        if tag not in self.VOID:
            self.stack.append(tag)

    def handle_endtag(self, tag):
        if not self.stack or self.stack[-1] != tag:
            self.errors.append("unexpected </%s> (open: %s)" % (tag, self.stack[-3:]))
        else:
            self.stack.pop()


class TestSyntax(unittest.TestCase):
    def test_python_compiles(self):
        for name in ("core.py", "urban_launcher.py", "test_launcher.py"):
            compile((HERE / name).read_text(encoding="utf-8"), name, "exec")

    def test_html(self):
        text = (HERE / "ui" / "index.html").read_text(encoding="utf-8")
        checker = _HtmlCheck()
        checker.feed(text)
        self.assertEqual(checker.errors, [])
        self.assertEqual(checker.stack, [])
        self.assertEqual(len(checker.ids), len(set(checker.ids)), "duplicate ids")
        for needed in ("play", "iso-browse", "bindings", "dll-list", "pnach-list", "build-start", "build-cancel",
                       "build-log", "allow-modded", "asset-overrides"):
            self.assertIn(needed, checker.ids)

    def test_js_syntax_and_api_names(self):
        js = HERE / "ui" / "app.js"
        node = shutil.which("node")
        if node:
            r = subprocess.run([node, "--check", str(js)], capture_output=True, text=True)
            self.assertEqual(r.returncode, 0, r.stderr)
        text = js.read_text(encoding="utf-8")
        called = set(re.findall(r'api\("([a-z_]+)"', text))
        public = {n for n in dir(urban_launcher.Api) if not n.startswith("_")}
        self.assertTrue(called)
        self.assertEqual(called - public, set(), "JS calls methods the API does not have")

    def test_translation_keys(self):
        js = (HERE / "ui" / "app.js").read_text(encoding="utf-8")
        html_text = (HERE / "ui" / "index.html").read_text(encoding="utf-8")
        en = js[js.index("  en: {"):js.index("  pt: {")]
        pt = js[js.index("  pt: {"):js.index("};")]
        keys = lambda block: set(re.findall(r"(?:^|[{,]\s*)([A-Za-z_][A-Za-z0-9_\-]*)\s*:\s*\"", block, re.M))
        en_keys, pt_keys = keys(en), keys(pt)
        self.assertEqual(en_keys - pt_keys, set(), "missing PT-BR translations")
        for k in re.findall(r'data-t="([^"]+)"', html_text):
            self.assertIn(k, en_keys, "no English text for " + k)

    def test_release_packaging_files(self):
        self.assertTrue((HERE / "requirements.txt").exists())
        self.assertTrue((HERE / "ui" / "img" / "icon.ico").exists())


if __name__ == "__main__":
    unittest.main(verbosity=2)
