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

#define COL_BG_TOP        ABGR(255, 5, 9, 18)
#define COL_BG_BOT        ABGR(255, 10, 22, 46)
#define COL_HEADER_BG     ABGR(255, 8, 14, 28)
#define COL_CARD_BG       ABGR(255, 14, 24, 46)
#define COL_CARD_SEL      ABGR(255, 12, 48, 92)
#define COL_ELECTRIC      ABGR(255, 0, 174, 255)
#define COL_ELECTRIC_DIM  ABGR(255, 0, 96, 168)
#define COL_GLOW_SOFT     ABGR(255, 40, 200, 255)
#define COL_MODAL_BG      ABGR(255, 8, 16, 34)
#define COL_WARN          ABGR(255, 255, 165, 60)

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
    int r = (tri * 45) / 31;
    int g = 165 + (tri * 55) / 31;
    int b = 255;
    return ABGR(255, r, g, b);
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

    /* 1. Fondo minimalista negro a azul profundo */
    draw_rect_grad(0, 0, SCR_WIDTH, SCR_HEIGHT, COL_BG_TOP, COL_BG_BOT);

    /* 2. Cabecera y barra de 8 categorias */
    draw_rect(0, 0, SCR_WIDTH, 54, COL_HEADER_BG);
    draw_rect(0, 54, SCR_WIDTH, 2, COL_ELECTRIC_DIM);

    const int tab_w = SCR_WIDTH / MAX_CATEGORIES;
    for (int i = 0; i < MAX_CATEGORIES; i++) {
        int tx = i * tab_w;
        if (i == nav->active_category) {
            draw_rect(tx + 2, 26, tab_w - 4, 24, COL_CARD_SEL);
            draw_rect(tx + 2, 50, tab_w - 4, 3, accent);
        } else {
            draw_rect(tx + 4, 29, tab_w - 8, 20, COL_CARD_BG);
        }
    }

    /* 3. Lista de tarjetas de la categoria activa (5 filas visibles) */
    int cat = nav->active_category;
    int count = library_count(lib, (LauncherCategory)cat);
    int start = nav->scroll_offset[cat];
    int visible = 5;
    for (int row = 0; row < visible; row++) {
        int idx = start + row;
        if (idx >= count) break;
        int ry = 68 + (row * 34);
        int is_sel = (idx == nav->selected_item[cat]);
        draw_rect(14, ry, SCR_WIDTH - 28, 28, is_sel ? COL_CARD_SEL : COL_CARD_BG);
        if (is_sel) {
            draw_rect(14, ry, 4, 28, accent);
            draw_rect(14, ry + 27, SCR_WIDTH - 28, 1, COL_GLOW_SOFT);
        } else if (!lib->items[cat][idx].valid) {
            draw_rect(14, ry, 4, 28, COL_WARN);
        }
    }

    /* 4. Barra inferior de estado y controles */
    draw_rect(0, 240, SCR_WIDTH, 32, COL_HEADER_BG);
    draw_rect(0, 239, SCR_WIDTH, 1, COL_ELECTRIC_DIM);

    /* 5. Superposicion de acceso rapido (START) */
    if (nav->quick_menu_open) {
        draw_rect(64, 64, 352, 144, COL_MODAL_BG);
        draw_rect(64, 64, 352, 3, accent);
        draw_rect(64, 205, 352, 3, COL_ELECTRIC_DIM);
    }

    sceGuFinish();
    sceGuSync(0, 0);

    /* 6. Capa de texto nitido sobre el mismo buffer VRAM */
    pspDebugScreenSetOffset((int)(uintptr_t)g_draw_buf);

    int batt = scePowerGetBatteryLifePercent();
    pspDebugScreenSetXY(2, 1);
    pspDebugScreenSetTextColor(ABGR(255, 0, 190, 255));
    pspDebugScreenPrintf("PSP GO MODERN LAUNCHER");

    pspDebugScreenSetXY(39, 1);
    pspDebugScreenSetTextColor(ABGR(255, 175, 195, 225));
    pspDebugScreenPrintf("%s | BAT:%d%% | %s",
                         cfg->storage_root,
                         (batt >= 0 && batt <= 100) ? batt : 100,
                         cfg->cpu_profile == 2 ? "333MHz" : (cfg->cpu_profile == 0 ? "222MHz" : "266MHz"));

    static const char *const k_short_tabs[MAX_CATEGORIES] = {
        "PSP", "PS1", "EMU", "APP", "MUS", "VID", "NET", "CFG"
    };
    for (int i = 0; i < MAX_CATEGORIES; i++) {
        int col = 2 + (i * 8);
        pspDebugScreenSetXY(col, 4);
        pspDebugScreenSetTextColor(i == nav->active_category ? ABGR(255, 120, 230, 255)
                                                             : ABGR(255, 150, 170, 200));
        pspDebugScreenPrintf("%s", k_short_tabs[i]);
    }

    if (nav->quick_menu_open) {
        pspDebugScreenSetXY(11, 10);
        pspDebugScreenSetTextColor(ABGR(255, 90, 220, 255));
        pspDebugScreenPrintf("ACCESO RAPIDO (PSP GO N1000)");

        pspDebugScreenSetXY(11, 13);
        pspDebugScreenSetTextColor(ABGR(255, 230, 238, 250));
        pspDebugScreenPrintf("Almacenamiento: %s", cfg->storage_root);

        pspDebugScreenSetXY(11, 15);
        pspDebugScreenPrintf("Perfil CPU: %s", config_cpu_profile_label(cfg->cpu_profile));

        pspDebugScreenSetXY(11, 18);
        pspDebugScreenSetTextColor(ABGR(255, 120, 230, 175));
        pspDebugScreenPrintf("[X] Cambiar perfil CPU   [O/START] Cerrar");
    } else if (count == 0) {
        pspDebugScreenSetXY(4, 12);
        pspDebugScreenSetTextColor(ABGR(255, 155, 175, 205));
        pspDebugScreenPrintf("Sin elementos detectados en %s (%s).",
                             library_category_name((LauncherCategory)cat), cfg->storage_root);
    } else {
        for (int row = 0; row < visible; row++) {
            int idx = start + row;
            if (idx >= count) break;
            const LibraryEntry *it = &lib->items[cat][idx];
            int text_row = 10 + (row * 4);
            int is_sel = (idx == nav->selected_item[cat]);

            pspDebugScreenSetXY(4, text_row);
            pspDebugScreenSetTextColor(is_sel ? ABGR(255, 130, 230, 255) : ABGR(255, 225, 232, 245));
            pspDebugScreenPrintf("[%s] %.42s", it->tag, it->title);

            if (it->size_mb > 0) {
                pspDebugScreenSetXY(56, text_row);
                pspDebugScreenSetTextColor(ABGR(255, 140, 165, 200));
                pspDebugScreenPrintf("%4lu MB", (unsigned long)it->size_mb);
            }
        }
    }

    pspDebugScreenSetXY(2, 31);
    pspDebugScreenSetTextColor(ABGR(255, 120, 210, 255));
    pspDebugScreenPrintf("%.64s", nav->status_line);

    pspDebugScreenSetXY(2, 33);
    pspDebugScreenSetTextColor(ABGR(255, 145, 165, 195));
    pspDebugScreenPrintf("D-PAD:Mover  X:Sel  O:Atras  START:Rapido  HOME:Salir");

    sceDisplayWaitVblankStart();
    g_draw_buf = sceGuSwapBuffers();
}
