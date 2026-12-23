/* Urban Reign PC Fork launcher UI v0.1 - Suco de Fruta/FruitusMaximus */
"use strict";

const T = {
  en: {
    subtitle: "Fork launcher", tab_game: "Game", tab_controls: "Controls", tab_mods: "Mods", tab_graphics: "Graphics",
    tab_build: "Setup & Build", browse: "Browse…", iso_title: "Disc image",
    iso_hint: "Choose your own Urban Reign (USA) disc image. The game is not included.",
    iso_modded_hint: "This is a modded / Redux disc. It only starts when \"Allow Modded / Redux ISOs\" is on.",
    enable_now: "Turn it on", play: "PLAY", status_title: "Status", open_game: "Open game folder",
    open_mods: "Open mods folder", open_overrides: "Open overrides folder",
    no_iso: "No disc image selected", iso_auto: "found automatically", iso_vanilla: "Original USA disc",
    iso_modded: "Modded / Redux disc", iso_bad: "Not an Urban Reign disc", ready: "ready", missing: "not built yet",
    active_mods: "mods on", overrides_files: "override files", iso_selected: "Disc image",
    play_not_built: "{exe} is not built yet. Open the Setup & Build tab to build it.",
    play_no_iso: "Choose your disc image first.", play_running: "The game is running.",
    play_modded: "Turn on \"Allow Modded / Redux ISOs\" in the Mods tab to play this disc.",
    layout: "Game folder: {dir}",
    multitap_title: "Multiplayer adapters (Multitap)",
    multitap_hint: "Players: Pad 1 = port 1, Pad 2 = port 2, then the extra slots. Urban Reign reads extra players on port 2. For 5 to 8 human players, turn both on.",
    multitap1: "Multitap on port 1 (adds players 6, 7 and 8)", multitap2: "Multitap on port 2 (adds players 3, 4 and 5)",
    sdl: "Modern controller support (vibration, PlayStation controllers)", pad_title: "Controller",
    pad_enabled: "This player is connected", device: "Controller used by this player", deadzone: "Stick dead zone",
    vibration: "Vibration", vibration_strength: "Vibration strength", yes: "Yes", no: "No",
    preset_keyboard: "Default keyboard", preset_gamepad: "Default gamepad", preset_reset: "Reset this player",
    bindings_title: "Buttons",
    bindings_hint: "Click a button, then press a key. To use a gamepad button, click it and press that button on the gamepad. Each PS2 button can have more than one binding.",
    add_mode: "Add instead of replacing", press_any: "Press a key or a gamepad button… (Esc cancels)",
    not_bound: "Not set", pad: "Pad", slot_info: "{slot}",
    slot_p1: "Port 1", slot_p2: "Port 2", slot_mt2: "Port 2, multitap slot {n}", slot_mt1: "Port 1, multitap slot {n}",
    slot_off: "needs the multitap on {port}",
    g_dpad: "D-Pad", g_face: "Face buttons", g_shoulders: "Shoulder buttons and sticks", g_menu: "Start / Select",
    g_lstick: "Left analog stick", g_rstick: "Right analog stick",
    b_Up: "D-Pad Up", b_Down: "D-Pad Down", b_Left: "D-Pad Left", b_Right: "D-Pad Right",
    b_Triangle: "Triangle", b_Circle: "Circle", b_Cross: "Cross", b_Square: "Square",
    b_L1: "L1", b_L2: "L2", b_R1: "R1", b_R2: "R2", b_L3: "L3 (press left stick)", b_R3: "R3 (press right stick)",
    b_Start: "Start", b_Select: "Select",
    b_LUp: "Left stick up", b_LDown: "Left stick down", b_LLeft: "Left stick left", b_LRight: "Left stick right",
    b_RUp: "Right stick up", b_RDown: "Right stick down", b_RLeft: "Right stick left", b_RRight: "Right stick right",
    keyboard: "Keyboard", mouse: "Mouse", controller: "Controller", remove: "Remove",
    dll_mods: "Mods", dll_hint: "Turn mods on or off here. Their options are in the in-game menu (F2). Changes apply the next time the game starts.",
    pnach_mods: "Patches (.pnach)", pnach_hint: "PCSX2 memory patches placed in the mods folder.",
    no_dll: "No mods found in the mods folder.", no_pnach: "No patches found in the mods folder.",
    missing_mods: "Turned on but not found: {list}",
    fork_options: "Fork modding options", allow_modded: "Allow Modded / Redux ISOs",
    allow_modded_hint: "Lets the game start from a modified disc image, such as Urban Reign Redux.",
    asset_overrides: "Enable loose-file overrides",
    asset_overrides_hint: "Uses files placed in the overrides folder instead of the ones inside the disc image.",
    overrides_folder: "Overrides folder (empty = the default folders)",
    overrides_count: "DVD000: {a} files · DVD001: {b} files · other: {c} files",
    display: "Display", image: "Image quality", colors: "Colors and effects", hd: "HD textures", gfx_reset: "Reset graphics to defaults",
    InternalResolution: "Internal resolution", AspectRatio: "Aspect ratio", Stretch: "Stretch image to the window",
    StartMaximized: "Start maximized", StartFullscreen: "Start in fullscreen", Renderer: "Renderer",
    FXAA: "Smooth edges (FXAA)", TextureFiltering: "Texture filtering", TrilinearFiltering: "Trilinear filtering",
    AnisotropicFiltering: "Anisotropic filtering", Sharpening: "Sharpening", SharpeningStrength: "Sharpening strength",
    ColorCorrection: "Color correction", Brightness: "Brightness", Contrast: "Contrast", Saturation: "Saturation", Gamma: "Gamma",
    TVShader: "TV effect", ScreenFilter: "Screen scaling", Dithering: "Dithering", BlendingAccuracy: "Blending accuracy",
    HDTextures: "Use HD textures", HDTexturesFolder: "HD texture pack folder (empty = default)", PreloadHDTextures: "Load all HD textures at start",
    native_res: "1x (original PS2)", aspect_auto: "As the game option", renderer_pcsx2: "PCSX2 (recommended)", renderer_native: "Port's own renderer",
    tf0: "Sharp pixels", tf1: "Smooth (bilinear)", tf2: "As the PS2", tf3: "Smooth except sprites",
    tri_1: "Automatic", tri0: "Off", tri1: "As the PS2", tri2: "Forced", off: "Off", sharpen1: "Sharpen only", sharpen2: "Sharpen and resize",
    tv0: "None", tv1: "Scanlines", tv2: "Diagonal lines", tv3: "Triangular", tv4: "Wave", tv5: "CRT", tv6: "Soft (4xRGSS)", tv7: "Soft (NxAGSS)",
    sf0: "Sharp pixels", sf1: "Smooth", sf2: "Sharp", dith0: "Off", dith1: "Scaled", dith2: "Unscaled", dith3: "Full color (default)",
    blend0: "Minimum", blend1: "Basic (default)", blend5: "Maximum",
    prereq: "Build tools", check_again: "Check again", vs_missing: "The Visual Studio C++ tools are missing.",
    vs_missing_hint: "They are Microsoft's free compiler, needed to build the game. Click Install to let Windows install them (it asks for permission), or download the installer.",
    vs_install: "Install build tools", vs_download: "Download installer",
    build_title: "Generate & Build",
    build_hint: "Pick your original Urban Reign (USA) disc image, then click Generate & Build. The first build can take over an hour on Windows; later builds are much faster.",
    build_start: "Generate & Build", cancel: "Cancel", force_generate: "Generate the game code again",
    build_running: "Working: {step}", build_ok: "Build finished. You can press Play in the Game tab.", build_failed: "Build stopped with an error (see the log).",
    build_cancelled: "Build cancelled.", build_no_repo: "Building needs the source folder (the repository with build.py). This copy is a packaged release.",
    saved: "Saved", footer: "Urban Reign PC Fork launcher v{v} · {a} · Fan project, not affiliated with Bandai Namco.",
  },
  pt: {
    subtitle: "Launcher do fork", tab_game: "Jogo", tab_controls: "Controles", tab_mods: "Mods", tab_graphics: "Gráficos",
    tab_build: "Instalação e Build", browse: "Procurar…", iso_title: "Imagem do disco",
    iso_hint: "Escolha a sua própria imagem do Urban Reign (EUA). O jogo não vem incluído.",
    iso_modded_hint: "Este é um disco modificado / Redux. Ele só inicia com \"Permitir ISOs modificadas / Redux\" ligado.",
    enable_now: "Ligar agora", play: "JOGAR", status_title: "Status", open_game: "Abrir pasta do jogo",
    open_mods: "Abrir pasta de mods", open_overrides: "Abrir pasta de overrides",
    no_iso: "Nenhuma imagem selecionada", iso_auto: "encontrada automaticamente", iso_vanilla: "Disco original EUA",
    iso_modded: "Disco modificado / Redux", iso_bad: "Não é um disco do Urban Reign", ready: "pronto", missing: "ainda não compilado",
    active_mods: "mods ligados", overrides_files: "arquivos de override", iso_selected: "Imagem do disco",
    play_not_built: "{exe} ainda não foi compilado. Abra a aba Instalação e Build para compilar.",
    play_no_iso: "Escolha a imagem do disco primeiro.", play_running: "O jogo está rodando.",
    play_modded: "Ligue \"Permitir ISOs modificadas / Redux\" na aba Mods para jogar este disco.",
    layout: "Pasta do jogo: {dir}",
    multitap_title: "Adaptadores multijogador (Multitap)",
    multitap_hint: "Jogadores: Pad 1 = porta 1, Pad 2 = porta 2, depois os espaços extras. O Urban Reign lê os jogadores extras na porta 2. Para 5 a 8 jogadores humanos, ligue os dois.",
    multitap1: "Multitap na porta 1 (adiciona jogadores 6, 7 e 8)", multitap2: "Multitap na porta 2 (adiciona jogadores 3, 4 e 5)",
    sdl: "Suporte moderno a controles (vibração, controles de PlayStation)", pad_title: "Controle",
    pad_enabled: "Este jogador está conectado", device: "Controle usado por este jogador", deadzone: "Zona morta do analógico",
    vibration: "Vibração", vibration_strength: "Força da vibração", yes: "Sim", no: "Não",
    preset_keyboard: "Teclado padrão", preset_gamepad: "Controle padrão", preset_reset: "Restaurar este jogador",
    bindings_title: "Botões",
    bindings_hint: "Clique em um botão e aperte uma tecla. Para usar um botão do controle, clique e aperte esse botão no controle. Cada botão do PS2 pode ter mais de um atalho.",
    add_mode: "Adicionar em vez de substituir", press_any: "Aperte uma tecla ou um botão do controle… (Esc cancela)",
    not_bound: "Não definido", pad: "Pad", slot_info: "{slot}",
    slot_p1: "Porta 1", slot_p2: "Porta 2", slot_mt2: "Porta 2, espaço {n} do multitap", slot_mt1: "Porta 1, espaço {n} do multitap",
    slot_off: "precisa do multitap ligado na {port}",
    g_dpad: "Direcional", g_face: "Botões de ação", g_shoulders: "Botões superiores e analógicos", g_menu: "Start / Select",
    g_lstick: "Analógico esquerdo", g_rstick: "Analógico direito",
    b_Up: "Direcional cima", b_Down: "Direcional baixo", b_Left: "Direcional esquerda", b_Right: "Direcional direita",
    b_Triangle: "Triângulo", b_Circle: "Círculo", b_Cross: "X", b_Square: "Quadrado",
    b_L1: "L1", b_L2: "L2", b_R1: "R1", b_R2: "R2", b_L3: "L3 (apertar analógico esquerdo)", b_R3: "R3 (apertar analógico direito)",
    b_Start: "Start", b_Select: "Select",
    b_LUp: "Analógico esquerdo cima", b_LDown: "Analógico esquerdo baixo", b_LLeft: "Analógico esquerdo esquerda", b_LRight: "Analógico esquerdo direita",
    b_RUp: "Analógico direito cima", b_RDown: "Analógico direito baixo", b_RLeft: "Analógico direito esquerda", b_RRight: "Analógico direito direita",
    keyboard: "Teclado", mouse: "Mouse", controller: "Controle", remove: "Remover",
    dll_mods: "Mods", dll_hint: "Ligue ou desligue os mods aqui. As opções deles ficam no menu do jogo (F2). As mudanças valem na próxima vez que o jogo abrir.",
    pnach_mods: "Patches (.pnach)", pnach_hint: "Patches de memória do PCSX2 colocados na pasta de mods.",
    no_dll: "Nenhum mod encontrado na pasta de mods.", no_pnach: "Nenhum patch encontrado na pasta de mods.",
    missing_mods: "Ligados mas não encontrados: {list}",
    fork_options: "Opções de modding do fork", allow_modded: "Permitir ISOs modificadas / Redux",
    allow_modded_hint: "Deixa o jogo iniciar a partir de uma imagem modificada, como o Urban Reign Redux.",
    asset_overrides: "Ativar overrides de arquivos soltos",
    asset_overrides_hint: "Usa arquivos colocados na pasta de overrides no lugar dos que estão dentro da imagem do disco.",
    overrides_folder: "Pasta de overrides (vazio = pastas padrão)",
    overrides_count: "DVD000: {a} arquivos · DVD001: {b} arquivos · outros: {c} arquivos",
    display: "Tela", image: "Qualidade de imagem", colors: "Cores e efeitos", hd: "Texturas HD", gfx_reset: "Restaurar gráficos padrão",
    InternalResolution: "Resolução interna", AspectRatio: "Proporção da tela", Stretch: "Esticar imagem na janela",
    StartMaximized: "Iniciar maximizado", StartFullscreen: "Iniciar em tela cheia", Renderer: "Renderizador",
    FXAA: "Suavizar bordas (FXAA)", TextureFiltering: "Filtro de texturas", TrilinearFiltering: "Filtro trilinear",
    AnisotropicFiltering: "Filtro anisotrópico", Sharpening: "Nitidez", SharpeningStrength: "Força da nitidez",
    ColorCorrection: "Correção de cores", Brightness: "Brilho", Contrast: "Contraste", Saturation: "Saturação", Gamma: "Gama",
    TVShader: "Efeito de TV", ScreenFilter: "Escala da tela", Dithering: "Pontilhado", BlendingAccuracy: "Precisão da mistura",
    HDTextures: "Usar texturas HD", HDTexturesFolder: "Pasta do pacote de texturas HD (vazio = padrão)", PreloadHDTextures: "Carregar todas as texturas HD ao iniciar",
    native_res: "1x (PS2 original)", aspect_auto: "Como a opção do jogo", renderer_pcsx2: "PCSX2 (recomendado)", renderer_native: "Renderizador próprio do port",
    tf0: "Pixels nítidos", tf1: "Suave (bilinear)", tf2: "Como no PS2", tf3: "Suave exceto sprites",
    tri_1: "Automático", tri0: "Desligado", tri1: "Como no PS2", tri2: "Forçado", off: "Desligado", sharpen1: "Só nitidez", sharpen2: "Nitidez e redimensionar",
    tv0: "Nenhum", tv1: "Linhas de varredura", tv2: "Diagonais", tv3: "Triangular", tv4: "Onda", tv5: "CRT", tv6: "Suave (4xRGSS)", tv7: "Suave (NxAGSS)",
    sf0: "Pixels nítidos", sf1: "Suave", sf2: "Nítido", dith0: "Desligado", dith1: "Escalado", dith2: "Sem escala", dith3: "Cor total (padrão)",
    blend0: "Mínima", blend1: "Básica (padrão)", blend5: "Máxima",
    prereq: "Ferramentas de compilação", check_again: "Verificar de novo", vs_missing: "As ferramentas C++ do Visual Studio não foram encontradas.",
    vs_missing_hint: "É o compilador gratuito da Microsoft, necessário para compilar o jogo. Clique em Instalar para o Windows instalar (ele pede permissão) ou baixe o instalador.",
    vs_install: "Instalar ferramentas", vs_download: "Baixar instalador",
    build_title: "Gerar e compilar",
    build_hint: "Escolha a imagem original do Urban Reign (EUA) e clique em Gerar e compilar. A primeira compilação pode levar mais de uma hora no Windows; as próximas são bem mais rápidas.",
    build_start: "Gerar e compilar", cancel: "Cancelar", force_generate: "Gerar o código do jogo de novo",
    build_running: "Trabalhando: {step}", build_ok: "Compilação concluída. Você já pode clicar em Jogar na aba Jogo.", build_failed: "A compilação parou com erro (veja o log).",
    build_cancelled: "Compilação cancelada.", build_no_repo: "Compilar precisa da pasta do código-fonte (o repositório com build.py). Esta cópia é uma versão empacotada.",
    saved: "Salvo", footer: "Launcher do fork Urban Reign PC v{v} · {a} · Projeto de fãs, sem ligação com a Bandai Namco.",
  },
};

