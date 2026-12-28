#include "ui_renderer.h"
#include "../media/cover_loader.h"
#include <intraFont.h>
#include <pspdisplay.h>
#include <pspge.h>
#include <pspgu.h>
#include <psppower.h>
#include <psprtc.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#define SCR_WIDTH    480
#define SCR_HEIGHT   272
#define BUF_WIDTH    512
#define FRAME_SIZE   (BUF_WIDTH * SCR_HEIGHT * 4)

#define ABGR(a, r, g, b) (((uint32_t)(a) << 24) | ((uint32_t)(b) << 16) | ((uint32_t)(g) << 8) | (uint32_t)(r))

#define COL_BG_TOP       ABGR(255, 3, 7, 16)
#define COL_BG_MID       ABGR(255, 6, 18, 42)
#define COL_BG_BOT       ABGR(255, 2, 6, 16)
#define COL_ELECTRIC     ABGR(255, 0, 178, 255)
#define COL_GLOW_BRIGHT  ABGR(255, 95, 225, 255)
#define COL_WHITE        ABGR(255, 245, 250, 255)
#define COL_SILVER       ABGR(200, 185, 200, 222)
#define COL_MUTED        ABGR(165, 130, 155, 190)
#define COL_SHADOW       ABGR(185, 0, 0, 0)

typedef struct {
    uint32_t color;
    int16_t  x, y, z;
} ColorVertex;

typedef struct {
    int16_t  u, v;
    uint32_t color;
    int16_t  x, y, z;
} TexVertex;

/* Cache LRU ligera para portadas ICON0.PNG + fondo PIC1.PNG activo (RAM acotada) */
#define ICON_CACHE_SLOTS 8

typedef struct {
    char      path[MAX_PATH_LEN];
    GuTexture tex;
    int       tried;
    uint32_t  last_used;
} IconSlot;

static unsigned int __attribute__((aligned(16))) g_gu_list[131072];
static void *g_fbp0 = (void *)0;
static void *g_fbp1 = (void *)FRAME_SIZE;

static intraFont *g_font = NULL;
static IconSlot   g_icon_cache[ICON_CACHE_SLOTS];
static char       g_pic1_path[MAX_PATH_LEN];
static GuTexture  g_pic1_tex;
static int        g_pic1_tried = 0;
static float      g_pic1_alpha = 0.0f;

static float g_anim_cat = 0.0f;
static float g_anim_sel = 0.0f;
static int   g_last_cat = -1;
static int   g_last_sel = -1;
static uint32_t g_sel_stable_frames = 0;

static void draw_rect_grad(int x, int y, int w, int h, uint32_t c_top, uint32_t c_bot) {
    ColorVertex *v = (ColorVertex *)sceGuGetMemory(4 * sizeof(ColorVertex));
    if (!v) return;
    v[0].color = c_top; v[0].x = (int16_t)x;       v[0].y = (int16_t)y;       v[0].z = 0;
    v[1].color = c_top; v[1].x = (int16_t)(x + w); v[1].y = (int16_t)y;       v[1].z = 0;
    v[2].color = c_bot; v[2].x = (int16_t)x;       v[2].y = (int16_t)(y + h); v[2].z = 0;
    v[3].color = c_bot; v[3].x = (int16_t)(x + w); v[3].y = (int16_t)(y + h); v[3].z = 0;
    sceGuDrawArray(GU_TRIANGLE_STRIP, GU_COLOR_8888 | GU_VERTEX_16BIT | GU_TRANSFORM_2D, 4, NULL, v);
}

static void draw_rect(int x, int y, int w, int h, uint32_t c) {
    draw_rect_grad(x, y, w, h, c, c);
}

