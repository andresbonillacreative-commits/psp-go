#include "ui_renderer.h"
#include <pspdebug.h>
#include <pspdisplay.h>
#include <pspge.h>
#include <pspgu.h>
#include <psppower.h>
#include <stdio.h>
#include <string.h>

#define SCR_WIDTH    480
#define SCR_HEIGHT   272
#define BUF_WIDTH    512
#define FRAME_SIZE   (BUF_WIDTH * SCR_HEIGHT * 4)

/* Colores en formato ABGR (0xAABBGGRR) para PSP GU */
#define ABGR(a, r, g, b) (((uint32_t)(a) << 24) | ((uint32_t)(b) << 16) | ((uint32_t)(g) << 8) | (uint32_t)(r))

#define COL_BG_TOP         ABGR(255, 3, 6, 14)
#define COL_BG_MID         ABGR(255, 7, 15, 34)
#define COL_BG_BOT         ABGR(255, 4, 10, 24)
#define COL_HEADER_TOP     ABGR(255, 6, 12, 26)
#define COL_HEADER_BOT     ABGR(255, 10, 20, 42)
#define COL_SUBBAR_BG      ABGR(255, 10, 18, 36)
#define COL_CARD_TOP       ABGR(255, 13, 22, 42)
#define COL_CARD_BOT       ABGR(255, 9, 16, 32)
#define COL_CARD_BORDER    ABGR(255, 28, 48, 84)
#define COL_SEL_TOP        ABGR(255, 10, 56, 118)
#define COL_SEL_BOT        ABGR(255, 6, 34, 78)
#define COL_TAB_IDLE       ABGR(255, 11, 20, 38)
#define COL_ELECTRIC       ABGR(255, 0, 174, 255)
#define COL_ELECTRIC_DIM   ABGR(255, 0, 92, 165)
#define COL_GLOW_SOFT      ABGR(255, 80, 215, 255)
#define COL_MODAL_TOP      ABGR(255, 8, 18, 40)
#define COL_MODAL_BOT      ABGR(255, 5, 11, 26)
#define COL_WARN           ABGR(255, 255, 170, 55)

typedef struct {
    uint32_t color;
    int16_t  x, y, z;
} UiVertex;

static unsigned int __attribute__((aligned(16))) g_gu_list[65536];
static void *g_fbp0 = (void *)0;
static void *g_fbp1 = (void *)FRAME_SIZE;
static void *g_draw_buf = (void *)0;

static void draw_rect_grad(int x, int y, int w, int h, uint32_t col_top, uint32_t col_bot) {
    UiVertex *v = (UiVertex *)sceGuGetMemory(4 * sizeof(UiVertex));
    if (!v) return;
    v[0].color = col_top; v[0].x = (int16_t)x;       v[0].y = (int16_t)y;       v[0].z = 0;
    v[1].color = col_top; v[1].x = (int16_t)(x + w); v[1].y = (int16_t)y;       v[1].z = 0;
    v[2].color = col_bot; v[2].x = (int16_t)x;       v[2].y = (int16_t)(y + h); v[2].z = 0;
    v[3].color = col_bot; v[3].x = (int16_t)(x + w); v[3].y = (int16_t)(y + h); v[3].z = 0;
    sceGuDrawArray(GU_TRIANGLE_STRIP, GU_COLOR_8888 | GU_VERTEX_16BIT | GU_TRANSFORM_2D, 4, NULL, v);
}

static void draw_rect(int x, int y, int w, int h, uint32_t col) {
    draw_rect_grad(x, y, w, h, col, col);
}

static uint32_t pulse_electric_color(uint32_t tick, int enabled) {
    if (!enabled) return COL_ELECTRIC;
    int phase = (int)(tick & 63);
    int tri = (phase < 32) ? phase : (63 - phase); /* 0..31 suave sin punto flotante */
    int r = (tri * 55) / 31;
    int g = 170 + (tri * 55) / 31;
    int b = 255;
    return ABGR(255, r, g, b);
}

static uint32_t tag_color(const char *tag, int valid) {
    if (!valid) return COL_WARN;
    if (strcmp(tag, "ISO") == 0) return ABGR(255, 65, 220, 255);
    if (strcmp(tag, "CSO") == 0) return ABGR(255, 110, 185, 255);
    if (strcmp(tag, "PS1") == 0) return ABGR(255, 165, 150, 255);
    if (strcmp(tag, "EMU") == 0) return ABGR(255, 90, 235, 185);
    return ABGR(255, 180, 200, 225);
}