let lang = localStorage.getItem("ur_lang") || "en";
let state = null;
let currentPad = 1;
let capture = null; // {pad, button, index|null(add)}

const $ = (s) => document.querySelector(s);
const $$ = (s) => Array.from(document.querySelectorAll(s));
const t = (k, vars) => {
  let s = (T[lang] && T[lang][k]) || T.en[k] || k;
  if (vars) for (const [a, b] of Object.entries(vars)) s = s.replace("{" + a + "}", b);
  return s;
};
const truthy = (v) => ["1", "true", "yes", "on"].includes(String(v).trim().toLowerCase());

// Calls never block the page: they are promises, time-limited, and slow ones are written to launcher_debug.log.
const API_TIMEOUT_MS = { pick_iso: 0, pick_folder: 0, prerequisites: 90000, start_build: 60000 };  // 0 = no limit (dialogs)
const pendingCalls = {};
async function api(name, ...args) {
  const started = performance.now();
  pendingCalls[name] = (pendingCalls[name] || 0) + 1;
  updateBusy();
  try {
    let call;
    if (window.pywebview && window.pywebview.api && window.pywebview.api[name]) call = Promise.resolve(window.pywebview.api[name](...args));
    else call = fetch("/api/" + name, { method: "POST", body: JSON.stringify(args) }).then((r) => r.json());
    const limit = API_TIMEOUT_MS[name] === undefined ? 30000 : API_TIMEOUT_MS[name];
    if (!limit) return await call;
    let timer;
    const timeout = new Promise((_, reject) => { timer = setTimeout(() => reject(new Error(name + " timed out")), limit); });
    try { return await Promise.race([call, timeout]); } finally { clearTimeout(timer); }
  } catch (e) {
    reportDebug(name + " failed: " + (e && e.message ? e.message : e));
    throw e;
  } finally {
    pendingCalls[name] -= 1;
    const took = performance.now() - started;
    if (took > 2000) reportDebug(name + " took " + Math.round(took) + " ms");
    updateBusy();
  }
}
function reportDebug(message) {
  try {
    if (window.pywebview && window.pywebview.api && window.pywebview.api.debug_log) window.pywebview.api.debug_log(String(message));
    else if (location.protocol !== "file:") fetch("/api/debug_log", { method: "POST", body: JSON.stringify([String(message)]) }).catch(() => {});
  } catch (e) { /* logging must never break the page */ }
}
let busyTimer = null;
function updateBusy() {
  const busy = Object.values(pendingCalls).some((n) => n > 0);
  clearTimeout(busyTimer);
  if (busy) busyTimer = setTimeout(() => document.body.classList.add("busy"), 250);  // only show if it takes a moment
  else document.body.classList.remove("busy");
}