static void draw_texture_rect(const GuTexture *tex, int x, int y, int w, int h, uint32_t tint) {
    if (!tex || !tex->pixels) return;
    sceGuEnable(GU_TEXTURE_2D);
    sceGuTexMode(GU_PSM_8888, 0, 0, 0);
    sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA);
    sceGuTexFilter(GU_LINEAR, GU_LINEAR);
    sceGuTexWrap(GU_CLAMP, GU_CLAMP);
    sceGuTexScale(1.0f, 1.0f);
    sceGuTexOffset(0.0f, 0.0f);
    sceGuTexFlush();
    sceGuTexImage(0, tex->tex_w, tex->tex_h, tex->tex_w, tex->pixels);

    /* Renderizado en franjas de 64 px con GU_TEXTURE_16BIT (coordenadas exactas en pixeles) */
    const int slice_w = 64;
    for (int sx = 0; sx < w; sx += slice_w) {
        int cur_w = (sx + slice_w <= w) ? slice_w : (w - sx);
        int16_t u0 = (int16_t)((sx * tex->width) / w);
        int16_t u1 = (int16_t)(((sx + cur_w) * tex->width) / w);

        TexVertex *v = (TexVertex *)sceGuGetMemory(2 * sizeof(TexVertex));
        if (!v) break;
        v[0].u = u0; v[0].v = 0;                    v[0].color = tint; v[0].x = (int16_t)(x + sx);         v[0].y = (int16_t)y;       v[0].z = 0;
        v[1].u = u1; v[1].v = (int16_t)tex->height; v[1].color = tint; v[1].x = (int16_t)(x + sx + cur_w); v[1].y = (int16_t)(y + h); v[1].z = 0;
        sceGuDrawArray(GU_SPRITES, GU_TEXTURE_16BIT | GU_COLOR_8888 | GU_VERTEX_16BIT | GU_TRANSFORM_2D, 2, NULL, v);
    }
    sceGuDisable(GU_TEXTURE_2D);
}

/* Ondas luminosas animadas estilo XMB oficial de PlayStation */
static void draw_xmb_waves(uint32_t tick, int glow_enabled) {
    sceGuDisable(GU_TEXTURE_2D);
    const int segs = 40;
    const float t = (float)tick * 0.045f;
    const int bands = glow_enabled ? 2 : 1;

    for (int b = 0; b < bands; b++) {
        ColorVertex *v = (ColorVertex *)sceGuGetMemory((segs + 1) * 2 * sizeof(ColorVertex));
        if (!v) return;

        float base_y = (b == 0) ? 132.0f : 158.0f;
        float amp = (b == 0) ? 20.0f : 14.0f;
        float freq = (b == 0) ? 0.013f : 0.017f;
        float speed = (b == 0) ? 1.0f : -0.8f;
        float thick = (b == 0) ? 38.0f : 26.0f;

        uint32_t col_top = (b == 0) ? ABGR(105, 0, 195, 255) : ABGR(78, 85, 225, 255);
        uint32_t col_bot = (b == 0) ? ABGR(10, 0, 90, 195)   : ABGR(8, 0, 130, 230);

        for (int i = 0; i <= segs; i++) {
            int x = (i * SCR_WIDTH) / segs;
            float y = base_y + sinf((float)x * freq + t * speed) * amp
                             + cosf((float)x * 0.007f - t * 0.6f) * (amp * 0.45f);
            v[i * 2].color     = col_top;
            v[i * 2].x         = (int16_t)x;
            v[i * 2].y         = (int16_t)y;
            v[i * 2].z         = 0;
            v[i * 2 + 1].color = col_bot;
            v[i * 2 + 1].x     = (int16_t)x;
            v[i * 2 + 1].y     = (int16_t)(y + thick);
            v[i * 2 + 1].z     = 0;
        }
        sceGuDrawArray(GU_TRIANGLE_STRIP, GU_COLOR_8888 | GU_VERTEX_16BIT | GU_TRANSFORM_2D,
                       (segs + 1) * 2, NULL, v);
    }
}