int ui_init(void) {
    sceGuInit();
    sceGuStart(GU_DIRECT, g_gu_list);
    sceGuDrawBuffer(GU_PSM_8888, g_fbp0, BUF_WIDTH);
    sceGuDispBuffer(SCR_WIDTH, SCR_HEIGHT, g_fbp1, BUF_WIDTH);
    sceGuOffset(2048 - (SCR_WIDTH / 2), 2048 - (SCR_HEIGHT / 2));
    sceGuViewport(2048, 2048, SCR_WIDTH, SCR_HEIGHT);
    sceGuScissor(0, 0, SCR_WIDTH, SCR_HEIGHT);
    sceGuEnable(GU_SCISSOR_TEST);
    sceGuShadeModel(GU_SMOOTH);
    sceGuDisable(GU_TEXTURE_2D);
    sceGuDisable(GU_DEPTH_TEST);
    sceGuFinish();
    sceGuSync(0, 0);

    sceDisplayWaitVblankStart();
    sceGuDisplay(GU_TRUE);

    pspDebugScreenInitEx(sceGeEdramGetAddr(), PSP_DISPLAY_PIXEL_FORMAT_8888, 0);
    pspDebugScreenEnableBackColor(0);
    g_draw_buf = g_fbp0;
    return 0;
}

void ui_shutdown(void) {
    sceGuTerm();
}