// The tabs are plain page elements: switch right away, before the backend has answered anything.
function showTab(name) {
  $$("#tabs button").forEach((x) => x.classList.toggle("active", x.dataset.tab === name));
  $$(".tab").forEach((s) => s.classList.toggle("active", s.id === "tab-" + name));
}
document.addEventListener("click", (e) => {
  const b = e.target.closest("#tabs button");
  if (b) showTab(b.dataset.tab);
});
function ready() {
  return new Promise((resolve) => {
    if (window.pywebview) return resolve();
    if (location.protocol === "file:") window.addEventListener("pywebviewready", () => resolve(), { once: true });
    else resolve();
  });
}
let toastTimer = null;
function toast(msg, bad) {
  const el = $("#toast");
  el.textContent = msg;
  el.classList.toggle("bad", !!bad);
  el.classList.remove("hidden");
  clearTimeout(toastTimer);
  toastTimer = setTimeout(() => el.classList.add("hidden"), 2600);
}
function esc(s) {
  return String(s == null ? "" : s).replace(/[&<>"']/g, (c) => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;" }[c]));
}

function applyLanguage() {
  document.documentElement.lang = lang === "pt" ? "pt-BR" : "en";
  $$("[data-t]").forEach((el) => { el.textContent = t(el.dataset.t); });
  $$(".lang button").forEach((b) => b.classList.toggle("active", b.dataset.lang === lang));
  if (state) {
    $("#footer-text").textContent = t("footer", { v: state.launcher.version, a: state.launcher.author });
    renderAll();
  }
}

