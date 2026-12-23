/* Urban Reign PC port: mod API (C, version 5 - ABI backwards-compatible with v2, v3 and v4).
 *
 * Phase 5A active; future 5B/5C host pointers are NULL until implemented (always check before calling).
 *
 * Rules kept from v2..v4:
 *  - Append-only: every v5 field of UrbanModHost comes after set_window (offset 168); every v5 field of UrbanModUi
 *    comes after end_disabled (offset 232). UrbanGuestRegs (v3, 408 bytes) is NOT changed.
 *  - A mod must check host->version >= 5 before reading any v5 field (an older host's struct ends earlier), and
 *    ui->version >= 5 before calling any v5 UrbanModUi function.
 *  - Host calls carry no mod argument: they apply to the mod whose callback is running (thread-local current mod,
 *    as set_tab / set_window today). Called outside any mod callback they do nothing / fail.
 *  - Every pointer returned as const char * stays valid until the mod is unloaded.
 *
 * Threads (same names as the v4 header):
 *   MAIN = host/window thread (raylib loop, ps2x::menu::hostTick, loads mods, calls urban_mod_init)
 *   GS   = GS / present thread (ImGui: tabs, standalone windows, HUD overlays)
 *   EE   = game thread (on_frame callbacks, PS2 function hooks, guest calls)
 * Each v5 function documents which threads may call it.
 */
#ifndef URBAN_MOD_API_H
#define URBAN_MOD_API_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define URBAN_MOD_API_VERSION 5u

#if defined(_WIN32)
#define URBAN_MOD_EXPORT __declspec(dllexport)
#else
#define URBAN_MOD_EXPORT __attribute__((visibility("default")))
#endif

/* =====================================================================================================
 * UrbanModUi: immediate-mode UI for a tab / standalone window (the game's ImGui 1.92). int results are
 * 1 = clicked / changed / open. UTF-8 text. GS thread only.
 * ===================================================================================================== */
