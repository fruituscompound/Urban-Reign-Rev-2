#!/usr/bin/env python3
"""Urban Reign Winlator Lite launcher (open source) v0.1, by Suco de Fruta/FruitusMaximus.

A small Tkinter window with no browser and no Edge WebView2, made for Winlator (Wine + Box64 on Android) and for
low-RAM PCs. It shares the settings code (core.py) with the regular launcher and edits the same config.ini and
controls.ini next to urban.exe.

    Urban Reign Winlator.exe
    python launcher/winlator_launcher.py [--game-dir DIR]
"""
import argparse
import queue
import threading
import time
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import core  # noqa: E402
import urban_launcher  # noqa: E402  (shared settings API; importing it does not load pywebview)

LAUNCHER_VERSION = "0.1"

TEXT = {
    "en": {
        "title": "Urban Reign - Winlator Lite launcher",
        "tab_game": "Game", "tab_graphics": "Graphics / Winlator", "tab_mods": "Mods", "tab_controls": "Controls",
        "iso": "Disc image (Urban Reign USA, or modded / Redux)", "browse": "Browse...", "no_iso": "No disc image selected",
        "iso_auto": "found automatically", "vanilla": "Urban Reign (USA), original disc", "modded": "Modded / Redux disc",
        "play": "PLAY", "preset": "Apply Winlator Lite Preset", "preset_done": "Winlator Lite preset applied ({n} settings changed). Your disc image and mods were kept.",
        "open_game": "Open game folder", "open_mods": "Open mods folder", "status": "Status", "ready": "ready",
        "not_built": "not found", "game_folder": "Game folder",
        "display": "Display", "quality": "Image quality (lower = faster on phones)", "memory": "Memory and speed",
        "note_title": "Winlator / Box64 recommended settings (starting points)",
        "note": "Graphics driver: Turnip (Adreno) with DXVK 2.x.  Box64 preset: Performance (BOX64_DYNAREC=1, BIGBLOCK=1,\n"
                "STRONGMEM=0, CALLRET=1). Keep Renderer on PCSX2 (Direct3D 11 through DXVK). Keep resolution at 1x on phones.\n"
                "If the phone cannot keep 60 FPS, turn off progressive scan (30 FPS mode). Give the container as much RAM as\n"
                "possible and close other apps first. See WINLATOR_ANDROID.md next to this launcher.",
        "open_guide": "Open WINLATOR_ANDROID.md",
        "dll_mods": "Mods (.dll)", "pnach": "Patches (.pnach)", "fork": "Fork modding options",
        "allow_modded": "Allow Modded / Redux ISOs", "overrides": "Enable loose-file overrides",
        "no_mods": "No mods found in the mods folder.", "refresh": "Refresh", "loading": "Loading…",
        "multitap1": "Multitap on port 1 (players 6, 7 and 8)", "multitap2": "Multitap on port 2 (players 3, 4 and 5)",
        "sdl": "Modern controller support (vibration)", "player": "Player", "connected": "This player is connected",
        "device": "Controller used", "deadzone": "Stick dead zone (%)", "vibration": "Vibration",
        "preset_keyboard": "Default keyboard", "preset_gamepad": "Default gamepad", "preset_reset": "Reset this player",
        "button": "PS2 button", "binding1": "Binding 1", "binding2": "Binding 2", "binding3": "Binding 3",
        "controls_hint": "Edit a binding as written in controls.ini, e.g. Keyboard/Space, SDL-0/FaceSouth, Pointer-0/LeftButton. Empty = not set.",
        "saved": "Saved", "default": "Default", "on": "On", "off": "Off",
        "bank": "Audio sample memory (MB)", "bank_hint": "Decoded sounds kept in memory. 8 = lite default, 32 = normal default.",
        "progressive": "Progressive scan (480p, up to 60 FPS)", "show_fps": "Show FPS counter at start",
        "footer": "Winlator Lite launcher v{v} - Suco de Fruta/FruitusMaximus",
        "InternalResolution": "Internal resolution", "AspectRatio": "Aspect ratio", "StartFullscreen": "Start in fullscreen",
        "FXAA": "Smooth edges (FXAA)", "Renderer": "Renderer", "Dithering": "Dithering", "BlendingAccuracy": "Blending accuracy",
        "HDTextures": "HD textures", "TextureFiltering": "Texture filtering", "StartMaximized": "Start maximized",
    },
    "pt": {
        "title": "Urban Reign - Launcher Winlator Lite",
        "tab_game": "Jogo", "tab_graphics": "Gráficos / Winlator", "tab_mods": "Mods", "tab_controls": "Controles",
        "iso": "Imagem do disco (Urban Reign EUA, ou modificada / Redux)", "browse": "Procurar...", "no_iso": "Nenhuma imagem selecionada",
        "iso_auto": "encontrada automaticamente", "vanilla": "Urban Reign (EUA), disco original", "modded": "Disco modificado / Redux",
        "play": "JOGAR", "preset": "Aplicar preset Winlator Lite", "preset_done": "Preset Winlator Lite aplicado ({n} configurações alteradas). Sua imagem do disco e seus mods foram mantidos.",
        "open_game": "Abrir pasta do jogo", "open_mods": "Abrir pasta de mods", "status": "Status", "ready": "pronto",
        "not_built": "não encontrado", "game_folder": "Pasta do jogo",
        "display": "Tela", "quality": "Qualidade de imagem (menor = mais rápido no celular)", "memory": "Memória e velocidade",
        "note_title": "Configurações recomendadas do Winlator / Box64 (ponto de partida)",
        "note": "Driver de vídeo: Turnip (Adreno) com DXVK 2.x.  Preset do Box64: Performance (BOX64_DYNAREC=1, BIGBLOCK=1,\n"
                "STRONGMEM=0, CALLRET=1). Mantenha o renderizador em PCSX2 (Direct3D 11 via DXVK). Mantenha a resolução em 1x no celular.\n"
                "Se o celular não mantiver 60 FPS, desligue a progressive scan (modo 30 FPS). Dê ao container o máximo de RAM\n"
                "possível e feche outros apps antes. Veja WINLATOR_ANDROID.md ao lado deste launcher.",
        "open_guide": "Abrir WINLATOR_ANDROID.md",
        "dll_mods": "Mods (.dll)", "pnach": "Patches (.pnach)", "fork": "Opções de modding do fork",
        "allow_modded": "Permitir ISOs modificadas / Redux", "overrides": "Ativar overrides de arquivos soltos",
        "no_mods": "Nenhum mod encontrado na pasta de mods.", "refresh": "Atualizar", "loading": "Carregando…",
        "multitap1": "Multitap na porta 1 (jogadores 6, 7 e 8)", "multitap2": "Multitap na porta 2 (jogadores 3, 4 e 5)",
        "sdl": "Suporte moderno a controles (vibração)", "player": "Jogador", "connected": "Este jogador está conectado",
        "device": "Controle usado", "deadzone": "Zona morta do analógico (%)", "vibration": "Vibração",
        "preset_keyboard": "Teclado padrão", "preset_gamepad": "Controle padrão", "preset_reset": "Restaurar este jogador",
        "button": "Botão do PS2", "binding1": "Atalho 1", "binding2": "Atalho 2", "binding3": "Atalho 3",
        "controls_hint": "Edite um atalho como no controls.ini, ex.: Keyboard/Space, SDL-0/FaceSouth, Pointer-0/LeftButton. Vazio = não definido.",
        "saved": "Salvo", "default": "Padrão", "on": "Ligado", "off": "Desligado",
        "bank": "Memória de amostras de áudio (MB)", "bank_hint": "Sons decodificados guardados na memória. 8 = padrão lite, 32 = padrão normal.",
        "progressive": "Progressive scan (480p, até 60 FPS)", "show_fps": "Mostrar contador de FPS ao iniciar",
        "footer": "Launcher Winlator Lite v{v} - Suco de Fruta/FruitusMaximus",
        "InternalResolution": "Resolução interna", "AspectRatio": "Proporção da tela", "StartFullscreen": "Iniciar em tela cheia",
        "FXAA": "Suavizar bordas (FXAA)", "Renderer": "Renderizador", "Dithering": "Pontilhado", "BlendingAccuracy": "Precisão da mistura",
        "HDTextures": "Texturas HD", "TextureFiltering": "Filtro de texturas", "StartMaximized": "Iniciar maximizado",
    },
}