let refreshPromise = null;
let refreshAgain = false;
function refresh() {
  // One refresh at a time; a refresh asked while one is running is done once more afterwards.
  if (refreshPromise) { refreshAgain = true; return refreshPromise; }
  refreshPromise = (async () => {
    try {
      const s = await api("get_state");
      state = s;
      renderAll();
    } catch (e) {
      toast(String(e && e.message ? e.message : e), true);
    } finally {
      refreshPromise = null;
      if (refreshAgain) { refreshAgain = false; refresh(); }
    }
  })();
  return refreshPromise;
}

function renderAll() {
  renderGame();
  renderControls();
  renderMods();
  renderGraphics();
  renderBuildIso();
}

// ---------------------------------------------------------------- Game
function isoLabel(iso) {
  if (!iso || iso.kind === "missing") return t("no_iso");
  if (iso.kind === "vanilla") return t("iso_vanilla");
  if (iso.kind === "modded") return t("iso_modded");
  return t("iso_bad");
}
function showIsoStatus(el, iso) {
  el.className = "status";
  if (!iso || iso.kind === "missing") { el.textContent = iso && iso.configured === "" && iso.path ? "" : t("no_iso"); return; }
  el.textContent = isoLabel(iso) + (iso.auto ? " (" + t("iso_auto") + ")" : "") + (iso.ok ? "" : " — " + iso.message);
  el.classList.add(iso.kind === "vanilla" ? "ok" : iso.kind === "modded" ? "warn" : "bad");
}
function renderGame() {
  const iso = state.iso;
  $("#iso-path").value = iso.path || "";
  showIsoStatus($("#iso-status"), iso);
  const moddedAllowed = truthy(state.config["Mods/AllowModdedDisc"]);
  $("#iso-modded-hint").classList.toggle("hidden", !(iso.kind === "modded" && !moddedAllowed));

  const play = $("#play");
  let reason = "";
  if (!state.layout.exe_ready) reason = t("play_not_built", { exe: state.layout.exe_name });
  else if (!iso.ok) reason = iso.kind === "missing" ? t("play_no_iso") : iso.message;
  else if (iso.kind === "modded" && !moddedAllowed) reason = t("play_modded");
  else if (state.game_running) reason = t("play_running");
  play.disabled = !!reason;
  $("#play-reason").textContent = reason;

  const pill = (text, cls) => `<span class="pill ${cls}">${esc(text)}</span>`;
  $("#pills").innerHTML =
    pill(state.layout.exe_name + ": " + (state.layout.exe_ready ? t("ready") : t("missing")), state.layout.exe_ready ? "ok" : "bad") +
    pill(t("iso_selected") + ": " + isoLabel(iso), iso.kind === "vanilla" ? "ok" : iso.kind === "modded" ? "warn" : "bad") +
    pill(state.active_mods + " " + t("active_mods"), state.active_mods ? "ok" : "") +
    pill(state.overrides.total + " " + t("overrides_files"), state.overrides.total ? "ok" : "");
  $("#layout-info").textContent = t("layout", { dir: state.layout.game_dir });
}