typedef struct UrbanModUi
{
    uint32_t version;
    int (*begin_window)(const char *title, int *open, float width, float height); /* host use; mods draw inside a tab */
    void (*end_window)(void);
    int (*begin_tab_bar)(const char *id);
    void (*end_tab_bar)(void);
    int (*begin_tab)(const char *label);
    void (*end_tab)(void);
    void (*text)(const char *text);
    void (*text_wrapped)(const char *text);
    void (*text_disabled)(const char *text);
    void (*text_colored)(uint32_t rgba, const char *text); /* R in the low byte, e.g. 0xFF2ABFE8 = yellow */
    void (*heading)(const char *text);
    int (*checkbox)(const char *label, int *value);
    int (*button)(const char *label);
    void (*same_line)(void);
    void (*separator)(void);
    void (*spacing)(void);
    int (*begin_child)(const char *id, float width, float height); /* always pair with end_child */
    void (*end_child)(void);
    void (*push_id)(int id);
    void (*pop_id)(void);
    /* version 2 */
    int (*combo)(const char *label, int *current, const char *const *items, int count); /* "##id" hides the label */
    int (*radio)(const char *label, int active);
    int (*small_button)(const char *label);
    void (*separator_text)(const char *text);
    void (*indent)(void);
    void (*unindent)(void);
    void (*set_next_width)(float width); /* width of the next item (0 = default) */
    void (*begin_disabled)(int disabled);
    void (*end_disabled)(void);

    /* version 5 (append-only; only valid when ui->version >= 5) */
    /* Sliders / drags. format = printf format for the shown value (NULL = default, "%.3f" / "%d").
     * flags = URBAN_MOD_UI_* bits. Return 1 when the value changed this frame. Values are clamped to [min, max]
     * unless URBAN_MOD_UI_NO_CLAMP (drag only). */
    int (*slider_float)(const char *label, float *value, float min, float max, const char *format, uint32_t flags);
    int (*slider_int)(const char *label, int *value, int min, int max, const char *format, uint32_t flags);
    int (*drag_float)(const char *label, float *value, float speed, float min, float max, const char *format,
                      uint32_t flags);
    /* Color pickers. Colors are 3 or 4 floats in 0..1 (RGB / RGBA). flags = URBAN_MOD_UI_COLOR_* bits. */
    int (*color_edit3)(const char *label, float rgb[3], uint32_t flags);
    int (*color_edit4)(const char *label, float rgba[4], uint32_t flags);
    /* Single-line text field. buf_size includes the terminating NUL. flags = URBAN_MOD_UI_INPUT_* bits.
     * Return 1 when the text changed (every edit), or, with URBAN_MOD_UI_INPUT_ENTER, only when Enter was pressed. */
    int (*input_text)(const char *label, char *buf, uint32_t buf_size, uint32_t flags);
    /* Sections. collapsing_header: returns 1 when open (no tree_pop). tree_node: returns 1 when open, and only then
     * the caller must call tree_pop. flags = URBAN_MOD_UI_TREE_* bits. */
    int (*collapsing_header)(const char *label, uint32_t flags);
    int (*tree_node)(const char *label, uint32_t flags);
    void (*tree_pop)(void);
    /* Hover / tooltips. is_item_hovered: the last item is hovered (flags = URBAN_MOD_UI_HOVER_*). */
    int (*is_item_hovered)(uint32_t flags);
    void (*set_tooltip)(const char *text);          /* show now (use inside "if (ui->is_item_hovered(0))") */
    void (*set_item_tooltip)(const char *text);     /* same, only if the last item is hovered */
    /* Tables (columns with headers, resizing). begin_table returns 1 when visible; only then call end_table.
     * flags = URBAN_MOD_UI_TABLE_* bits. table_setup_column before the first table_next_row (optional). */
    int (*begin_table)(const char *id, int columns, uint32_t flags);
    void (*table_setup_column)(const char *label, uint32_t flags, float width_or_weight);
    void (*table_headers_row)(void);
    int (*table_next_column)(void);                 /* advances to the next cell (new row after the last column) */
    void (*table_next_row)(void);
    void (*end_table)(void);
    /* Width of the next items until pop_item_width. width > 0 pixels, 0 = default, < 0 = align to the right edge
     * minus -width. */
    void (*push_item_width)(float width);
    void (*pop_item_width)(void);
    /* fraction 0..1 (< 0 = animated indeterminate). overlay = text on the bar (NULL = percentage).
     * width/height 0 = default size. */
    void (*progress_bar)(float fraction, float width, float height, const char *overlay);
    /* Content width / height available in the current window or child (for custom layouts). */
    float (*avail_width)(void);
    float (*avail_height)(void);
    /* 1 while a text field of any mod window has keyboard focus (mods can ignore their own hotkeys then). */
    int (*wants_text_input)(void);
} UrbanModUi;

/* UrbanModUi v5 flags */
#define URBAN_MOD_UI_NO_CLAMP          (1u << 0)  /* drag_float: allow values outside [min, max] */
#define URBAN_MOD_UI_LOG_SCALE         (1u << 1)  /* slider_float / drag_float: logarithmic */
#define URBAN_MOD_UI_ALWAYS_CLAMP      (1u << 2)  /* drag_float: clamp typed values too */
#define URBAN_MOD_UI_COLOR_NO_ALPHA    (1u << 0)  /* color_edit4: ignore alpha */
#define URBAN_MOD_UI_COLOR_NO_INPUTS   (1u << 1)  /* no numeric input next to the swatch */
#define URBAN_MOD_UI_COLOR_HSV         (1u << 2)
#define URBAN_MOD_UI_INPUT_ENTER       (1u << 0)  /* input_text: report change only on Enter */
#define URBAN_MOD_UI_INPUT_DECIMAL     (1u << 1)
#define URBAN_MOD_UI_INPUT_READ_ONLY   (1u << 2)
#define URBAN_MOD_UI_INPUT_PASSWORD    (1u << 3)
#define URBAN_MOD_UI_TREE_DEFAULT_OPEN (1u << 0)
#define URBAN_MOD_UI_HOVER_ALLOW_DISABLED (1u << 0)
#define URBAN_MOD_UI_TABLE_BORDERS     (1u << 0)
#define URBAN_MOD_UI_TABLE_ROW_BG      (1u << 1)
#define URBAN_MOD_UI_TABLE_RESIZABLE   (1u << 2)
#define URBAN_MOD_UI_TABLE_SCROLL_Y    (1u << 3)
#define URBAN_MOD_UI_TABLE_SIZING_STRETCH (1u << 4)
#define URBAN_MOD_UI_COLUMN_WIDTH_FIXED (1u << 0) /* table_setup_column: width_or_weight = pixels */
#define URBAN_MOD_UI_COLUMN_NO_HEADER  (1u << 1)