/* Iconos vectoriales minimalistas estilo XMB PlayStation */
static void draw_category_icon(int cat, int cx, int cy, int active, uint32_t accent) {
    uint32_t c = active ? COL_WHITE : ABGR(150, 165, 188, 215);
    uint32_t sub = active ? accent : ABGR(95, 70, 130, 195);

    if (active) {
        draw_rect(cx - 18, cy - 13, 36, 26, ABGR(55, 0, 150, 255));
        draw_rect(cx - 18, cy + 12, 36, 2, accent);
    }

    switch (cat) {
        case CAT_PSP_GAMES: /* Control / Gamepad PlayStation */
            draw_rect(cx - 12, cy - 4, 24, 9, c);
            draw_rect(cx - 13, cy + 2, 7, 6, c);
            draw_rect(cx + 6, cy + 2, 7, 6, c);
            draw_rect(cx - 9, cy - 1, 5, 2, sub);
            draw_rect(cx + 6, cy - 2, 3, 3, sub);
            break;
        case CAT_PS1: /* Disco clasico PS1 */
            draw_rect(cx - 10, cy - 10, 20, 20, c);
            draw_rect(cx - 7, cy - 7, 14, 14, ABGR(255, 12, 24, 48));
            draw_rect(cx - 3, cy - 3, 6, 6, sub);
            break;
        case CAT_EMULATORS: /* Cartucho / Chip retro */
            draw_rect(cx - 10, cy - 9, 20, 18, c);
            draw_rect(cx - 6, cy - 5, 12, 7, sub);
            draw_rect(cx - 7, cy + 5, 14, 2, ABGR(255, 12, 24, 48));
            break;
        case CAT_APPS: /* Cuadricula de aplicaciones */
            draw_rect(cx - 9, cy - 9, 7, 7, c);
            draw_rect(cx + 2, cy - 9, 7, 7, sub);
            draw_rect(cx - 9, cy + 2, 7, 7, sub);
            draw_rect(cx + 2, cy + 2, 7, 7, c);
            break;
        case CAT_MUSIC: /* Nota musical */
            draw_rect(cx - 6, cy - 8, 12, 3, sub);
            draw_rect(cx - 6, cy - 6, 3, 13, c);
            draw_rect(cx + 3, cy - 6, 3, 11, c);
            draw_rect(cx - 10, cy + 4, 6, 5, c);
            draw_rect(cx - 1, cy + 2, 6, 5, c);
            break;
        case CAT_VIDEO: /* Fotograma de video */
            draw_rect(cx - 11, cy - 8, 22, 16, c);
            draw_rect(cx - 7, cy - 5, 14, 10, ABGR(255, 10, 22, 46));
            draw_rect(cx - 2, cy - 3, 5, 6, sub);
            break;
        case CAT_INTERNET: /* Globo / Red */
            draw_rect(cx - 9, cy - 9, 18, 18, sub);
            draw_rect(cx - 7, cy - 7, 14, 14, ABGR(255, 10, 22, 46));
            draw_rect(cx - 9, cy - 1, 18, 2, c);
            draw_rect(cx - 1, cy - 9, 2, 18, c);
            break;
        case CAT_SETTINGS: /* Engranaje / Ajustes */
        default:
            draw_rect(cx - 8, cy - 8, 16, 16, c);
            draw_rect(cx - 11, cy - 2, 22, 4, c);
            draw_rect(cx - 2, cy - 11, 4, 22, c);
            draw_rect(cx - 4, cy - 4, 8, 8, sub);
            break;
    }
}

/* ---------- Gestion de cache de portadas ICON0.PNG y fondo PIC1.PNG ---------- */

static const GuTexture *get_cached_icon(const char *path, uint32_t tick, int allow_load) {
    if (!path || path[0] == '\0') return NULL;

    for (int i = 0; i < ICON_CACHE_SLOTS; i++) {
        if (g_icon_cache[i].tried && strcmp(g_icon_cache[i].path, path) == 0) {
            g_icon_cache[i].last_used = tick;
            return g_icon_cache[i].tex.pixels ? &g_icon_cache[i].tex : NULL;
        }
    }

    if (!allow_load) return NULL;

    int slot = 0;
    uint32_t oldest = 0xFFFFFFFFU;
    for (int i = 0; i < ICON_CACHE_SLOTS; i++) {
        if (!g_icon_cache[i].tried) {
            slot = i;
            break;
        }
        if (g_icon_cache[i].last_used < oldest) {
            oldest = g_icon_cache[i].last_used;
            slot = i;
        }
    }

    cover_free_texture(&g_icon_cache[slot].tex);
    strncpy(g_icon_cache[slot].path, path, sizeof(g_icon_cache[slot].path) - 1);
    g_icon_cache[slot].path[sizeof(g_icon_cache[slot].path) - 1] = '\0';
    g_icon_cache[slot].tried = 1;
    g_icon_cache[slot].last_used = tick;

    if (cover_load_texture(path, 0, &g_icon_cache[slot].tex) == 0) {
        return &g_icon_cache[slot].tex;
    }
    return NULL;
}