// ---------------------------------------------------------------- Controls
const GROUPS = [
  ["g_dpad", ["Up", "Down", "Left", "Right"]],
  ["g_face", ["Triangle", "Circle", "Cross", "Square"]],
  ["g_shoulders", ["L1", "L2", "R1", "R2", "L3", "R3"]],
  ["g_menu", ["Start", "Select"]],
  ["g_lstick", ["LUp", "LDown", "LLeft", "LRight"]],
  ["g_rstick", ["RUp", "RDown", "RLeft", "RRight"]],
];
const SDL_NAMES = {
  FaceSouth: "A / Cross", FaceEast: "B / Circle", FaceWest: "X / Square", FaceNorth: "Y / Triangle",
  DPadUp: "D-Pad Up", DPadDown: "D-Pad Down", DPadLeft: "D-Pad Left", DPadRight: "D-Pad Right",
  Back: "Back / Share", Start: "Start / Options", Guide: "Guide", LeftShoulder: "LB / L1", RightShoulder: "RB / R1",
  LeftStick: "L3", RightStick: "R3", "+LeftTrigger": "LT / L2", "+RightTrigger": "RT / R2",
  "-LeftX": "Left stick left", "+LeftX": "Left stick right", "-LeftY": "Left stick up", "+LeftY": "Left stick down",
  "-RightX": "Right stick left", "+RightX": "Right stick right", "-RightY": "Right stick up", "+RightY": "Right stick down",
};
function prettyBinding(b) {
  let m = /^Keyboard\/(.+)$/.exec(b);
  if (m) return t("keyboard") + ": " + m[1].replace("+", " ");
  m = /^Pointer-(\d+)\/(.+)$/.exec(b);
  if (m) return t("mouse") + ": " + m[2].replace("Button", "");
  m = /^SDL-(\d+)\/(.+)$/.exec(b);
  if (m) return t("controller") + " " + m[1] + ": " + (SDL_NAMES[m[2]] || m[2]);
  if (b.includes("&")) return b.split("&").map((x) => prettyBinding(x.trim())).join(" + ");
  return b;
}
function slotText(n) {
  const c = state.controls;
  let s;
  if (n === 1) return t("slot_p1");
  if (n === 2) return t("slot_p2");
  if (n <= 5) { s = t("slot_mt2", { n: ["B", "C", "D"][n - 3] }); if (!c.multitap2) s += " (" + t("slot_off", { port: lang === "pt" ? "porta 2" : "port 2" }) + ")"; return s; }
  s = t("slot_mt1", { n: ["B", "C", "D"][n - 6] });
  if (!c.multitap1) s += " (" + t("slot_off", { port: lang === "pt" ? "porta 1" : "port 1" }) + ")";
  return s;
}
function renderControls() {
  const c = state.controls;
  $("#mt1").checked = c.multitap1;
  $("#mt2").checked = c.multitap2;
  $("#sdl").checked = c.sdl;
  $("#pad-select").innerHTML = c.pads.map((p) => {
    const off = (p.options.Type || "").toLowerCase() === "none";
    return `<button data-pad="${p.index}" class="${p.index === currentPad ? "active" : ""} ${off ? "off" : ""}">${t("pad")} ${p.index}</button>`;
  }).join("");
  const p = c.pads[currentPad - 1];
  $("#pad-slot-info").textContent = slotText(currentPad);
  const type = p.options.Type || "DualShock2";
  const typeSel = $("#pad-type");
  if (![...typeSel.options].some((o) => o.value === type)) typeSel.add(new Option(type, type));
  typeSel.value = type;
  $("#pad-device").innerHTML = Array.from({ length: 8 }, (_, i) => `<option value="SDL-${i}">${t("controller")} ${i + 1} (SDL-${i})</option>`).join("");
  $("#pad-device").value = p.device;
  const dz = parseFloat(p.options.Deadzone || "0") || 0;
  $("#pad-deadzone").value = dz;
  $("#pad-deadzone-out").textContent = Math.round(dz * 100) + "%";
  $("#pad-vibration").checked = p.vibration;
  const vs = parseFloat(p.options.LargeMotorScale || "1");
  $("#pad-vib-strength").value = isNaN(vs) ? 1 : vs;
  $("#pad-vib-strength-out").textContent = Math.round((isNaN(vs) ? 1 : vs) * 100) + "%";
  $("#pad-vib-strength").disabled = !p.vibration;

  $("#bindings").innerHTML = GROUPS.map(([g, buttons]) => `<div class="bind-group"><h3>${esc(t(g))}</h3>` + buttons.map((b) => {
    const list = p.bindings[b] || [];
    const chips = list.map((v, i) => {
      const listening = capture && capture.pad === currentPad && capture.button === b && capture.index === i;
      return `<span class="chip ${listening ? "listening" : ""}" data-button="${b}" data-index="${i}" title="${esc(v)}">${listening ? esc(t("press_any")) : esc(prettyBinding(v))}<span class="x" data-remove="1" title="${esc(t("remove"))}">×</span></span>`;
    }).join("");
    const addListening = capture && capture.pad === currentPad && capture.button === b && capture.index === null;
    const add = list.length === 0 || addListening
      ? `<span class="chip add ${addListening ? "listening" : ""}" data-button="${b}" data-index="add">${addListening ? esc(t("press_any")) : (list.length ? "+" : esc(t("not_bound")) + " · +")}</span>`
      : `<span class="chip add" data-button="${b}" data-index="add">+</span>`;
    return `<div class="bind-row"><span class="bind-name">${esc(t("b_" + b))}</span><span class="bind-values">${chips}${add}</span></div>`;
  }).join("") + "</div>").join("");
  $("#capture-banner").classList.toggle("hidden", !capture);
  if (capture) $("#capture-banner").textContent = t("b_" + capture.button) + ": " + t("press_any");
}

const CODE_KEYS = {
  ArrowUp: "Up", ArrowDown: "Down", ArrowLeft: "Left", ArrowRight: "Right", Space: "Space", Enter: "Return",
  NumpadEnter: "Return", Tab: "Tab", Backspace: "Backspace", ShiftLeft: "LeftShift", ShiftRight: "RightShift",
  ControlLeft: "LeftControl", ControlRight: "RightControl", AltLeft: "LeftAlt", AltRight: "RightAlt",
  Insert: "Insert", Delete: "Delete", Home: "Home", End: "End", PageUp: "PageUp", PageDown: "PageDown",
  Comma: "Comma", Period: "Period", Minus: "Minus", Equal: "Equal", Slash: "Slash", Semicolon: "Semicolon",
  NumpadAdd: "KeypadPlus", NumpadSubtract: "KeypadMinus", NumpadMultiply: "KeypadMultiply", NumpadDivide: "KeypadDivide",
  NumpadDecimal: "KeypadPeriod",
};
function keyNameFromEvent(e) {
  const c = e.code || "";
  if (/^Key[A-Z]$/.test(c)) return c.slice(3);
  if (/^Digit[0-9]$/.test(c)) return c.slice(5);
  if (/^F([1-9]|1[0-2])$/.test(c)) return c;
  if (/^Numpad[0-9]$/.test(c)) return "Keypad+" + c.slice(6);
  if (CODE_KEYS[c]) return CODE_KEYS[c];
  if (e.key && e.key.length === 1 && /[a-z0-9]/i.test(e.key)) return e.key.toUpperCase();
  return null;
}

async function finishCapture(binding) {
  const cap = capture;
  capture = null;
  stopGamepadWatch();
  if (!cap || !binding) { renderControls(); return; }
  const p = state.controls.pads[cap.pad - 1];
  const list = (p.bindings[cap.button] || []).slice();
  if (cap.index === null) {
    if (!list.includes(binding)) list.push(binding);
  } else if ($("#add-mode").checked) {
    if (!list.includes(binding)) list.push(binding);
  } else {
    list[cap.index] = binding;
  }
  await api("set_bindings", cap.pad, cap.button, Array.from(new Set(list)));
  await refresh();
}