/* =====================================================================================================
 * version 4: standalone mod windows (set_window). Unchanged.
 * ===================================================================================================== */
#define URBAN_MOD_KEYMOD_NONE  0u
#define URBAN_MOD_KEYMOD_CTRL  (1u << 0)
#define URBAN_MOD_KEYMOD_SHIFT (1u << 1)
#define URBAN_MOD_KEYMOD_ALT   (1u << 2)
#define URBAN_MOD_KEY_SPACE 32u
#define URBAN_MOD_KEY_0 48u
#define URBAN_MOD_KEY_9 57u
#define URBAN_MOD_KEY_A 65u
#define URBAN_MOD_KEY_M 77u
#define URBAN_MOD_KEY_Z 90u
#define URBAN_MOD_KEY_F1 290u
#define URBAN_MOD_KEY_F2 291u
#define URBAN_MOD_KEY_F12 301u

typedef void (*UrbanModDrawFn)(const UrbanModUi *ui, void *user);
typedef void (*UrbanModFrameFn)(void *user);

/* =====================================================================================================
 * version 3: guest CPU register view for PS2 function hooks (maps to R5900Context). FROZEN: 408 bytes.
 * Only the low 64 bits of each 128-bit GPR are visible here; the upper halves and VU0 are in UrbanGuestRegsEx.
 * ===================================================================================================== */
typedef struct UrbanGuestRegs
{
    uint64_t r[32];  /* Low 64 bits of MIPS GPRs ($zero..$ra); writes to r[0] are ignored. */
    uint32_t pc;     /* Guest program counter. */
    uint32_t reserved;
    uint64_t hi;
    uint64_t lo;
    float f[32];     /* COP1 FPU single-precision registers ($f0..$f31). */
} UrbanGuestRegs;

typedef void (*UrbanCallOriginalFn)(void *orig_ctx);
typedef void (*UrbanHookObserverFn)(uint8_t *rdram, UrbanGuestRegs *regs, void *user);
/* Return 1 = handled (do not invoke original unless call_original was called); 0 = passthrough to original. */
typedef int (*UrbanHookReplaceFn)(uint8_t *rdram, UrbanGuestRegs *regs, UrbanCallOriginalFn call_original,
                                  void *orig_ctx, void *user);

/* =====================================================================================================
 * version 5 types
 * ===================================================================================================== */