BUTTON_LABELS = {
    "en": {"Up": "D-Pad Up", "Down": "D-Pad Down", "Left": "D-Pad Left", "Right": "D-Pad Right", "Triangle": "Triangle",
           "Circle": "Circle", "Cross": "Cross", "Square": "Square", "L1": "L1", "L2": "L2", "R1": "R1", "R2": "R2",
           "L3": "L3", "R3": "R3", "Start": "Start", "Select": "Select", "LUp": "Left stick up", "LDown": "Left stick down",
           "LLeft": "Left stick left", "LRight": "Left stick right", "RUp": "Right stick up", "RDown": "Right stick down",
           "RLeft": "Right stick left", "RRight": "Right stick right"},
    "pt": {"Up": "Direcional cima", "Down": "Direcional baixo", "Left": "Direcional esquerda", "Right": "Direcional direita",
           "Triangle": "Triângulo", "Circle": "Círculo", "Cross": "X", "Square": "Quadrado", "L1": "L1", "L2": "L2",
           "R1": "R1", "R2": "R2", "L3": "L3", "R3": "R3", "Start": "Start", "Select": "Select",
           "LUp": "Analógico esq. cima", "LDown": "Analógico esq. baixo", "LLeft": "Analógico esq. esquerda",
           "LRight": "Analógico esq. direita", "RUp": "Analógico dir. cima", "RDown": "Analógico dir. baixo",
           "RLeft": "Analógico dir. esquerda", "RRight": "Analógico dir. direita"},
}

COLORS = {"bg": "#0f1115", "panel": "#171a21", "panel2": "#1e222b", "line": "#2a2f3a", "text": "#e6e8ee",
          "muted": "#9aa3b2", "accent": "#f0a030", "ok": "#3ecf8e", "bad": "#ef5b5b", "warn": "#f0c040"}


class WinlatorApi(urban_launcher.Api):
    """The regular launcher's settings API plus the Winlator preset."""

    def apply_winlator_preset(self):
        with self.lock:
            self.ensure_settings()
            result = core.apply_winlator_preset(self.layout)
        return {"ok": True, "changes": result["changes"], "source": result["source"]}

    def find_guide(self):
        here = Path(__file__).resolve().parent
        candidates = []
        if getattr(sys, "frozen", False):
            candidates.append(Path(sys.executable).resolve().parent / "WINLATOR_ANDROID.md")
            if getattr(sys, "_MEIPASS", None):
                candidates += [Path(sys._MEIPASS) / "WINLATOR_ANDROID.md",
                               Path(sys._MEIPASS) / "winlator" / "WINLATOR_ANDROID.md"]
        candidates += [here / "winlator" / "WINLATOR_ANDROID.md", self.layout.game_dir / "WINLATOR_ANDROID.md"]
        if self.layout.repo_root:
            candidates.append(self.layout.repo_root / "docs" / "WINLATOR_ANDROID.md")
        return next((c for c in candidates if c.is_file()), None)