window.addEventListener("keydown", (e) => {
  if (!capture) return;
  e.preventDefault();
  e.stopPropagation();
  if (e.key === "Escape") { finishCapture(null); return; }
  const name = keyNameFromEvent(e);
  if (name) finishCapture("Keyboard/" + name);
}, true);
window.addEventListener("mousedown", (e) => {
  if (!capture) return;
  if (e.target.closest(".chip")) return;
  const names = { 0: "LeftButton", 1: "MiddleButton", 2: "RightButton" };
  if (names[e.button]) { e.preventDefault(); finishCapture("Pointer-0/" + names[e.button]); }
}, true);

let gpTimer = null, gpBaseline = null;
const GP_BUTTONS = { 0: "FaceSouth", 1: "FaceEast", 2: "FaceWest", 3: "FaceNorth", 4: "LeftShoulder", 5: "RightShoulder",
  6: "+LeftTrigger", 7: "+RightTrigger", 8: "Back", 9: "Start", 10: "LeftStick", 11: "RightStick",
  12: "DPadUp", 13: "DPadDown", 14: "DPadLeft", 15: "DPadRight", 16: "Guide" };
function pads() { return (navigator.getGamepads ? Array.from(navigator.getGamepads()) : []).filter(Boolean); }
function startGamepadWatch() {
  gpBaseline = {};
  for (const gp of pads()) gpBaseline[gp.index] = gp.buttons.map((b) => b.pressed);
  gpTimer = setInterval(() => {
    if (!capture) return stopGamepadWatch();
    for (const gp of pads()) {
      const base = gpBaseline[gp.index] || [];
      const dev = state.controls.pads[capture.pad - 1].device || ("SDL-" + gp.index);
      for (let i = 0; i < gp.buttons.length; i++) {
        if (gp.buttons[i].pressed && !base[i] && GP_BUTTONS[i]) return finishCapture(dev + "/" + GP_BUTTONS[i]);
      }
      const ax = gp.axes || [];
      if (ax.length >= 2 && (Math.abs(ax[0]) > 0.7 || Math.abs(ax[1]) > 0.7)) {
        if (Math.abs(ax[0]) >= Math.abs(ax[1])) return finishCapture(dev + "/" + (ax[0] < 0 ? "-LeftX" : "+LeftX"));
        return finishCapture(dev + "/" + (ax[1] < 0 ? "-LeftY" : "+LeftY"));
      }
      if (ax.length >= 4 && (Math.abs(ax[2]) > 0.7 || Math.abs(ax[3]) > 0.7)) {
        if (Math.abs(ax[2]) >= Math.abs(ax[3])) return finishCapture(dev + "/" + (ax[2] < 0 ? "-RightX" : "+RightX"));
        return finishCapture(dev + "/" + (ax[3] < 0 ? "-RightY" : "+RightY"));
      }
      gpBaseline[gp.index] = gp.buttons.map((b) => b.pressed);
    }
  }, 60);
}
function stopGamepadWatch() { if (gpTimer) clearInterval(gpTimer); gpTimer = null; }

// ---------------------------------------------------------------- Mods
function modRow(m, kind) {
  const desc = lang === "pt" ? (m.description_pt || m.description) : m.description;
  const meta = [m.version ? "v" + m.version : "", m.author || "", kind === "dll" ? m.id + "/" + m.library : m.id].filter(Boolean).join(" · ");
  return `<div class="mod"><div class="info"><div class="name">${esc(m.name)}</div><div class="meta">${esc(meta)}</div>${desc ? `<div class="desc">${esc(desc)}</div>` : ""}</div>
    <label class="switch-row compact"><input type="checkbox" data-mod-kind="${kind}" data-mod-id="${esc(m.id)}" ${m.enabled ? "checked" : ""}><i></i></label></div>`;
}
function renderMods() {
  const m = state.mods;
  $("#dll-list").innerHTML = m.dll.length ? m.dll.map((x) => modRow(x, "dll")).join("") : `<div class="empty">${esc(t("no_dll"))}</div>`;
  $("#pnach-list").innerHTML = m.pnach.length ? m.pnach.map((x) => modRow(x, "pnach")).join("") : `<div class="empty">${esc(t("no_pnach"))}</div>`;
  $("#missing-mods").classList.toggle("hidden", !state.mods_missing.length);
  $("#missing-mods-text").textContent = t("missing_mods", { list: state.mods_missing.join(", ") });
  const c = state.config;
  $("#allow-modded").checked = truthy(c["Mods/AllowModdedDisc"]);
  $("#asset-overrides").checked = truthy(c["Mods/AssetOverrides"]);
  if (document.activeElement !== $("#overrides-folder")) $("#overrides-folder").value = c["Mods/AssetOverridesFolder"] || "";
  const o = state.overrides;
  $("#overrides-count").textContent = t("overrides_count", { a: o.DVD000, b: o.DVD001, c: o.other });
}