/* ---- Pillar 1: free 2D HUD overlay (GS thread, every present, even with F2 and all mod windows closed) ---- */
typedef struct UrbanModHudDraw
{
    uint32_t version;        /* 5 */
    uint32_t flags;          /* reserved, 0 */
    float screen_width;      /* pixels of the presented image (ImGui DisplaySize) */
    float screen_height;
    float ui_scale;          /* host UI scale (1.0 at ~900 px height), for text sizes that follow the window */
    float reserved0;
    /* Pixel coordinates, origin top-left. Colors are RGBA with R in the low byte (same as text_colored). */
    void (*text)(float x, float y, uint32_t rgba, float size, const char *utf8); /* size in px, 0 = default */
    float (*text_width)(const char *utf8, float size);
    void (*rect_filled)(float x0, float y0, float x1, float y1, uint32_t rgba, float rounding);
    void (*rect_outline)(float x0, float y0, float x1, float y1, uint32_t rgba, float rounding, float thickness);
    void (*line)(float x0, float y0, float x1, float y1, uint32_t rgba, float thickness);
    void (*circle_filled)(float cx, float cy, float radius, uint32_t rgba);
    void (*circle_outline)(float cx, float cy, float radius, uint32_t rgba, float thickness);
    void (*triangle_filled)(float x0, float y0, float x1, float y1, float x2, float y2, uint32_t rgba);
    /* Clip rectangle for later primitives (push/pop must be paired). */
    void (*push_clip)(float x0, float y0, float x1, float y1);
    void (*pop_clip)(void);
} UrbanModHudDraw;
typedef void (*UrbanModHudFn)(const UrbanModHudDraw *hud, void *user);

/* ---- Pillar 2: hooks ---- */
/* Returned by observe_function_ex / replace_function_ex. 0 = failed. Unique for the whole process lifetime. */
typedef int32_t UrbanHookId;
#define URBAN_MOD_HOOK_PRIORITY_DEFAULT 0
/* Higher priority runs first (outermost). Same priority: registration order, first registered = outermost (FIFO). */


/* ---- Pillar 3: post-processing / presentation ---- */
#define URBAN_POST_OVERRIDE_EXPOSURE   (1u << 0)
#define URBAN_POST_OVERRIDE_CONTRAST   (1u << 1)
#define URBAN_POST_OVERRIDE_SATURATION (1u << 2)
#define URBAN_POST_OVERRIDE_GAMMA      (1u << 3)
#define URBAN_POST_OVERRIDE_BRIGHTNESS (1u << 4)
#define URBAN_POST_OVERRIDE_TINT       (1u << 5)
#define URBAN_POST_OVERRIDE_BLOOM      (1u << 6)
#define URBAN_POST_OVERRIDE_VIGNETTE   (1u << 7)
#define URBAN_POST_OVERRIDE_LUT        (1u << 8)

typedef struct UrbanPostProcessParams
{
    uint32_t size;        /* sizeof(UrbanPostProcessParams) as the mod compiled it (lets the host grow the struct) */
    uint32_t version;     /* 5 */
    uint32_t overrides;   /* URBAN_POST_OVERRIDE_* : which fields below are applied; others keep the player's setting */
    int32_t priority;     /* higher wins per field when several mods override the same field */
    float exposure;       /* stops, 0 = unchanged (host maps to brightness) */
    float brightness;     /* 1 = unchanged */
    float contrast;       /* 1 = unchanged */
    float saturation;     /* 1 = unchanged, 0 = grayscale */
    float gamma;          /* 1 = unchanged */
    float tint[3];        /* multiplier per channel, 1,1,1 = unchanged */
    float bloom_intensity;/* 0 = off */
    float bloom_threshold;/* 0..1 */
    float vignette;       /* 0 = off .. 1 */
    float reserved0;
    const char *lut_path; /* optional 3D LUT (.cube) on the host, NULL = none. Relative paths are under mod_dir. */
    uint32_t reserved1[4];
} UrbanPostProcessParams;

/* ---- Pillar 3: AFS ---- */
/* afs_archive_id: index of the archive in the disc root, as URBAN_AFS_* below (DVD000 = 0, DVD001 = 1). */
#define URBAN_AFS_DVD000 0u
#define URBAN_AFS_DVD001 1u

typedef struct UrbanAfsEntryInfo
{
    uint32_t size;           /* sizeof(UrbanAfsEntryInfo) */
    uint32_t archive_id;
    uint32_t file_index;
    uint32_t original_size;  /* bytes in the disc archive */
    uint32_t current_size;   /* bytes the game sees now (override size if overridden) */
    uint32_t overridden;     /* 1 if a loose-file or runtime override is active */
    uint32_t runtime;        /* 1 if the active override was registered at runtime by a mod */
    uint32_t reserved0;
    char name[32];           /* AFS directory name, "" if the archive has no directory */
} UrbanAfsEntryInfo;