def build_gui(api, lang="en"):
    import tkinter as tk
    from tkinter import filedialog, messagebox, ttk

    root = tk.Tk()
    state = {"lang": lang, "pad": 1, "loading": False}

    def t(key):
        return TEXT[state["lang"]].get(key, TEXT["en"].get(key, key))

    root.title(t("title"))
    root.geometry("860x640")
    root.minsize(720, 520)
    root.configure(bg=COLORS["bg"])
    try:
        icon = urban_launcher.ui_folder() / "img" / "icon.ico"
        if icon.exists() and core.WINDOWS:
            root.iconbitmap(str(icon))
    except Exception:
        pass

    style = ttk.Style(root)
    try:
        style.theme_use("clam")
    except tk.TclError:
        pass
    style.configure(".", background=COLORS["bg"], foreground=COLORS["text"], fieldbackground=COLORS["panel2"],
                    bordercolor=COLORS["line"], lightcolor=COLORS["panel"], darkcolor=COLORS["panel"])
    style.configure("TFrame", background=COLORS["bg"])
    style.configure("Panel.TFrame", background=COLORS["panel"])
    style.configure("TLabel", background=COLORS["bg"], foreground=COLORS["text"])
    style.configure("Muted.TLabel", background=COLORS["bg"], foreground=COLORS["muted"])
    style.configure("Head.TLabel", background=COLORS["bg"], foreground=COLORS["accent"], font=("Segoe UI", 11, "bold"))
    style.configure("Title.TLabel", background=COLORS["bg"], foreground=COLORS["text"], font=("Segoe UI", 14, "bold"))
    style.configure("TButton", background=COLORS["panel2"], foreground=COLORS["text"], padding=(10, 5))
    style.map("TButton", background=[("active", COLORS["line"])])
    style.configure("Play.TButton", background=COLORS["accent"], foreground="#1a1205", font=("Segoe UI", 16, "bold"),
                    padding=(40, 10))
    style.map("Play.TButton", background=[("active", "#ffbf5e"), ("disabled", COLORS["panel2"])],
              foreground=[("disabled", COLORS["muted"])])
    style.configure("Accent.TButton", background=COLORS["accent"], foreground="#1a1205")
    style.configure("TCheckbutton", background=COLORS["bg"], foreground=COLORS["text"])
    style.map("TCheckbutton", background=[("active", COLORS["bg"])])
    style.configure("TNotebook", background=COLORS["bg"], borderwidth=0)
    style.configure("TNotebook.Tab", background=COLORS["panel"], foreground=COLORS["muted"], padding=(14, 6))
    style.map("TNotebook.Tab", background=[("selected", COLORS["panel2"])], foreground=[("selected", COLORS["text"])])
    style.configure("TCombobox", fieldbackground=COLORS["panel2"], background=COLORS["panel2"],
                    foreground=COLORS["text"], arrowcolor=COLORS["text"])
    style.map("TCombobox", fieldbackground=[("readonly", COLORS["panel2"])], foreground=[("readonly", COLORS["text"])])
    style.configure("Treeview", background=COLORS["panel"], fieldbackground=COLORS["panel"], foreground=COLORS["text"],
                    rowheight=22)
    style.configure("Treeview.Heading", background=COLORS["panel2"], foreground=COLORS["text"])
    root.option_add("*TCombobox*Listbox.background", COLORS["panel2"])
    root.option_add("*TCombobox*Listbox.foreground", COLORS["text"])

    # ---------------------------------------------------------------- header
    header = ttk.Frame(root)
    header.pack(fill="x", padx=12, pady=(10, 4))
    title_label = ttk.Label(header, style="Title.TLabel")
    title_label.pack(side="left")
    lang_var = tk.StringVar(value=lang)

    def set_lang(new):
        state["lang"] = new
        lang_var.set(new)
        rebuild_texts()
        refresh_async()

    ttk.Button(header, text="PT-BR", width=6, command=lambda: set_lang("pt")).pack(side="right", padx=2)
    ttk.Button(header, text="EN", width=4, command=lambda: set_lang("en")).pack(side="right", padx=2)

    notebook = ttk.Notebook(root)
    notebook.pack(fill="both", expand=True, padx=12, pady=6)
    tab_game, tab_gfx, tab_mods, tab_ctl = (ttk.Frame(notebook, padding=12) for _ in range(4))

    status_var = tk.StringVar(value="")
    footer = ttk.Frame(root)
    footer.pack(fill="x", padx=12, pady=(0, 8))
    footer_label = ttk.Label(footer, style="Muted.TLabel")
    footer_label.pack(side="left")
    ttk.Label(footer, textvariable=status_var, style="Muted.TLabel").pack(side="right")

    def saved():
        status_var.set(t("saved"))

    # ---------------------------------------------------------------- Game tab
    iso_title = ttk.Label(tab_game, style="Head.TLabel")
    iso_title.pack(anchor="w")
    iso_row = ttk.Frame(tab_game)
    iso_row.pack(fill="x", pady=6)
    iso_var = tk.StringVar()
    ttk.Entry(iso_row, textvariable=iso_var, state="readonly").pack(side="left", fill="x", expand=True)
    iso_browse = ttk.Button(iso_row)
    iso_browse.pack(side="left", padx=(6, 0))
    iso_status = ttk.Label(tab_game, style="Muted.TLabel")
    iso_status.pack(anchor="w")

    play_box = ttk.Frame(tab_game)
    play_box.pack(pady=18)
    play_btn = ttk.Button(play_box, style="Play.TButton")
    play_btn.pack()
    play_reason = ttk.Label(play_box, style="Muted.TLabel")
    play_reason.pack(pady=6)

    preset_row = ttk.Frame(tab_game)
    preset_row.pack(pady=4)
    preset_btn = ttk.Button(preset_row, style="Accent.TButton")
    preset_btn.pack()

    status_title = ttk.Label(tab_game, style="Head.TLabel")
    status_title.pack(anchor="w", pady=(18, 4))
    game_status = ttk.Label(tab_game, style="Muted.TLabel", justify="left")
    game_status.pack(anchor="w")
    folder_row = ttk.Frame(tab_game)
    folder_row.pack(anchor="w", pady=8)
    open_game_btn = ttk.Button(folder_row, command=lambda: api.open_folder("game"))
    open_game_btn.pack(side="left", padx=(0, 6))
    open_mods_btn = ttk.Button(folder_row, command=lambda: api.open_folder("mods"))
    open_mods_btn.pack(side="left")

    def browse_iso():
        if state.get("dialog"):
            return
        state["dialog"] = True
        core.debug_log("winlator: ISO dialog open")
        try:
            chosen = filedialog.askopenfilename(parent=root, title=t("iso"),
                                                filetypes=[("Disc images", "*.iso *.ISO *.bin *.img"),
                                                           ("All files", "*.*")])
        finally:
            state["dialog"] = False
        core.debug_log("winlator: ISO dialog closed: %s" % (chosen or "(cancelled)"))
        if not chosen:
            return
        r = api.set_iso(chosen)
        if not r.get("ok"):
            messagebox.showwarning(t("title"), r.get("error", ""), parent=root)
        refresh_async()

    iso_browse.configure(command=browse_iso)

    def do_play():
        r = api.play()
        if not r.get("ok"):
            messagebox.showwarning(t("title"), r.get("error", ""), parent=root)
        refresh_async()

    play_btn.configure(command=do_play)

    def do_preset():
        r = api.apply_winlator_preset()
        refresh_async()
        messagebox.showinfo(t("title"), t("preset_done").format(n=len(r.get("changes", []))), parent=root)

    preset_btn.configure(command=do_preset)

    # ---------------------------------------------------------------- Graphics tab
    gfx_canvas = tk.Canvas(tab_gfx, bg=COLORS["bg"], highlightthickness=0)
    gfx_scroll = ttk.Scrollbar(tab_gfx, orient="vertical", command=gfx_canvas.yview)
    gfx_inner = ttk.Frame(gfx_canvas)
    gfx_inner.bind("<Configure>", lambda e: gfx_canvas.configure(scrollregion=gfx_canvas.bbox("all")))
    gfx_window = gfx_canvas.create_window((0, 0), window=gfx_inner, anchor="nw")
    gfx_canvas.bind("<Configure>", lambda e: gfx_canvas.itemconfigure(gfx_window, width=e.width))
    gfx_canvas.configure(yscrollcommand=gfx_scroll.set)
    gfx_canvas.pack(side="left", fill="both", expand=True)
    gfx_scroll.pack(side="right", fill="y")

    gfx_fields = []  # (label widget, key, kind, choices or None)

    def gfx_heading(key):
        lab = ttk.Label(gfx_inner, style="Head.TLabel")
        lab.pack(anchor="w", pady=(10, 4))
        return (lab, key)

    headings = []

    def gfx_choice(section, key, choices):
        row = ttk.Frame(gfx_inner)
        row.pack(fill="x", pady=2)
        lab = ttk.Label(row, width=38)
        lab.pack(side="left")
        var = tk.StringVar()
        combo = ttk.Combobox(row, textvariable=var, state="readonly", width=28,
                             values=[c[0] for c in choices])
        combo.pack(side="left")

        def changed(_event=None):
            if state["loading"]:
                return
            label = var.get()
            value = next((c[1] for c in choices_for(key) if choice_label(c) == label), label)
            api.set_config(section, key, value)
            saved()
        combo.bind("<<ComboboxSelected>>", changed)
        gfx_fields.append({"label": lab, "key": key, "section": section, "kind": "choice", "choices": choices,
                           "var": var, "widget": combo})

    def gfx_toggle(section, key):
        var = tk.BooleanVar()

        def changed():
            if state["loading"]:
                return
            api.set_config(section, key, "1" if var.get() else "0")
            saved()
        chk = ttk.Checkbutton(gfx_inner, variable=var, command=changed)
        chk.pack(anchor="w", pady=2)
        gfx_fields.append({"label": chk, "key": key, "section": section, "kind": "toggle", "var": var, "widget": chk})

    def choice_label(c):
        value, label = c
        if isinstance(label, tuple):
            return label[0] if state["lang"] == "en" else label[1]
        return label

    def choices_for(key):
        for f in gfx_fields:
            if f["key"] == key and f["kind"] == "choice":
                return f["choices"]
        return []

    headings.append(gfx_heading("display"))
    gfx_choice("Video", "InternalResolution", [(str(n), "%dx" % n if n > 1 else ("1x (original PS2)", "1x (PS2 original)"))
                                             for n in range(1, 9)])
    gfx_choice("Video", "AspectRatio", [("16:9", "16:9"), ("4:3", "4:3"), ("auto", ("As the game option", "Como a opção do jogo"))])
    gfx_choice("Video", "Renderer", [("pcsx2", ("PCSX2 (recommended)", "PCSX2 (recomendado)")),
                                     ("native", ("Port's own renderer", "Renderizador próprio do port"))])
    gfx_toggle("Video", "StartFullscreen")
    gfx_toggle("Video", "StartMaximized")
    headings.append(gfx_heading("quality"))
    gfx_toggle("Video", "FXAA")
    gfx_choice("Video", "TextureFiltering", [("0", ("Sharp pixels", "Pixels nítidos")), ("1", ("Smooth (bilinear)", "Suave (bilinear)")),
                                             ("2", ("As the PS2", "Como no PS2")), ("3", ("Smooth except sprites", "Suave exceto sprites"))])
    gfx_choice("Video", "Dithering", [("0", ("Off (cheapest)", "Desligado (mais leve)")), ("1", ("Scaled", "Escalado")),
                                      ("2", ("Unscaled", "Sem escala")), ("3", ("Full color", "Cor total"))])
    gfx_choice("Video", "BlendingAccuracy", [("0", ("Minimum (cheapest)", "Mínima (mais leve)")), ("1", ("Basic", "Básica")),
                                             ("2", "2"), ("3", "3"), ("4", "4"), ("5", ("Maximum", "Máxima"))])
    gfx_toggle("Video", "HDTextures")
    headings.append(gfx_heading("memory"))

    bank_row = ttk.Frame(gfx_inner)
    bank_row.pack(fill="x", pady=2)
    bank_label = ttk.Label(bank_row, width=38)
    bank_label.pack(side="left")
    bank_var = tk.StringVar()
    bank_combo = ttk.Combobox(bank_row, textvariable=bank_var, state="readonly", width=28)
    bank_combo.pack(side="left")
    bank_hint = ttk.Label(gfx_inner, style="Muted.TLabel")
    bank_hint.pack(anchor="w")

    def bank_changed(_e=None):
        if state["loading"]:
            return
        label = bank_var.get()
        value = "" if label == t("default") else label.split()[0]
        api.set_config("Runtime", "URBAN_AUDIO_SAMPLE_BANK_MB", value)
        saved()
    bank_combo.bind("<<ComboboxSelected>>", bank_changed)

    prog_var, fps_var = tk.BooleanVar(), tk.BooleanVar()

    def runtime_toggle(key, var):
        def changed():
            if state["loading"]:
                return
            api.set_config("Runtime", key, "1" if var.get() else "0")
            saved()
        chk = ttk.Checkbutton(gfx_inner, variable=var, command=changed)
        chk.pack(anchor="w", pady=2)
        return chk

    prog_chk = runtime_toggle("URBAN_PROGRESSIVE", prog_var)
    fps_chk = runtime_toggle("PS2X_SHOW_FPS", fps_var)

    note_title = ttk.Label(gfx_inner, style="Head.TLabel")
    note_title.pack(anchor="w", pady=(14, 4))
    note_label = ttk.Label(gfx_inner, style="Muted.TLabel", justify="left")
    note_label.pack(anchor="w")
    guide_btn = ttk.Button(gfx_inner)

    def open_guide():
        guide = api.find_guide()
        if guide:
            urban_launcher.open_path(guide)
    guide_btn.configure(command=open_guide)
    guide_btn.pack(anchor="w", pady=6)

    # ---------------------------------------------------------------- Mods tab
    mods_top = ttk.Frame(tab_mods)
    mods_top.pack(fill="x")
    dll_title = ttk.Label(mods_top, style="Head.TLabel")
    dll_title.pack(side="left")
    refresh_btn = ttk.Button(mods_top, command=lambda: refresh_async())
    refresh_btn.pack(side="right")
    dll_frame = ttk.Frame(tab_mods)
    dll_frame.pack(fill="x", pady=4)
    pnach_title = ttk.Label(tab_mods, style="Head.TLabel")
    pnach_title.pack(anchor="w", pady=(10, 2))
    pnach_frame = ttk.Frame(tab_mods)
    pnach_frame.pack(fill="x", pady=4)
    fork_title = ttk.Label(tab_mods, style="Head.TLabel")
    fork_title.pack(anchor="w", pady=(12, 2))
    allow_var, overrides_var = tk.BooleanVar(), tk.BooleanVar()

    def fork_toggle(key, var):
        def changed():
            if state["loading"]:
                return
            api.set_config("Mods", key, "1" if var.get() else "0")
            saved()
            refresh_async()
        return changed

    allow_chk = ttk.Checkbutton(tab_mods, variable=allow_var, command=fork_toggle("AllowModdedDisc", allow_var))
    allow_chk.pack(anchor="w")
    overrides_chk = ttk.Checkbutton(tab_mods, variable=overrides_var, command=fork_toggle("AssetOverrides", overrides_var))
    overrides_chk.pack(anchor="w")

    def fill_mods(frame, items, kind):
        for child in frame.winfo_children():
            child.destroy()
        if not items:
            ttk.Label(frame, text=t("no_mods"), style="Muted.TLabel").pack(anchor="w")
            return
        for m in items:
            var = tk.BooleanVar(value=m["enabled"])

            def changed(kind=kind, mid=m["id"], var=var):
                api.toggle_mod(kind, mid, var.get())
                saved()
            text = m["name"]
            extra = " · ".join(x for x in [("v" + m["version"]) if m.get("version") else "", m.get("author", "")] if x)
            if extra:
                text += "   (" + extra + ")"
            ttk.Checkbutton(frame, text=text, variable=var, command=changed).pack(anchor="w", pady=1)
            desc = m.get("description_pt") if state["lang"] == "pt" else m.get("description")
            if desc:
                ttk.Label(frame, text="      " + desc, style="Muted.TLabel", wraplength=760).pack(anchor="w")

    # ---------------------------------------------------------------- Controls tab
    ctl_top = ttk.Frame(tab_ctl)
    ctl_top.pack(fill="x")
    mt1_var, mt2_var, sdl_var = tk.BooleanVar(), tk.BooleanVar(), tk.BooleanVar()

    def ctl_toggle(section, key, var):
        def changed():
            if state["loading"]:
                return
            api.set_control(section, key, "true" if var.get() else "false")
            saved()
        return changed

    mt1_chk = ttk.Checkbutton(ctl_top, variable=mt1_var, command=ctl_toggle("Pad", "MultitapPort1", mt1_var))
    mt1_chk.grid(row=0, column=0, sticky="w", padx=(0, 16))
    mt2_chk = ttk.Checkbutton(ctl_top, variable=mt2_var, command=ctl_toggle("Pad", "MultitapPort2", mt2_var))
    mt2_chk.grid(row=0, column=1, sticky="w")
    sdl_chk = ttk.Checkbutton(ctl_top, variable=sdl_var, command=ctl_toggle("InputSources", "SDL", sdl_var))
    sdl_chk.grid(row=1, column=0, sticky="w", pady=2)

    pad_row = ttk.Frame(tab_ctl)
    pad_row.pack(fill="x", pady=(8, 4))
    player_label = ttk.Label(pad_row)
    player_label.pack(side="left")
    pad_buttons = []
    for n in range(1, 9):
        b = ttk.Button(pad_row, text=str(n), width=3, command=lambda n=n: select_pad(n))
        b.pack(side="left", padx=1)
        pad_buttons.append(b)

    opt_row = ttk.Frame(tab_ctl)
    opt_row.pack(fill="x", pady=4)
    connected_var = tk.BooleanVar()
    connected_chk = ttk.Checkbutton(opt_row, variable=connected_var)
    connected_chk.pack(side="left", padx=(0, 12))

    def connected_changed():
        if state["loading"]:
            return
        api.set_control("Pad%d" % state["pad"], "Type", "DualShock2" if connected_var.get() else "None")
        saved()
    connected_chk.configure(command=connected_changed)
    device_label = ttk.Label(opt_row)
    device_label.pack(side="left")
    device_var = tk.StringVar()
    device_combo = ttk.Combobox(opt_row, textvariable=device_var, state="readonly", width=8,
                                values=["SDL-%d" % i for i in range(8)])
    device_combo.pack(side="left", padx=(4, 12))

    def device_changed(_e=None):
        if state["loading"]:
            return
        api.set_device(state["pad"], device_var.get())
        saved()
        refresh_async()
    device_combo.bind("<<ComboboxSelected>>", device_changed)
    dz_label = ttk.Label(opt_row)
    dz_label.pack(side="left")
    dz_var = tk.StringVar()
    dz_spin = ttk.Spinbox(opt_row, from_=0, to=95, increment=5, width=5, textvariable=dz_var)
    dz_spin.pack(side="left", padx=4)

    def dz_changed(_e=None):
        if state["loading"]:
            return
        try:
            value = max(0.0, min(0.95, float(dz_var.get()) / 100.0))
        except ValueError:
            return
        api.set_control("Pad%d" % state["pad"], "Deadzone", ("%.2f" % value).rstrip("0").rstrip(".") or "0")
        saved()
    dz_spin.bind("<Return>", dz_changed)
    dz_spin.bind("<FocusOut>", dz_changed)
    vib_var = tk.BooleanVar()
    vib_chk = ttk.Checkbutton(opt_row, variable=vib_var)
    vib_chk.pack(side="left", padx=12)

    def vib_changed():
        if state["loading"]:
            return
        api.set_vibration(state["pad"], vib_var.get(), device_var.get())
        saved()
    vib_chk.configure(command=vib_changed)

    preset_row2 = ttk.Frame(tab_ctl)
    preset_row2.pack(fill="x", pady=4)
    preset_buttons = {}
    for name in ("keyboard", "gamepad", "reset"):
        b = ttk.Button(preset_row2, command=lambda name=name: (api.apply_preset(state["pad"], name, device_var.get()),
                                                              saved(), refresh_async()))
        b.pack(side="left", padx=(0, 6))
        preset_buttons[name] = b

    ctl_hint = ttk.Label(tab_ctl, style="Muted.TLabel", wraplength=800, justify="left")
    ctl_hint.pack(anchor="w", pady=(4, 2))

    tree_frame = ttk.Frame(tab_ctl)
    tree_frame.pack(fill="both", expand=True)
    tree = ttk.Treeview(tree_frame, columns=("b1", "b2", "b3"), show="tree headings", selectmode="browse")
    tree.column("#0", width=190, anchor="w")
    for c in ("b1", "b2", "b3"):
        tree.column(c, width=190, anchor="w")
    tree_scroll = ttk.Scrollbar(tree_frame, orient="vertical", command=tree.yview)
    tree.configure(yscrollcommand=tree_scroll.set)
    tree.pack(side="left", fill="both", expand=True)
    tree_scroll.pack(side="right", fill="y")

    editor = {"entry": None}

    def close_editor(commit=True):
        ent = editor["entry"]
        if not ent:
            return
        editor["entry"] = None
        item, column, var = ent.info
        ent.destroy()
        if commit and item:
            index = int(column[1:]) - 1
            button = item
            pad = api.get_state()["controls"]["pads"][state["pad"] - 1]
            values = list(pad["bindings"].get(button, []))
            new = var.get().strip()
            while len(values) <= index:
                values.append("")
            values[index] = new
            extra = values[3:]
            values = [v for v in values[:3] if v] + extra
            api.set_bindings(state["pad"], button, values)
            saved()
            refresh_async()

    def edit_cell(event):
        close_editor()
        if tree.identify("region", event.x, event.y) != "cell":
            return
        column = tree.identify_column(event.x)
        item = tree.identify_row(event.y)
        if not item or column == "#0":
            return
        x, y, w, h = tree.bbox(item, column)
        var = tk.StringVar(value=tree.set(item, column))
        ent = ttk.Entry(tree, textvariable=var)
        ent.info = (item, column, var)
        ent.place(x=x, y=y, width=w, height=h)
        ent.focus_set()
        ent.bind("<Return>", lambda e: close_editor(True))
        ent.bind("<Escape>", lambda e: close_editor(False))
        ent.bind("<FocusOut>", lambda e: close_editor(True))
        editor["entry"] = ent

    tree.bind("<Double-1>", edit_cell)
    tree.bind("<Return>", lambda e: edit_cell_selected())

    def edit_cell_selected():
        item = tree.focus()
        if not item:
            return
        x, y, w, h = tree.bbox(item, "#1")
        edit_cell(type("E", (), {"x": x + 2, "y": y + 2})())

    def select_pad(n):
        state["pad"] = n
        refresh_async()

    # ---------------------------------------------------------------- text + refresh_async
    def rebuild_texts():
        root.title(t("title"))
        title_label.configure(text=t("title"))
        for i, key in enumerate(("tab_game", "tab_graphics", "tab_mods", "tab_controls")):
            if i < len(notebook.tabs()):
                notebook.tab(i, text=t(key))
            else:
                notebook.add(tab_game if i == 0 else tab_gfx if i == 1 else tab_mods if i == 2 else tab_ctl, text=t(key))
        footer_label.configure(text=t("footer").format(v=LAUNCHER_VERSION))
        iso_title.configure(text=t("iso"))
        iso_browse.configure(text=t("browse"))
        play_btn.configure(text=t("play"))
        preset_btn.configure(text=t("preset"))
        status_title.configure(text=t("status"))
        open_game_btn.configure(text=t("open_game"))
        open_mods_btn.configure(text=t("open_mods"))
        for lab, key in headings:
            lab.configure(text=t(key))
        for f in gfx_fields:
            f["label"].configure(text=t(f["key"]))
            if f["kind"] == "choice":
                f["widget"].configure(values=[choice_label(c) for c in f["choices"]])
        bank_label.configure(text=t("bank"))
        bank_hint.configure(text=t("bank_hint"))
        bank_combo.configure(values=[t("default"), "4 MB", "8 MB", "16 MB", "32 MB", "64 MB"])
        prog_chk.configure(text=t("progressive"))
        fps_chk.configure(text=t("show_fps"))
        note_title.configure(text=t("note_title"))
        note_label.configure(text=t("note"))
        guide_btn.configure(text=t("open_guide"))
        dll_title.configure(text=t("dll_mods"))
        pnach_title.configure(text=t("pnach"))
        fork_title.configure(text=t("fork"))
        refresh_btn.configure(text=t("refresh"))
        allow_chk.configure(text=t("allow_modded"))
        overrides_chk.configure(text=t("overrides"))
        mt1_chk.configure(text=t("multitap1"))
        mt2_chk.configure(text=t("multitap2"))
        sdl_chk.configure(text=t("sdl"))
        player_label.configure(text=t("player") + ": ")
        connected_chk.configure(text=t("connected"))
        device_label.configure(text=t("device") + ":")
        dz_label.configure(text=t("deadzone") + ":")
        vib_chk.configure(text=t("vibration"))
        preset_buttons["keyboard"].configure(text=t("preset_keyboard"))
        preset_buttons["gamepad"].configure(text=t("preset_gamepad"))
        preset_buttons["reset"].configure(text=t("preset_reset"))
        ctl_hint.configure(text=t("controls_hint"))
        tree.heading("#0", text=t("button"))
        tree.heading("b1", text=t("binding1"))
        tree.heading("b2", text=t("binding2"))
        tree.heading("b3", text=t("binding3"))

    refresh_async_job = {"running": False, "again": False}
    refresh_results = queue.Queue()

    def poll_refresh_results():
        """Runs on the Tk thread: applies results read by the worker thread."""
        try:
            while True:
                s, took = refresh_results.get_nowait()
                refresh_async_job["running"] = False
                status_var.set("")
                if s is not None:
                    try:
                        apply_state(s)
                    except Exception as error:
                        core.debug_log("winlator: drawing the state failed: %r" % error)
                if refresh_async_job["again"]:
                    refresh_async_job["again"] = False
                    refresh_async()
        except queue.Empty:
            pass
        try:
            root.after(50, poll_refresh_results)
        except Exception:
            pass  # window closed

    def refresh_async():
        """Reads the settings in a background thread; the Tk thread applies them (the window stays responsive).

        The worker never calls Tk itself (Tk is not thread-safe, especially the Windows build used by Wine)."""
        if refresh_async_job["running"]:
            refresh_async_job["again"] = True
            return
        refresh_async_job["running"] = True
        status_var.set(t("loading"))

        def work():
            started = time.time()
            try:
                s = api.get_state()
            except Exception as error:
                core.debug_log("winlator: get_state failed: %r" % error)
                s = None
            took = time.time() - started
            if took > 2:
                core.debug_log("winlator: get_state took %.1fs" % took)
            refresh_results.put((s, took))

        threading.Thread(target=work, name="ur-refresh", daemon=True).start()

    root.after(50, poll_refresh_results)

    def refresh():
        apply_state(api.get_state())

    def apply_state(s):
        state["loading"] = True
        try:
            iso = s["iso"]
            iso_var.set(iso.get("path", ""))
            if iso["kind"] == "missing":
                text, color = t("no_iso"), COLORS["muted"]
            elif iso["kind"] == "vanilla":
                text, color = t("vanilla"), COLORS["ok"]
            elif iso["kind"] == "modded":
                text, color = t("modded"), COLORS["warn"]
            else:
                text, color = iso.get("message", ""), COLORS["bad"]
            if iso.get("auto"):
                text += " (" + t("iso_auto") + ")"
            iso_status.configure(text=text, foreground=color)
            cfg = s["config"]
            reason = ""
            if not s["layout"]["exe_ready"]:
                reason = "%s: %s" % (s["layout"]["exe_name"], t("not_built"))
            elif not iso["ok"]:
                reason = t("no_iso") if iso["kind"] == "missing" else iso.get("message", "")
            elif iso["kind"] == "modded" and not core.as_bool(cfg["Mods/AllowModdedDisc"]):
                reason = t("allow_modded") + ": " + t("off")
            play_btn.state(["disabled"] if reason else ["!disabled"])
            play_reason.configure(text=reason)
            active = s["active_mods"]
            game_status.configure(text="%s: %s\n%s %s\n%s: %s" % (
                s["layout"]["exe_name"], t("ready") if s["layout"]["exe_ready"] else t("not_built"),
                active, t("tab_mods").lower(), t("game_folder"), s["layout"]["game_dir"]))

            for f in gfx_fields:
                value = cfg.get("%s/%s" % (f["section"], f["key"]), "")
                if f["kind"] == "toggle":
                    f["var"].set(core.as_bool(value))
                else:
                    match = next((c for c in f["choices"] if c[0].lower() == str(value).lower()), None)
                    f["var"].set(choice_label(match) if match else str(value))
            bank = cfg.get("Runtime/URBAN_AUDIO_SAMPLE_BANK_MB", "")
            bank_var.set("%s MB" % bank if bank.strip() else t("default"))
            prog_var.set(core.as_bool(cfg.get("Runtime/URBAN_PROGRESSIVE", "1"), True))
            fps_var.set(core.as_bool(cfg.get("Runtime/PS2X_SHOW_FPS", "0")))

            fill_mods(dll_frame, s["mods"]["dll"], "dll")
            fill_mods(pnach_frame, s["mods"]["pnach"], "pnach")
            allow_var.set(core.as_bool(cfg["Mods/AllowModdedDisc"]))
            overrides_var.set(core.as_bool(cfg["Mods/AssetOverrides"], True))

            c = s["controls"]
            mt1_var.set(c["multitap1"])
            mt2_var.set(c["multitap2"])
            sdl_var.set(c["sdl"])
            pad = c["pads"][state["pad"] - 1]
            connected_var.set((pad["options"].get("Type") or "DualShock2").lower() != "none")
            device_var.set(pad["device"])
            try:
                dz_var.set(str(int(round(float(pad["options"].get("Deadzone") or 0) * 100))))
            except ValueError:
                dz_var.set("0")
            vib_var.set(pad["vibration"])
            close_editor(False)
            tree.delete(*tree.get_children())
            labels = BUTTON_LABELS[state["lang"]]
            for b in core.BUTTON_KEYS:
                vals = pad["bindings"].get(b, [])
                tree.insert("", "end", iid=b, text=labels.get(b, b),
                            values=tuple(vals[i] if i < len(vals) else "" for i in range(3)))
        finally:
            state["loading"] = False

    rebuild_texts()
    root._ur = {"refresh_async": refresh_async, "refresh": refresh, "set_lang": set_lang, "state": state,
                "play": do_play, "preset": do_preset,
                "tree": tree, "notebook": notebook}
    return root


def main(argv=None):
    parser = argparse.ArgumentParser(description="Urban Reign Winlator Lite launcher")
    parser.add_argument("--game-dir", help="folder of urban.exe (settings, mods)")
    parser.add_argument("--lang", choices=("en", "pt"), default="en")
    args = parser.parse_args(argv)
    layout = core.detect_layout(override=args.game_dir)
    api = WinlatorApi(layout)
    core.debug_log("=== Winlator launcher start: %s, layout %r" % (sys.executable, layout))
    root = build_gui(api, args.lang)
    root.after(0, root._ur["refresh_async"])  # the window is drawn first; settings load in the background
    root.mainloop()
    return 0


if __name__ == "__main__":
    sys.exit(main())