// ---------------------------------------------------------------- Graphics
const GFX = {
  "gfx-display": [
    { key: "InternalResolution", type: "select", options: [1, 2, 3, 4, 5, 6, 7, 8].map((n) => [String(n), n === 1 ? "native_res" : n + "x"]) },
    { key: "AspectRatio", type: "select", options: [["16:9", "16:9"], ["4:3", "4:3"], ["auto", "aspect_auto"]] },
    { key: "Renderer", type: "select", options: [["pcsx2", "renderer_pcsx2"], ["native", "renderer_native"]] },
    { key: "StartMaximized", type: "toggle" }, { key: "StartFullscreen", type: "toggle" }, { key: "Stretch", type: "toggle" },
  ],
  "gfx-quality": [
    { key: "FXAA", type: "toggle" },
    { key: "TextureFiltering", type: "select", options: [["0", "tf0"], ["1", "tf1"], ["2", "tf2"], ["3", "tf3"]] },
    { key: "TrilinearFiltering", type: "select", options: [["-1", "tri_1"], ["0", "tri0"], ["1", "tri1"], ["2", "tri2"]] },
    { key: "AnisotropicFiltering", type: "select", options: [["0", "off"], ["2", "2x"], ["4", "4x"], ["8", "8x"], ["16", "16x"]] },
    { key: "ScreenFilter", type: "select", options: [["0", "sf0"], ["1", "sf1"], ["2", "sf2"]] },
    { key: "Dithering", type: "select", options: [["0", "dith0"], ["1", "dith1"], ["2", "dith2"], ["3", "dith3"]] },
    { key: "BlendingAccuracy", type: "select", options: [["0", "blend0"], ["1", "blend1"], ["2", "2"], ["3", "3"], ["4", "4"], ["5", "blend5"]] },
    { key: "Sharpening", type: "select", options: [["0", "off"], ["1", "sharpen1"], ["2", "sharpen2"]] },
    { key: "SharpeningStrength", type: "range", min: 0, max: 100 },
  ],
  "gfx-colors": [
    { key: "ColorCorrection", type: "toggle" },
    { key: "Brightness", type: "range", min: 1, max: 100 }, { key: "Contrast", type: "range", min: 1, max: 100 },
    { key: "Saturation", type: "range", min: 1, max: 100 }, { key: "Gamma", type: "range", min: 1, max: 100 },
    { key: "TVShader", type: "select", options: [0, 1, 2, 3, 4, 5, 6, 7].map((n) => [String(n), "tv" + n]) },
  ],
  "gfx-hd": [
    { key: "HDTextures", type: "toggle" }, { key: "PreloadHDTextures", type: "toggle" },
    { key: "HDTexturesFolder", type: "folder" },
  ],
};
const GFX_DEFAULTS = {
  InternalResolution: "1", AspectRatio: "16:9", Renderer: "pcsx2", StartMaximized: "0", StartFullscreen: "0", Stretch: "0",
  FXAA: "1", TextureFiltering: "2", TrilinearFiltering: "-1", AnisotropicFiltering: "0", ScreenFilter: "1", Dithering: "3",
  BlendingAccuracy: "1", Sharpening: "0", SharpeningStrength: "50", ColorCorrection: "0", Brightness: "50", Contrast: "50",
  Saturation: "50", Gamma: "50", TVShader: "0", HDTextures: "1", PreloadHDTextures: "0", HDTexturesFolder: "",
};
function optLabel(v) { return T.en[v] !== undefined || (T[lang] && T[lang][v] !== undefined) ? t(v) : v; }
function renderGraphics() {
  const c = state.config;
  for (const [container, fields] of Object.entries(GFX)) {
    $("#" + container).innerHTML = fields.map((f) => {
      const v = c["Video/" + f.key];
      if (f.type === "toggle")
        return `<label class="switch-row"><span>${esc(t(f.key))}</span><input type="checkbox" data-video="${f.key}" data-kind="toggle" ${truthy(v) ? "checked" : ""}><i></i></label>`;
      if (f.type === "select") {
        const opts = f.options.slice();
        if (!opts.some((o) => o[0].toLowerCase() === String(v).toLowerCase())) opts.push([v, v]);
        return `<label><span>${esc(t(f.key))}</span><select data-video="${f.key}">${opts.map(([val, lab]) => `<option value="${esc(val)}" ${String(v).toLowerCase() === val.toLowerCase() ? "selected" : ""}>${esc(optLabel(lab))}</option>`).join("")}</select></label>`;
      }
      if (f.type === "range")
        return `<label><span>${esc(t(f.key))}</span><div class="slider"><input type="range" data-video="${f.key}" data-kind="range" min="${f.min}" max="${f.max}" step="1" value="${esc(v)}"><output>${esc(v)}</output></div></label>`;
      return `<label><span>${esc(t(f.key))}</span><div class="row"><input type="text" class="grow mono" data-video="${f.key}" data-kind="text" value="${esc(v)}"><button data-folder="${f.key}">${esc(t("browse"))}</button></div></label>`;
    }).join("");
  }
}

// ---------------------------------------------------------------- Build
let buildNext = 0, buildTimer = null, prereq = null;
function renderBuildIso() {
  const iso = state.iso;
  $("#build-iso").value = iso.path || "";
  showIsoStatus($("#build-iso-status"), iso);
  const hasRepo = !!state.layout.repo_root;
  $("#build-unavailable").textContent = hasRepo ? "" : t("build_no_repo");
}
async function checkPrereqs() {
  prereq = await api("prerequisites");
  $("#prereq-list").innerHTML = prereq.checks.map((c) => {
    const cls = c.ok ? "ok" : c.required ? "bad" : "info";
    const mark = c.ok ? "✓" : c.required ? "✗" : "•";
    return `<div class="check ${cls}"><span class="mark">${mark}</span><div><div>${esc(c.label)}</div><div class="detail">${esc(c.detail)}</div></div></div>`;
  }).join("");
  const vs = prereq.checks.find((c) => c.key === "vs");
  $("#vs-missing").classList.toggle("hidden", !(prereq.windows && vs && !vs.ok));
  const hasRepo = !!(state && state.layout.repo_root);
  const missingRequired = prereq.checks.some((c) => c.required && !c.ok);
  $("#build-start").disabled = !hasRepo || missingRequired;
}
async function pollBuild() {
  const s = await api("build_log", buildNext);
  if (s.lines.length) {
    const log = $("#build-log");
    const atBottom = log.scrollTop + log.clientHeight >= log.scrollHeight - 20;
    log.textContent += (log.textContent ? "\n" : "") + s.lines.join("\n");
    buildNext = s.next;
    if (atBottom) log.scrollTop = log.scrollHeight;
  }
  $("#build-cancel").disabled = !s.running;
  if (s.running) {
    $("#build-state").textContent = t("build_running", { step: s.step });
  } else {
    if (buildTimer) { clearInterval(buildTimer); buildTimer = null; }
    if (s.cancelled) $("#build-state").textContent = t("build_cancelled");
    else if (s.exit_code === 0) $("#build-state").textContent = t("build_ok");
    else if (s.exit_code !== null) $("#build-state").textContent = t("build_failed");
    await refresh();
    await checkPrereqs();
  }
}