static void update_pic1_for_path(const char *path) {
    if (!path || path[0] == '\0') {
        if (g_pic1_path[0] != '\0') {
            cover_free_texture(&g_pic1_tex);
            g_pic1_path[0] = '\0';
            g_pic1_tried = 0;
            g_pic1_alpha = 0.0f;
        }
        return;
    }
    if (strcmp(g_pic1_path, path) != 0) {
        cover_free_texture(&g_pic1_tex);
        strncpy(g_pic1_path, path, sizeof(g_pic1_path) - 1);
        g_pic1_path[sizeof(g_pic1_path) - 1] = '\0';
        g_pic1_tried = 0;
        g_pic1_alpha = 0.0f;
    }
    if (!g_pic1_tried && g_sel_stable_frames >= 12) {
        g_pic1_tried = 1;
        cover_load_texture(path, 1, &g_pic1_tex);
    }
    if (g_pic1_tex.pixels && g_pic1_alpha < 1.0f) {
        g_pic1_alpha += 0.08f;
        if (g_pic1_alpha > 1.0f) g_pic1_alpha = 1.0f;
    }
}

void ui_invalidate_cache(void) {
    for (int i = 0; i < ICON_CACHE_SLOTS; i++) {
        cover_free_texture(&g_icon_cache[i].tex);
        memset(&g_icon_cache[i], 0, sizeof(g_icon_cache[i]));
    }
    cover_free_texture(&g_pic1_tex);
    g_pic1_path[0] = '\0';
    g_pic1_tried = 0;
    g_pic1_alpha = 0.0f;
}

int ui_init(void) {
    memset(g_icon_cache, 0, sizeof(g_icon_cache));
    memset(&g_pic1_tex, 0, sizeof(g_pic1_tex));
    g_pic1_path[0] = '\0';

    sceGuInit();
    sceGuStart(GU_DIRECT, g_gu_list);
    sceGuDrawBuffer(GU_PSM_8888, g_fbp0, BUF_WIDTH);
    sceGuDispBuffer(SCR_WIDTH, SCR_HEIGHT, g_fbp1, BUF_WIDTH);
    sceGuOffset(2048 - (SCR_WIDTH / 2), 2048 - (SCR_HEIGHT / 2));
    sceGuViewport(2048, 2048, SCR_WIDTH, SCR_HEIGHT);
    sceGuScissor(0, 0, SCR_WIDTH, SCR_HEIGHT);
    sceGuEnable(GU_SCISSOR_TEST);
    sceGuShadeModel(GU_SMOOTH);
    sceGuEnable(GU_BLEND);
    sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
    sceGuDisable(GU_TEXTURE_2D);
    sceGuDisable(GU_DEPTH_TEST);
    sceGuFinish();
    sceGuSync(0, 0);

    sceDisplayWaitVblankStart();
    sceGuDisplay(GU_TRUE);

    /* Fuente oficial del sistema XMB de Sony PSP (solo lectura desde flash0:/font/) */
    intraFontInit();
    g_font = intraFontLoad("flash0:/font/ltn8.pgf", INTRAFONT_CACHE_MED);
    if (!g_font) {
        g_font = intraFontLoad("flash0:/font/ltn0.pgf", INTRAFONT_CACHE_MED);
    }
    return 0;
}

void ui_shutdown(void) {
    ui_invalidate_cache();
    if (g_font) {
        intraFontUnload(g_font);
        g_font = NULL;
    }
    intraFontShutdown();
    sceGuTerm();
}

