"""Tests for the Winlator Lite launcher (Tkinter, no WebView2) and the Winlator preset.

    python launcher/test_winlator_launcher.py
The GUI tests run when Tkinter and a display are available (Windows always; Linux with DISPLAY or xvfb-run).
"""
import os
import shutil
import sys
import tempfile
import unittest
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import core  # noqa: E402
import urban_launcher  # noqa: E402
import winlator_launcher  # noqa: E402

try:
    import tkinter  # noqa: F401
    HAVE_TK = True
except Exception:
    HAVE_TK = False
HAVE_DISPLAY = HAVE_TK and (core.WINDOWS or bool(os.environ.get("DISPLAY")))


class TempGame(unittest.TestCase):
    def setUp(self):
        self.tmp = Path(tempfile.mkdtemp(prefix="ur-winlator-test-"))
        self.game = self.tmp / "game"
        (self.game / "mods" / "CoopTool").mkdir(parents=True)
        (self.game / "mods" / "CoopTool" / ("CoopTool" + core.LIB_EXT)).write_bytes(b"x")
        (self.game / "mods" / "CoopTool" / "mod.json").write_bytes(('{"name": "CoopTool", "version": "1.3.0"}').encode("utf-8"))
        (self.game / "mods" / "coop.pnach").write_bytes(("gametitle=Co-op\n").encode("utf-8"))
        self.layout = core.Layout(self.game, None, "release", HERE)
        self.api = winlator_launcher.WinlatorApi(self.layout)

    def tearDown(self):
        shutil.rmtree(self.tmp, ignore_errors=True)


class TestPreset(TempGame):
    def test_preset_file_present_and_matches_branch(self):
        preset = HERE / "winlator" / "config.winlator.ini"
        self.assertTrue(preset.is_file())
        self.assertTrue((HERE / "winlator" / "WINLATOR_ANDROID.md").is_file())
        values, source = core.winlator_preset_values(self.layout)
        self.assertTrue(source.endswith("config.winlator.ini"))
        table = {(s.lower(), k.lower()): v for s, k, v in values}
        self.assertEqual(table[("video", "internalresolution")], "1")
        self.assertEqual(table[("video", "fxaa")], "0")
        self.assertEqual(table[("video", "startfullscreen")], "1")
        self.assertEqual(table[("mods", "allowmoddeddisc")], "1")

    def test_apply_preset_keeps_iso_mods_and_comments(self):
        text = core.DEFAULT_CONFIG.replace("Iso=\n", "Iso=D:\\Urban Reign (USA).iso\n", 1) \
            .replace("Dlls=\n", "Dlls=MovesetChanger;Rebalanced\n", 1).replace("Enabled=\n", "Enabled=coop.pnach\n", 1)
        (self.game / "config.ini").write_bytes((text + "\n[Custom]\nMine=1\n").encode("utf-8"))
        result = self.api.apply_winlator_preset()
        self.assertTrue(result["ok"])
        self.assertGreater(len(result["changes"]), 0)
        out = (self.game / "config.ini").read_text(encoding="utf-8")
        doc = core.IniDocument(out)
        self.assertEqual(doc.get("Game", "Iso"), "D:\\Urban Reign (USA).iso")
        self.assertEqual(doc.get("Mods", "Dlls"), "MovesetChanger;Rebalanced")
        self.assertEqual(doc.get("Mods", "Enabled"), "coop.pnach")
        self.assertEqual(doc.get("Mods", "AllowModdedDisc"), "1")
        self.assertEqual(doc.get("Video", "StartFullscreen"), "1")
        self.assertEqual(doc.get("Video", "FXAA"), "0")
        self.assertEqual(doc.get("Video", "Dithering"), "0")
        self.assertEqual(doc.get("Video", "BlendingAccuracy"), "0")
        self.assertEqual(doc.get("Video", "HDTextures"), "0")
        self.assertEqual(doc.get("Video", "Renderer"), "pcsx2")
        self.assertEqual(doc.get("Custom", "Mine"), "1")
        comments = lambda s: [l for l in s.splitlines() if l.lstrip().startswith("#")]
        self.assertEqual(comments(out), comments(text))
        # applying twice changes nothing more
        self.assertEqual(self.api.apply_winlator_preset()["changes"], [])

    def test_apply_preset_creates_config_when_missing(self):
        self.assertFalse((self.game / "config.ini").exists())
        self.api.apply_winlator_preset()
        doc = core.IniDocument.load(self.game / "config.ini")
        self.assertEqual(doc.get("Video", "FXAA"), "0")
        self.assertEqual(doc.get("Video", "InternalResolution"), "1")

    def test_fallback_preset_without_file(self):
        doc = core.IniDocument(core.WINLATOR_PRESET_FALLBACK)
        self.assertEqual(doc.get("Video", "BlendingAccuracy"), "0")
        self.assertEqual(doc.get("Mods", "AllowModdedDisc"), "1")