void ui_render_frame(const NavState *nav, const LauncherConfig *cfg,
                     const GameLibrary *lib, uint32_t frame_tick) {
    uint32_t accent = pulse_electric_color(frame_tick, cfg->glow_enabled);

    sceGuStart(GU_DIRECT, g_gu_list);

    /* 1. Fondo PlayStation moderno: negro profundo -> azul noche -> negro */
    draw_rect_grad(0, 0, SCR_WIDTH, 136, COL_BG_TOP, COL_BG_MID);
    draw_rect_grad(0, 136, SCR_WIDTH, 136, COL_BG_MID, COL_BG_BOT);

    /* 2. Barra superior de estado (y = 0..24) */
    draw_rect_grad(0, 0, SCR_WIDTH, 23, COL_HEADER_TOP, COL_HEADER_BOT);
    draw_rect(0, 23, SCR_WIDTH, 1, COL_ELECTRIC_DIM);

    /* 3. Barra de 8 categorias alineada exactamente a la cuadricula de 7 px (cols 3,11,19,27,35,43,51,59) */
    for (int i = 0; i < MAX_CATEGORIES; i++) {
        int col = 3 + (i * 8);
        int tx = (col * 7) - 13; /* 3 chars = 21 px -> caja 48 px centrada */
        int tw = 48;
        if (i == nav->active_category) {
            draw_rect_grad(tx, 27, tw, 19, COL_SEL_TOP, COL_SEL_BOT);
            draw_rect(tx, 27, tw, 1, COL_GLOW_SOFT);
            draw_rect(tx, 45, tw, 2, accent);
        } else {
            draw_rect(tx, 28, tw, 17, COL_TAB_IDLE);
            draw_rect(tx, 45, tw, 1, COL_CARD_BORDER);
        }
    }

    /* 4. Banda de categoria activa + contador (y = 50..67, texto en row 7 = y 56..64) */
    draw_rect(12, 50, SCR_WIDTH - 24, 18, COL_SUBBAR_BG);
    draw_rect(12, 50, 4, 18, accent);
    draw_rect(12, 67, SCR_WIDTH - 24, 1, COL_CARD_BORDER);

    /* 5. Tarjetas de elementos: paso EXACTO de 32 px (= 4 filas de 8 px) para centrado perfecto */
    int cat = nav->active_category;
    int count = library_count(lib, (LauncherCategory)cat);
    int start = nav->scroll_offset[cat];
    int visible = 5;
    for (int row = 0; row < visible; row++) {
        int idx = start + row;
        if (idx >= count) break;
        int text_row = 10 + (row * 4);       /* rows: 10, 14, 18, 22, 26 -> y: 80,112,144,176,208 */
        int cy = (text_row * 8) - 8;         /* y: 72, 104, 136, 168, 200 (8 px margen arriba/abajo) */
        int ch = 24;
        int is_sel = (idx == nav->selected_item[cat]);

        if (is_sel) {
            draw_rect_grad(12, cy, SCR_WIDTH - 24, ch, COL_SEL_TOP, COL_SEL_BOT);
            draw_rect(12, cy, 4, ch, accent);
            draw_rect(12, cy, SCR_WIDTH - 24, 1, COL_GLOW_SOFT);
            draw_rect(12, cy + ch - 1, SCR_WIDTH - 24, 1, accent);
        } else {
            draw_rect_grad(12, cy, SCR_WIDTH - 24, ch, COL_CARD_TOP, COL_CARD_BOT);
            draw_rect(12, cy, SCR_WIDTH - 24, 1, COL_CARD_BORDER);
            if (!lib->items[cat][idx].valid) {
                draw_rect(12, cy, 4, ch, COL_WARN);
            }
        }
    }

    /* 6. Dock inferior (y = 236..272) */
    draw_rect_grad(0, 236, SCR_WIDTH, 36, COL_HEADER_BOT, COL_HEADER_TOP);
    draw_rect(0, 236, SCR_WIDTH, 1, COL_ELECTRIC_DIM);

    /* 7. Modal de acceso rapido (START) */
    if (nav->quick_menu_open) {
        draw_rect_grad(44, 62, 392, 148, COL_MODAL_TOP, COL_MODAL_BOT);
        draw_rect(44, 62, 392, 2, accent);
        draw_rect(44, 208, 392, 2, COL_ELECTRIC_DIM);
        draw_rect(44, 62, 2, 148, COL_ELECTRIC_DIM);
        draw_rect(434, 62, 2, 148, COL_ELECTRIC_DIM);
    }

    sceGuFinish();
    sceGuSync(0, 0);

    /* 8. Capa de texto alineada exactamente a la cuadricula de 7x8 px */
    pspDebugScreenSetOffset((int)(uintptr_t)g_draw_buf);

    int batt = scePowerGetBatteryLifePercent();
    pspDebugScreenSetXY(2, 1);
    pspDebugScreenSetTextColor(ABGR(255, 50, 205, 255));
    pspDebugScreenPrintf("PSP GO // PLAYSTATION");

    pspDebugScreenSetXY(41, 1);
    pspDebugScreenSetTextColor(ABGR(255, 180, 200, 230));
    pspDebugScreenPrintf("%s | BAT:%3d%% | %s",
                         cfg->storage_root,
                         (batt >= 0 && batt <= 100) ? batt : 100,
                         cfg->cpu_profile == 2 ? "333MHz" : (cfg->cpu_profile == 0 ? "222MHz" : "266MHz"));

    static const char *const k_short_tabs[MAX_CATEGORIES] = {
        "PSP", "PS1", "EMU", "APP", "MUS", "VID", "NET", "CFG"
    };
    for (int i = 0; i < MAX_CATEGORIES; i++) {
        int col = 3 + (i * 8);
        pspDebugScreenSetXY(col, 4);
        pspDebugScreenSetTextColor(i == nav->active_category ? ABGR(255, 240, 248, 255)
                                                             : ABGR(255, 140, 165, 200));
        pspDebugScreenPrintf("%s", k_short_tabs[i]);
    }

    /* Banda de titulo de categoria */
    pspDebugScreenSetXY(3, 7);
    pspDebugScreenSetTextColor(ABGR(255, 110, 225, 255));
    pspDebugScreenPrintf("%s", library_category_name((LauncherCategory)cat));

    pspDebugScreenSetXY(52, 7);
    pspDebugScreenSetTextColor(ABGR(255, 155, 180, 215));
    pspDebugScreenPrintf("%2d ELEMENTOS", count);

    if (nav->quick_menu_open) {
        pspDebugScreenSetXY(10, 10);
        pspDebugScreenSetTextColor(ABGR(255, 90, 225, 255));
        pspDebugScreenPrintf("ACCESO RAPIDO  |  PSP GO N1000");

        pspDebugScreenSetXY(10, 13);
        pspDebugScreenSetTextColor(ABGR(255, 230, 238, 250));
        pspDebugScreenPrintf("Almacenamiento : %s", cfg->storage_root);

        pspDebugScreenSetXY(10, 15);
        pspDebugScreenPrintf("Perfil CPU     : %s", config_cpu_profile_label(cfg->cpu_profile));

        pspDebugScreenSetXY(10, 17);
        pspDebugScreenPrintf("Efecto brillo  : %s", cfg->glow_enabled ? "ACTIVO" : "APAGADO");

        pspDebugScreenSetXY(10, 21);
        pspDebugScreenSetTextColor(ABGR(255, 110, 235, 180));
        pspDebugScreenPrintf("[X] Cambiar CPU     [O / START] Cerrar");
    } else if (count == 0) {
        pspDebugScreenSetXY(4, 14);
        pspDebugScreenSetTextColor(ABGR(255, 155, 175, 205));
        pspDebugScreenPrintf("Sin elementos en %s (%s).",
                             library_category_name((LauncherCategory)cat), cfg->storage_root);
    } else {
        for (int row = 0; row < visible; row++) {
            int idx = start + row;
            if (idx >= count) break;
            const LibraryEntry *it = &lib->items[cat][idx];
            int text_row = 10 + (row * 4);
            int is_sel = (idx == nav->selected_item[cat]);

            pspDebugScreenSetXY(3, text_row);
            pspDebugScreenSetTextColor(tag_color(it->tag, it->valid));
            pspDebugScreenPrintf("[%-3.3s]", it->tag);

            pspDebugScreenSetXY(10, text_row);
            pspDebugScreenSetTextColor(is_sel ? ABGR(255, 255, 255, 255) : ABGR(255, 205, 218, 238));
            pspDebugScreenPrintf("%-44.44s", it->title);

            if (it->size_mb > 0) {
                pspDebugScreenSetXY(56, text_row);
                pspDebugScreenSetTextColor(is_sel ? ABGR(255, 120, 225, 255) : ABGR(255, 130, 155, 190));
                pspDebugScreenPrintf("%4lu MB", (unsigned long)it->size_mb);
            }
        }
    }

    pspDebugScreenSetXY(2, 30);
    pspDebugScreenSetTextColor(ABGR(255, 110, 215, 255));
    pspDebugScreenPrintf("%-64.64s", nav->status_line);

    pspDebugScreenSetXY(2, 32);
    pspDebugScreenSetTextColor(ABGR(255, 145, 170, 205));
    pspDebugScreenPrintf("D-PAD:Navegar   X:Sel   O:Atras   START:Rapido   HOME:Salir");

    sceDisplayWaitVblankStart();
    g_draw_buf = sceGuSwapBuffers();
}