/* ---- Pillar 4: input ---- */
/* Buttons: active-HIGH (1 = pressed), same bit layout as ps2x::iop::PadButton. */
#define URBAN_PAD_SELECT   (1u << 0)
#define URBAN_PAD_L3       (1u << 1)
#define URBAN_PAD_R3       (1u << 2)
#define URBAN_PAD_START    (1u << 3)
#define URBAN_PAD_UP       (1u << 4)
#define URBAN_PAD_RIGHT    (1u << 5)
#define URBAN_PAD_DOWN     (1u << 6)
#define URBAN_PAD_LEFT     (1u << 7)
#define URBAN_PAD_L2       (1u << 8)
#define URBAN_PAD_R2       (1u << 9)
#define URBAN_PAD_L1       (1u << 10)
#define URBAN_PAD_R1       (1u << 11)
#define URBAN_PAD_TRIANGLE (1u << 12)
#define URBAN_PAD_CIRCLE   (1u << 13)
#define URBAN_PAD_CROSS    (1u << 14)
#define URBAN_PAD_SQUARE   (1u << 15)

typedef struct UrbanPadState
{
    uint32_t size;        /* set by the caller to sizeof(UrbanPadState) */
    uint32_t connected;   /* 1 if a controller / keyboard mapping feeds this player */
    uint32_t buttons;     /* URBAN_PAD_* bits held (physical, before mod capture) */
    uint32_t pressed;     /* bits that went down since the previous host sample */
    uint32_t released;    /* bits that went up since the previous host sample */
    uint32_t game_buttons;/* bits the game actually receives (0 while captured / menu open) */
    uint8_t left_x, left_y, right_x, right_y; /* 0..255, 0x80 = center (PS2 convention, Y down = 255) */
    uint8_t pressure[12]; /* order of ps2x::iop::PadPressure: Right, Left, Up, Down, Triangle, Circle, Cross, Square,
                             L1, R1, L2, R2 */
    uint8_t reserved0[4];
} UrbanPadState;

typedef struct UrbanMouseState
{
    uint32_t size;       /* set by the caller to sizeof(UrbanMouseState) */
    uint32_t buttons;    /* bit 0 left, 1 right, 2 middle (held) */
    uint32_t pressed;    /* went down this host frame */
    uint32_t released;
    float x, y;          /* client pixels of the game window */
    float wheel;         /* notches this host frame, positive = up */
    int32_t captured_by_game; /* 1 if the game hid/captured the cursor (mouse camera) */
    int32_t reserved0;
} UrbanMouseState;

/* set_input_capture flags (per calling mod; the host ORs all mods). Cleared automatically on shutdown/unload. */
#define URBAN_INPUT_CAPTURE_PAD      (1u << 0) /* the game receives idle pads */
#define URBAN_INPUT_CAPTURE_KEYBOARD (1u << 1) /* keyboard bindings do not reach the game */
#define URBAN_INPUT_CAPTURE_MOUSE    (1u << 2) /* mouse camera does not reach the game; cursor shown */

/* ---- Pillar 5: extended guest registers ---- */
typedef struct UrbanGuestRegsEx
{
    uint32_t size;       /* set by the caller to sizeof(UrbanGuestRegsEx) */
    uint32_t version;    /* 5 */
    uint64_t r[32][2];   /* full 128-bit GPRs: r[i][0] = low 64 bits (same as UrbanGuestRegs.r[i]), r[i][1] = high */
    uint32_t pc;
    uint32_t sa;         /* shift amount register */
    uint64_t hi, lo, hi1, lo1;
    float f[32];
    uint32_t fcr31;
    uint32_t reserved0;
    float vu0_vf[32][4]; /* VU0 vector float registers, [i][0..3] = x, y, z, w */
    uint16_t vu0_vi[16];
    uint16_t reserved1[8];
    float vu0_acc[4];
    float vu0_q, vu0_i, vu0_p;
    uint32_t vu0_mac_flags;
    uint32_t vu0_clip_flags;
    uint32_t vu0_status;
    uint32_t reserved2[3];
} UrbanGuestRegsEx;