class TestSharedSettings(TempGame):
    def test_config_and_controls_roundtrip_through_winlator_api(self):
        api = self.api
        api.ensure_settings()
        self.assertEqual((self.game / "config.ini").read_text(encoding="utf-8"), core.DEFAULT_CONFIG)
        self.assertEqual((self.game / "controls.ini").read_text(encoding="utf-8"), core.default_controls())
        api.set_config("Runtime", "URBAN_AUDIO_SAMPLE_BANK_MB", "8")
        api.set_config("Video", "InternalResolution", "2")
        api.set_config("Video", "AspectRatio", "4:3")
        api.toggle_mod("dll", "CoopTool", True)
        api.toggle_mod("pnach", "coop.pnach", True)
        api.set_control("Pad", "MultitapPort1", "true")
        api.set_bindings(1, "Cross", ["Keyboard/J"])
        api.apply_preset(2, "gamepad", "SDL-3")
        cfg = core.IniDocument.load(self.game / "config.ini")
        self.assertEqual(cfg.get("Runtime", "URBAN_AUDIO_SAMPLE_BANK_MB"), "8")
        self.assertEqual(cfg.get("Video", "InternalResolution"), "2")
        self.assertEqual(cfg.get("Video", "AspectRatio"), "4:3")
        self.assertEqual(cfg.get("Mods", "Dlls"), "CoopTool")
        self.assertEqual(cfg.get("Mods", "Enabled"), "coop.pnach")
        ctl = core.IniDocument.load(self.game / "controls.ini")
        self.assertEqual(ctl.get("Pad", "MultitapPort1"), "true")
        self.assertEqual(ctl.get_all("Pad1", "Cross"), ["Keyboard/J"])
        self.assertEqual(ctl.get_all("Pad2", "Cross"), ["SDL-3/FaceSouth"])
        state = api.get_state()
        self.assertEqual(state["config"]["Runtime/URBAN_AUDIO_SAMPLE_BANK_MB"], "8")
        self.assertEqual(state["mods"]["dll"][0]["enabled"], True)

    def test_no_webview_needed(self):
        self.assertNotIn("webview", sys.modules)
        self.assertIsNotNone(self.api.find_guide())


@unittest.skipUnless(HAVE_DISPLAY, "Tkinter or display not available")
class TestGui(TempGame):
    def test_build_switch_language_and_preset(self):
        root = winlator_launcher.build_gui(self.api, "en")
        try:
            root.update()
            ur = root._ur
            ur["refresh"]()  # startup loads the settings in the background; load them now for the checks
            root.update()
            self.assertEqual(len(ur["notebook"].tabs()), 4)
            self.assertEqual(len(ur["tree"].get_children()), len(core.BUTTON_KEYS))
            ur["set_lang"]("pt")
            root.update()
            self.assertEqual(ur["notebook"].tab(0, "text"), "Jogo")
            ur["set_lang"]("en")
            root.update()
            self.assertEqual(ur["notebook"].tab(0, "text"), "Game")
            # preset through the same code path the button uses (message box skipped)
            self.api.apply_winlator_preset()
            ur["refresh"]()
            root.update()
            self.assertEqual(core.IniDocument.load(self.game / "config.ini").get("Video", "FXAA"), "0")
        finally:
            root.destroy()


class TestSyntax(unittest.TestCase):
    def test_compiles(self):
        compile((HERE / "winlator_launcher.py").read_text(encoding="utf-8"), "winlator_launcher.py", "exec")

    def test_translations_complete(self):
        en, pt = winlator_launcher.TEXT["en"], winlator_launcher.TEXT["pt"]
        self.assertEqual(set(en) - set(pt), set())
        self.assertEqual(set(winlator_launcher.BUTTON_LABELS["en"]), set(core.BUTTON_KEYS))
        self.assertEqual(set(winlator_launcher.BUTTON_LABELS["pt"]), set(core.BUTTON_KEYS))


if __name__ == "__main__":
    unittest.main(verbosity=2)