// ---------------------------------------------------------------- Events
function bindEvents() {
  $$("#tabs button").forEach((b) => b.addEventListener("click", () => {
    showTab(b.dataset.tab);  // instant; the refresh below runs in the background
    if (b.dataset.tab === "build") checkPrereqs();
    else refresh();
  }));
  $$(".lang button").forEach((b) => b.addEventListener("click", () => {
    lang = b.dataset.lang; localStorage.setItem("ur_lang", lang); applyLanguage();
  }));

  let browsing = false;
  const browseIso = async () => {
    if (browsing) return;  // a dialog is already open
    browsing = true;
    try {
      const r = await api("pick_iso");
      if (r.cancelled) return;
      if (!r.ok) toast(r.error || "", true);
      refresh();
    } catch (e) {
      toast(String(e && e.message ? e.message : e), true);
    } finally {
      browsing = false;
    }
  };
  $("#iso-browse").addEventListener("click", browseIso);
  $("#build-iso-browse").addEventListener("click", browseIso);
  $("#iso-enable-modded").addEventListener("click", async () => { await api("set_config", "Mods", "AllowModdedDisc", "1"); await refresh(); });
  $("#play").addEventListener("click", async () => {
    const r = await api("play");
    if (!r.ok) toast(r.error, true);
    setTimeout(refresh, 1500);
  });
  document.addEventListener("click", async (e) => {
    const open = e.target.closest("[data-open]");
    if (open) { const r = await api("open_folder", open.dataset.open); if (!r.ok && r.error) toast(r.error, true); }
    const padBtn = e.target.closest("[data-pad]");
    if (padBtn) { currentPad = parseInt(padBtn.dataset.pad, 10); capture = null; stopGamepadWatch(); renderControls(); }
    const chip = e.target.closest(".chip");
    if (chip) {
      const button = chip.dataset.button;
      if (e.target.dataset.remove) {
        const list = (state.controls.pads[currentPad - 1].bindings[button] || []).slice();
        list.splice(parseInt(chip.dataset.index, 10), 1);
        await api("set_bindings", currentPad, button, list);
        await refresh();
        return;
      }
      capture = { pad: currentPad, button, index: chip.dataset.index === "add" ? null : parseInt(chip.dataset.index, 10) };
      if (capture.index === null && !(state.controls.pads[currentPad - 1].bindings[button] || []).length) capture.index = null;
      renderControls();
      startGamepadWatch();
    }
  });
  document.addEventListener("change", async (e) => {
    const el = e.target;
    if (el.dataset.modKind) { await api("toggle_mod", el.dataset.modKind, el.dataset.modId, el.checked); await refresh(); return; }
    if (el.dataset.video) {
      const value = el.dataset.kind === "toggle" ? (el.checked ? "1" : "0") : el.value;
      await api("set_config", "Video", el.dataset.video, value);
      state.config["Video/" + el.dataset.video] = value;
      return;
    }
  });
  document.addEventListener("input", (e) => {
    const el = e.target;
    if (el.dataset.kind === "range" && el.nextElementSibling) el.nextElementSibling.textContent = el.value;
  });
  document.addEventListener("click", async (e) => {
    const f = e.target.closest("[data-folder]");
    if (f) { await api("pick_folder", "Video", f.dataset.folder + ""); await refresh(); }
  });

  // controls
  $("#mt1").addEventListener("change", async (e) => { await api("set_control", "Pad", "MultitapPort1", e.target.checked ? "true" : "false"); await refresh(); });
  $("#mt2").addEventListener("change", async (e) => { await api("set_control", "Pad", "MultitapPort2", e.target.checked ? "true" : "false"); await refresh(); });
  $("#sdl").addEventListener("change", async (e) => { await api("set_control", "InputSources", "SDL", e.target.checked ? "true" : "false"); await refresh(); });
  $("#pad-type").addEventListener("change", async (e) => { await api("set_control", "Pad" + currentPad, "Type", e.target.value); await refresh(); });
  $("#pad-device").addEventListener("change", async (e) => { await api("set_device", currentPad, e.target.value); await refresh(); });
  $("#pad-deadzone").addEventListener("input", (e) => { $("#pad-deadzone-out").textContent = Math.round(e.target.value * 100) + "%"; });
  $("#pad-deadzone").addEventListener("change", async (e) => { await api("set_control", "Pad" + currentPad, "Deadzone", String(parseFloat(e.target.value))); await refresh(); });
  $("#pad-vibration").addEventListener("change", async (e) => {
    await api("set_vibration", currentPad, e.target.checked, state.controls.pads[currentPad - 1].device); await refresh();
  });
  $("#pad-vib-strength").addEventListener("input", (e) => { $("#pad-vib-strength-out").textContent = Math.round(e.target.value * 100) + "%"; });
  $("#pad-vib-strength").addEventListener("change", async (e) => {
    const v = String(parseFloat(e.target.value));
    await api("set_control", "Pad" + currentPad, "LargeMotorScale", v);
    await api("set_control", "Pad" + currentPad, "SmallMotorScale", v);
    await refresh();
  });
  const preset = (name) => async () => { await api("apply_preset", currentPad, name, state.controls.pads[currentPad - 1].device); await refresh(); };
  $("#preset-keyboard").addEventListener("click", preset("keyboard"));
  $("#preset-gamepad").addEventListener("click", preset("gamepad"));
  $("#preset-reset").addEventListener("click", preset("reset"));

  // mods
  $("#allow-modded").addEventListener("change", async (e) => { await api("set_config", "Mods", "AllowModdedDisc", e.target.checked ? "1" : "0"); await refresh(); });
  $("#asset-overrides").addEventListener("change", async (e) => { await api("set_config", "Mods", "AssetOverrides", e.target.checked ? "1" : "0"); await refresh(); });
  $("#overrides-folder").addEventListener("change", async (e) => { await api("set_config", "Mods", "AssetOverridesFolder", e.target.value.trim()); await refresh(); });
  $("#overrides-browse").addEventListener("click", async () => { await api("pick_folder", "Mods", "AssetOverridesFolder"); await refresh(); });
  $("#missing-remove").addEventListener("click", async () => { await api("remove_missing_mods"); await refresh(); });

  // graphics
  $("#gfx-reset").addEventListener("click", async () => {
    for (const [k, v] of Object.entries(GFX_DEFAULTS)) await api("set_config", "Video", k, v);
    await refresh();
  });

  // build
  $("#prereq-check").addEventListener("click", checkPrereqs);
  $("#vs-install").addEventListener("click", async () => { const r = await api("install_build_tools"); if (!r.ok) toast(r.error, true); });
  $("#vs-download").addEventListener("click", () => api("open_url", prereq ? prereq.vs_url : "https://aka.ms/vs/17/release/vs_BuildTools.exe"));
  $("#build-start").addEventListener("click", async () => {
    const r = await api("start_build", $("#build-force").checked);
    if (!r.ok) { toast(r.error, true); return; }
    buildNext = 0;
    $("#build-log").textContent = "";
    if (buildTimer) clearInterval(buildTimer);
    buildTimer = setInterval(pollBuild, 700);
    pollBuild();
  });
  $("#build-cancel").addEventListener("click", () => api("cancel_build"));
}

let bound = false;
function bindOnce() {
  if (bound) return;
  bound = true;
  bindEvents();
}
// Bind the buttons as soon as the backend bridge exists; never keep the page waiting without the buttons.
window.addEventListener("pywebviewready", bindOnce, { once: true });
if (location.protocol !== "file:" || window.pywebview) bindOnce();
setTimeout(bindOnce, 1500);

(async function main() {
  await ready();
  bindOnce();
  applyLanguage();
  await refresh();  // loads in the background; the tabs already work
  if (state) $("#footer-text").textContent = t("footer", { v: state.launcher.version, a: state.launcher.author });
})();