void ui_render_frame(const NavState *nav, const LauncherConfig *cfg,
                     const GameLibrary *lib, uint32_t frame_tick) {
    int cat = nav->active_category;
    int count = library_count(lib, (LauncherCategory)cat);
    int sel = (count > 0) ? nav->selected_item[cat] : 0;

    if (cat != g_last_cat || sel != g_last_sel) {
        g_last_cat = cat;
        g_last_sel = sel;
        g_sel_stable_frames = 0;
    } else if (g_sel_stable_frames < 1000) {
        g_sel_stable_frames++;
    }

    /* Interpolacion suave estilo XMB */
    g_anim_cat += ((float)cat - g_anim_cat) * 0.22f;
    g_anim_sel += ((float)sel - g_anim_sel) * 0.25f;

    const LibraryEntry *active_entry = (count > 0) ? &lib->items[cat][sel] : NULL;
    int is_media_cat = (cat == CAT_PSP_GAMES || cat == CAT_PS1 || cat == CAT_EMULATORS || cat == CAT_APPS);

    /* Toda lectura de disco (ICON0/PIC1) ocurre ANTES de sceGuStart para evitar parpadeo o bloqueo del GE */
    const GuTexture *visible_icons[4] = { NULL, NULL, NULL, NULL };
    if (count > 0 && is_media_cat && !nav->quick_menu_open) {
        int loaded_one = 0;
        for (int slot_i = 0; slot_i < 4; slot_i++) {
            int delta = slot_i - 1; /* -1, 0, +1, +2 */
            int idx = sel + delta;
            if (idx < 0 || idx >= count) continue;
            int allow_load = (!loaded_one && ((delta == 0 && g_sel_stable_frames >= 2) || g_sel_stable_frames >= 10));
            visible_icons[slot_i] = get_cached_icon(lib->items[cat][idx].path, frame_tick, allow_load);
            if (allow_load && visible_icons[slot_i]) loaded_one = 1;
        }
        update_pic1_for_path(active_entry ? active_entry->path : NULL);
    } else {
        update_pic1_for_path(NULL);
    }

    int pulse = (int)(frame_tick & 63);
    int tri = (pulse < 32) ? pulse : (63 - pulse);
    uint32_t accent = cfg->glow_enabled
        ? ABGR(255, (tri * 65) / 31, 175 + (tri * 55) / 31, 255)
        : COL_ELECTRIC;

    sceGuStart(GU_DIRECT, g_gu_list);
    /* Restaurar estado limpio del GU en cada frame (intraFont activa GU_TEXTURE_2D al final del frame previo) */
    sceGuDisable(GU_TEXTURE_2D);
    sceGuDisable(GU_DEPTH_TEST);
    sceGuEnable(GU_BLEND);
    sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
    sceGuClearColor(COL_BG_TOP);
    sceGuClear(GU_COLOR_BUFFER_BIT);

    /* 1. Fondo XMB negro-azul + PIC1.PNG del juego seleccionado atenuado suavemente */
    draw_rect_grad(0, 0, SCR_WIDTH, 140, COL_BG_TOP, COL_BG_MID);
    draw_rect_grad(0, 140, SCR_WIDTH, 132, COL_BG_MID, COL_BG_BOT);

    if (g_pic1_tex.pixels && g_pic1_alpha > 0.02f) {
        uint8_t a = (uint8_t)(g_pic1_alpha * 145.0f);
        draw_texture_rect(&g_pic1_tex, 0, 0, SCR_WIDTH, SCR_HEIGHT, ABGR(a, 255, 255, 255));
        draw_rect_grad(0, 0, SCR_WIDTH, SCR_HEIGHT, ABGR(155, 3, 8, 20), ABGR(205, 2, 6, 16));
    }

    /* 2. Ondas luminosas estilo PSP XMB */
    draw_xmb_waves(frame_tick, cfg->glow_enabled);

    /* 3. Barra horizontal XMB de 8 categorias (foco en x = 112) */
    const float focus_x = 112.0f;
    const float spacing_x = 68.0f;
    for (int i = 0; i < MAX_CATEGORIES; i++) {
        int ix = (int)(focus_x + ((float)i - g_anim_cat) * spacing_x);
        if (ix < -30 || ix > SCR_WIDTH + 30) continue;
        draw_category_icon(i, ix, 42, (i == cat), accent);
    }

    /* Linea divisoria sutil bajo la barra XMB */
    draw_rect(24, 72, SCR_WIDTH - 48, 1, ABGR(115, 0, 175, 255));

    /* 4. Columna vertical XMB con portadas reales ICON0.PNG (144x80) */
    if (count > 0 && !nav->quick_menu_open) {
        for (int slot_i = 0; slot_i < 4; slot_i++) {
            int delta = slot_i - 1;
            int idx = sel + delta;
            if (idx < 0 || idx >= count) continue;

            int is_sel = (delta == 0);
            const GuTexture *icon = visible_icons[slot_i];

            if (is_sel) {
                /* Tarjeta principal con portada nativa 144x80 + marco luminoso azul electrico */
                int cx = 36, cy = 104, cw = 144, ch = 80;
                draw_rect(cx - 2, cy - 2, cw + 4, ch + 4, accent);
                draw_rect(cx, cy, cw, ch, ABGR(220, 10, 20, 42));
                if (icon) {
                    draw_texture_rect(icon, cx, cy, cw, ch, COL_WHITE);
                } else {
                    draw_rect_grad(cx, cy, cw, ch, ABGR(230, 14, 38, 78), ABGR(230, 6, 16, 36));
                }
                /* Panel translucido para metadatos a la derecha de la portada */
                draw_rect_grad(192, 108, 268, 72, ABGR(160, 8, 24, 54), ABGR(105, 4, 12, 28));
                draw_rect(192, 108, 3, 72, accent);
            } else {
                /* Entradas vecinas en cascada XMB */
                int ny = (delta == -1) ? 76 : (delta == 1 ? 194 : 226);
                int nw = 54, nh = 28;
                int nx = 80;
                draw_rect(nx, ny, nw, nh, ABGR(145, 12, 24, 46));
                if (icon) {
                    draw_texture_rect(icon, nx, ny, nw, nh, ABGR(200, 225, 235, 250));
                }
            }
        }
    }

    /* 5. HUD superior derecho: bateria grafica */
    int batt = scePowerGetBatteryLifePercent();
    if (batt < 0 || batt > 100) batt = 100;
    draw_rect(438, 10, 24, 10, ABGR(180, 190, 210, 235));
    draw_rect(462, 13, 2, 4, ABGR(180, 190, 210, 235));
    draw_rect(440, 12, 20, 6, ABGR(220, 5, 12, 24));
    int fill_w = (batt * 20) / 100;
    uint32_t batt_col = (batt <= 20) ? ABGR(255, 255, 80, 80) : accent;
    if (fill_w > 0) draw_rect(440, 12, fill_w, 6, batt_col);

    /* 6. Superposicion de acceso rapido (START) */
    if (nav->quick_menu_open) {
        draw_rect(0, 0, SCR_WIDTH, SCR_HEIGHT, ABGR(150, 2, 6, 14));
        draw_rect_grad(64, 58, 352, 154, ABGR(240, 10, 24, 54), ABGR(240, 5, 12, 28));
        draw_rect(64, 58, 352, 2, accent);
        draw_rect(64, 210, 352, 2, ABGR(180, 0, 110, 195));
    }

    /* 7. Tipografia oficial Sony PSP XMB (intraFont) renderizada por hardware GU */
    if (g_font) {
        ScePspDateTime now;
        int has_time = (sceRtcGetCurrentClockLocalTime(&now) == 0);

        intraFontSetStyle(g_font, 0.56f, COL_SILVER, COL_SHADOW, 0.0f, INTRAFONT_ALIGN_RIGHT);
        if (has_time) {
            intraFontPrintf(g_font, 432.0f, 19.0f, "%02d:%02d  |  %s",
                            now.hour, now.minute,
                            cfg->cpu_profile == 2 ? "333MHz" : (cfg->cpu_profile == 0 ? "222MHz" : "266MHz"));
        } else {
            intraFontPrintf(g_font, 432.0f, 19.0f, "%s | %d%%", cfg->storage_root, batt);
        }

        /* Nombre de la categoria activa bajo el icono XMB */
        intraFontSetStyle(g_font, 0.62f, COL_GLOW_BRIGHT, COL_SHADOW, 0.0f, INTRAFONT_ALIGN_CENTER);
        intraFontPrintf(g_font, focus_x, 66.0f, "%s", library_category_name((LauncherCategory)cat));

        /* Contador sutil a la derecha de la linea XMB */
        intraFontSetStyle(g_font, 0.52f, COL_MUTED, COL_SHADOW, 0.0f, INTRAFONT_ALIGN_RIGHT);
        intraFontPrintf(g_font, 456.0f, 66.0f, "%d elementos  (%s)", count, cfg->storage_root);

        if (nav->quick_menu_open) {
            intraFontSetStyle(g_font, 0.72f, COL_GLOW_BRIGHT, COL_SHADOW, 0.0f, INTRAFONT_ALIGN_CENTER);
            intraFontPrint(g_font, 240.0f, 84.0f, "ACCESO RAPIDO  |  PSP GO");

            intraFontSetStyle(g_font, 0.58f, COL_WHITE, COL_SHADOW, 0.0f, INTRAFONT_ALIGN_LEFT);
            intraFontPrintf(g_font, 86.0f, 114.0f, "Almacenamiento:  %s", cfg->storage_root);
            intraFontPrintf(g_font, 86.0f, 136.0f, "Perfil CPU:      %s", config_cpu_profile_label(cfg->cpu_profile));
            intraFontPrintf(g_font, 86.0f, 158.0f, "Bateria:         %d%%", batt);

            intraFontSetStyle(g_font, 0.56f, ABGR(255, 110, 235, 180), COL_SHADOW, 0.0f, INTRAFONT_ALIGN_CENTER);
            intraFontPrint(g_font, 240.0f, 194.0f, "[X] Cambiar CPU    [O / START] Cerrar");
        } else if (count == 0) {
            intraFontSetStyle(g_font, 0.64f, COL_SILVER, COL_SHADOW, 0.0f, INTRAFONT_ALIGN_CENTER);
            intraFontPrintf(g_font, 240.0f, 152.0f, "Sin contenido en %s", library_category_name((LauncherCategory)cat));
        } else {
            for (int delta = -1; delta <= 2; delta++) {
                int idx = sel + delta;
                if (idx < 0 || idx >= count) continue;
                const LibraryEntry *it = &lib->items[cat][idx];

                if (delta == 0) {
                    intraFontSetStyle(g_font, 0.72f, COL_WHITE, COL_SHADOW, 0.0f, INTRAFONT_ALIGN_LEFT);
                    intraFontPrintColumn(g_font, 204.0f, 130.0f, 246.0f, it->title);

                    intraFontSetStyle(g_font, 0.54f, COL_GLOW_BRIGHT, COL_SHADOW, 0.0f, INTRAFONT_ALIGN_LEFT);
                    if (it->size_mb > 0) {
                        intraFontPrintf(g_font, 204.0f, 154.0f, "%s  •  %lu MB", it->tag, (unsigned long)it->size_mb);
                    } else {
                        intraFontPrintf(g_font, 204.0f, 154.0f, "%s", it->tag);
                    }

                    intraFontSetStyle(g_font, 0.52f, ABGR(255, 130, 235, 190), COL_SHADOW, 0.0f, INTRAFONT_ALIGN_LEFT);
                    if (cat == CAT_SETTINGS) {
                        intraFontPrint(g_font, 204.0f, 172.0f, "[X] Cambiar / Ejecutar");
                    } else if (cat == CAT_INTERNET) {
                        intraFontPrint(g_font, 204.0f, 172.0f, "[X] Ejecutar accion de red");
                    } else if (cat == CAT_PSP_GAMES || cat == CAT_PS1 || cat == CAT_EMULATORS || cat == CAT_APPS) {
                        intraFontPrint(g_font, 204.0f, 172.0f, it->valid ? "[X] Iniciar ahora" : "[!] Imagen no valida");
                    }
                } else {
                    float ty = (delta == -1) ? 94.0f : (delta == 1 ? 212.0f : 244.0f);
                    intraFontSetStyle(g_font, 0.56f, COL_MUTED, COL_SHADOW, 0.0f, INTRAFONT_ALIGN_LEFT);
                    intraFontPrintf(g_font, 144.0f, ty, "%.38s", it->title);
                }
            }
        }

        /* Mensaje de estado en vivo sobre la leyenda inferior */
        if (nav->status_line[0] != '\0') {
            intraFontSetStyle(g_font, 0.48f, COL_GLOW_BRIGHT, COL_SHADOW, 0.0f, INTRAFONT_ALIGN_LEFT);
            intraFontPrintf(g_font, 16.0f, 250.0f, "%.72s", nav->status_line);
        }

        /* Leyenda inferior limpia y discreta */
        intraFontSetStyle(g_font, 0.48f, COL_SILVER, COL_SHADOW, 0.0f, INTRAFONT_ALIGN_LEFT);
        intraFontPrint(g_font, 16.0f, 265.0f, "D-PAD: Navegar   [X] Iniciar   [O] Atras   [START] Rapido   [HOME] XMB");
    }

    sceGuFinish();
    sceGuSync(0, 0);
    sceDisplayWaitVblankStart();
    sceGuSwapBuffers();
}