/* Which parts of UrbanGuestRegsEx a write applies to. */
#define URBAN_REGS_WRITE_GPR   (1u << 0)  /* r[][] (r[0] ignored), hi/lo/hi1/lo1, sa */
#define URBAN_REGS_WRITE_FPU   (1u << 1)
#define URBAN_REGS_WRITE_VU0   (1u << 2)

/* =====================================================================================================
 * Host table
 * ===================================================================================================== */
typedef struct UrbanModHost
{
    uint32_t version;   /* URBAN_MOD_API_VERSION of the game */
    const char *mod_name;
    const char *language; /* "pt" or "en", as the launcher */

    void (*log)(const char *text);

    int (*read)(uint32_t address, void *out, uint32_t size);
    int (*write)(uint32_t address, const void *data, uint32_t size);

    int (*add_patches)(const char *name, const char *description, const char *pnach_text, int enabled, int show);
    void (*set_patches_enabled)(int id, int enabled);
    int (*patches_enabled)(int id);

    void (*set_tab)(UrbanModDrawFn draw, void *user);
    void (*on_frame)(UrbanModFrameFn frame, void *user);

    const char *(*get_setting)(const char *key, const char *fallback);
    void (*set_setting)(const char *key, const char *value);

    /* version 2 */
    uint32_t (*state_loads)(void);

    /* version 3 */
    int (*observe_function)(uint32_t guest_pc, const char *tag, UrbanHookObserverFn fn, void *user);
    int (*replace_function)(uint32_t guest_pc, const char *tag, UrbanHookReplaceFn fn, void *user);
    uint32_t (*ee_ram_size)(void);
    uint32_t (*alloc_ee_ram)(uint32_t size, uint32_t align);
    int (*free_ee_ram)(uint32_t guest_addr);
    uint32_t (*ee_ram_free_bytes)(void);
    uint32_t (*afs_override_count)(void);

    /* version 4 */
    void (*set_window)(const char *title, uint32_t hotkey_mods, uint32_t hotkey_key, UrbanModDrawFn draw, void *user);

    /* ================================ version 5 (append-only) ================================ */

    /* ---- Pillar 2: paths & lifecycle ---- */
    /* Absolute, canonical UTF-8 path of the calling mod's folder (the folder its DLL/.so was loaded from,
     * mods/<Name>). Any thread (inside a mod callback). NULL outside a callback. */
    const char *(*mod_dir)(void);
    /* Absolute UTF-8 path of the folder where the mod's settings.ini is kept (the user's mods/<Name>; may differ
     * from mod_dir when the mod is installed in a read-only game folder). Always writable. */
    const char *(*mod_settings_dir)(void);
    /* 1 if the host supports hot-reload (it will call urban_mod_shutdown and reload the library). */
    uint32_t (*hot_reload_supported)(void);

    /* ---- Pillar 2: hook chaining & removal ---- */
    /* Same as v3 observe_function, but returns a handle for remove_hook. Observers run in registration order before
     * the replace chain. MAIN (init) or EE. */
    UrbanHookId (*observe_function_ex)(uint32_t guest_pc, const char *tag, UrbanHookObserverFn fn, void *user);
    /* Adds a replace hook to the chain at guest_pc (several mods may hook the same address). The outermost hook runs
     * first; its call_original runs the next hook in the chain, and the last one's call_original runs the original
     * recompiled PS2 function (or the port's native replacement if it had one). v3 replace_function joins the same
     * chain at URBAN_MOD_HOOK_PRIORITY_DEFAULT. Returns a handle, 0 on failure. MAIN (init) or EE. */
    UrbanHookId (*replace_function_ex)(uint32_t guest_pc, const char *tag, UrbanHookReplaceFn fn, void *user,
                                       int32_t priority);
    /* Removes a hook created by *_ex by the calling mod. Returns 1 if removed. A hook removed while it is running
     * (on the EE thread) is unlinked at once and its record freed after the current call returns. Only the mod that
     * created the hook can remove it. MAIN or EE. */
    int (*remove_hook)(UrbanHookId hook_id);

    /* ---- Pillar 2: inter-mod service bus ---- */
    /* 1 if a mod with this folder name (case-insensitive) is loaded and did not decline / crash. Any thread. */
    int (*is_mod_loaded)(const char *name);
    /* Publishes api (a pointer to a struct/table owned by the calling mod, must stay valid until the mod unloads or
     * unregisters) under name. Names are global; convention "<ModName>.<service>". Returns 1, or 0 if the name is
     * already registered by another mod. Registering the same name again from the same mod replaces it. MAIN (init)
     * recommended; any thread allowed (mutex). */
    int (*register_service)(const char *name, uint32_t version, const void *api);
    int (*unregister_service)(const char *name);
    /* Returns the api pointer registered under name if its version >= min_version, else NULL. The caller must know
     * the service's struct layout. Do not cache across frames without checking is_mod_loaded (hot-reload). */
    const void *(*get_service)(const char *name, uint32_t min_version);

    /* ---- Pillar 1: HUD overlay ---- */
    /* Registers a draw callback called on the GS thread at every present, under the F2 menu and mod windows, even when
     * both are closed. It never receives or captures input. draw = NULL unregisters. GS / MAIN / EE (registration). */
    void (*set_hud_overlay)(UrbanModHudFn draw, void *user);

    /* ---- Pillar 3: post-processing ---- */
    /* Sets the calling mod's post-process layer (copied by the host). Returns 1, or 0 if post-processing is not
     * available (e.g. native renderer). Any thread. */
    int (*set_post_process)(const UrbanPostProcessParams *params);
    /* Removes the calling mod's layer. Any thread. */
    void (*reset_post_process)(void);

    /* ---- Pillar 3: runtime AFS overrides ---- */
    /* Makes the game read host_path instead of entry file_index of the archive. Relative host_path is under mod_dir.
     * Takes effect on the next disc read of that entry (data the game already loaded stays as it is). Overrides
     * larger than the original are placed in virtual sectors like loose-file overrides, and the fncc size table is
     * updated. Returns 1 on success. MAIN (init) or EE. */
    int (*register_afs_override)(uint32_t afs_archive_id, uint32_t file_index, const char *host_path);
    /* Removes the calling mod's runtime override for that entry (back to the loose-file override or the disc). */
    int (*clear_afs_override)(uint32_t afs_archive_id, uint32_t file_index);
    /* Fills info (info->size must be set by the caller). Returns 1 on success. Any thread. */
    int (*get_afs_entry_info)(uint32_t afs_archive_id, uint32_t file_index, UrbanAfsEntryInfo *info);
    /* Copies up to capacity bytes of the entry as the game sees it now (override included) into out, starting at
     * byte offset. Returns the number of bytes copied, or -1 on error. Any thread (reads the disc image). */
    int32_t (*read_afs_entry)(uint32_t afs_archive_id, uint32_t file_index, uint32_t offset, void *out,
                              uint32_t capacity);

    /* ---- Pillar 4: input ---- */
    /* player: 0..7 (0 = P1; 2..7 = multitap slots). Returns 1 on success. Any thread (snapshot of the last sample). */
    int (*get_pad_state)(int player, UrbanPadState *out);
    /* key: raylib KeyboardKey (same codes as set_window hotkeys). Physical state, not affected by capture.
     * is_key_pressed = went down this host frame. MAIN thread only returns edges reliably; treat as best effort on
     * other threads. Any thread allowed. */
    int (*is_key_down)(uint32_t key);
    int (*is_key_pressed)(uint32_t key);
    int (*get_mouse_state)(UrbanMouseState *out);
    /* Sets the calling mod's capture flags (URBAN_INPUT_CAPTURE_*). 0 releases. Any thread. */
    void (*set_input_capture)(uint32_t flags);
    uint32_t (*input_capture)(void); /* combined capture flags of all mods (plus F2 menu = all) */

    /* ---- Pillar 4: time ---- */
    /* Per mod; the effective scale is the minimum of all mods' requests and the player's own speed setting.
     * 1.0 = normal, 0.25 = quarter speed, 0.0 = pause (EE stops at a vblank boundary; GS keeps presenting, UI keeps
     * working, audio is paused). Clamped to [0, 4]. Restored to 1.0 when the mod unloads. Any thread. */
    void (*set_time_scale)(float scale);
    float (*time_scale)(void); /* effective scale */
    /* While paused (effective scale 0), lets the game run exactly 'frames' vblanks and pauses again. Cumulative. */
    void (*request_frame_step)(uint32_t frames);
    uint64_t (*frame_counter)(void); /* vblank tick */

    /* ---- Pillar 5: guest calls & extended registers ---- */
    /* EE thread only, from on_frame or a hook. Calls the guest function at guest_pc on the current EE context:
     * the host saves the live context, loads regs (all of UrbanGuestRegs, $ra replaced by a host sentinel unless
     * flags has URBAN_CALL_KEEP_RA), sets $sp as given, runs the function (through the hook chain of guest_pc) until
     * it returns to the sentinel, writes the resulting registers back to regs and restores the live context.
     * The caller sets arguments in regs->r[4..11] / regs->f[12..19] and reads results from regs->r[2..3] / f[0].
     * Nested calls allowed up to depth 8. Returns 1 on success, 0 if not on the EE thread, no such function, depth
     * exceeded, or the guest crashed / timed out (then the context is restored). */
    int (*call_guest_function)(uint32_t guest_pc, UrbanGuestRegs *regs, uint32_t flags);
    /* Extended register snapshot of the EE context that is running the current hook / frame callback. EE thread only;
     * inside a hook the snapshot includes the hook's pending UrbanGuestRegs changes. Returns 1 on success. */
    int (*get_guest_regs_ex)(UrbanGuestRegsEx *out);
    /* Applies the parts selected by mask. Inside a hook, GPR low halves / pc / hi / lo / f are also copied back to the
     * hook's UrbanGuestRegs so they are not overwritten when the hook returns. EE thread only. */
    int (*set_guest_regs_ex)(const UrbanGuestRegsEx *in, uint32_t mask);
    /* VU0 convenience (EE thread only). out_xyzw / xyzw: 4 floats. index 0..31 (vf) / 0..15 (vi). */
    int (*read_vu0_vf)(uint32_t index, float out_xyzw[4]);
    int (*write_vu0_vf)(uint32_t index, const float xyzw[4]);
} UrbanModHost;

#define URBAN_CALL_KEEP_RA (1u << 0)

/* Exported by the mod: return 1 to stay loaded, 0 to be unloaded (e.g. host->version too old). */
URBAN_MOD_EXPORT int urban_mod_init(const UrbanModHost *host);

/* version 5, optional export. Called by the host before the mod's library is unloaded (hot-reload), when the mod is
 * switched off, and at app exit. Runs on the MAIN thread while the EE thread is paused at a safe point (not inside a
 * hook). After it returns, the host removes everything still registered by the mod: hooks, tab, windows, HUD overlay,
 * services, input capture, time scale, post-process layer, runtime AFS overrides, patch groups, and frees the
 * extended EE RAM blocks it allocated with alloc_ee_ram. The mod should restore any guest memory it changed and
 * release its own host resources (threads, files). Keep it short (< 1 s). */
typedef void (*UrbanModShutdownFn)(void);
/* URBAN_MOD_EXPORT void urban_mod_shutdown(void); */

#ifdef __cplusplus
}
#endif

#endif
