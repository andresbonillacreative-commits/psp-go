#include <pspkernel.h>
#include <pspdebug.h>
#include <pspdisplay.h>
#include <pspctrl.h>
#include <stdint.h>
#include <stdio.h>

PSP_MODULE_INFO("PSPGoModernLauncher", 0, 0, 2);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);
PSP_HEAP_SIZE_KB(-1024);

#define RGB(r, g, b) ((uint32_t)(r) | ((uint32_t)(g) << 8) | ((uint32_t)(b) << 16) | 0xFF000000U)

#define COLOR_BG          RGB(6, 10, 20)
#define COLOR_ACCENT      RGB(0, 174, 255)
#define COLOR_GLOW        RGB(110, 220, 255)
#define COLOR_TEXT        RGB(230, 238, 250)
#define COLOR_MUTED       RGB(125, 145, 175)
#define COLOR_STATUS_OK   RGB(90, 230, 170)

static volatile int g_running = 1;

static int exit_callback(int arg1, int arg2, void *common) {
    (void)arg1;
    (void)arg2;
    (void)common;
    g_running = 0;
    return 0;
}

static int callback_thread(SceSize args, void *argp) {
    (void)args;
    (void)argp;
    int cbid = sceKernelCreateCallback("Exit Callback", exit_callback, NULL);
    if (cbid >= 0) {
        sceKernelRegisterExitCallback(cbid);
    }
    sceKernelSleepThreadCB();
    return 0;
}

static int setup_callbacks(void) {
    int thid = sceKernelCreateThread("update_thread", callback_thread, 0x11, 0xFA0, 0, NULL);
    if (thid >= 0) {
        sceKernelStartThread(thid, 0, NULL);
    }
    return thid;
}

static const char *const k_menu_items[] = {
    "JUEGOS PSP (ef0:/ISO)",
    "PLAYSTATION 1",
    "EMULADORES",
    "APLICACIONES",
    "MULTIMEDIA",
    "AJUSTES Y DIAGNOSTICO"
};

static void render_screen(int selected, const char *status_msg) {
    const int item_count = (int)(sizeof(k_menu_items) / sizeof(k_menu_items[0]));

    pspDebugScreenSetBackColor(COLOR_BG);
    pspDebugScreenClear();

    pspDebugScreenSetXY(2, 1);
    pspDebugScreenSetTextColor(COLOR_ACCENT);
    pspDebugScreenPrintf("PSP GO N1000  |  MODERN LAUNCHER");

    pspDebugScreenSetXY(2, 3);
    pspDebugScreenSetTextColor(COLOR_MUTED);
    pspDebugScreenPrintf("MVP v0.2 - 480x272 - Modo seguro (solo lectura)");
    pspDebugScreenSetXY(2, 4);
    pspDebugScreenPrintf("============================================================");

    for (int i = 0; i < item_count; i++) {
        pspDebugScreenSetXY(4, 7 + (i * 2));
        if (i == selected) {
            pspDebugScreenSetTextColor(COLOR_GLOW);
            pspDebugScreenPrintf(">>  %s", k_menu_items[i]);
        } else {
            pspDebugScreenSetTextColor(COLOR_TEXT);
            pspDebugScreenPrintf("    %s", k_menu_items[i]);
        }
    }

    if (status_msg && status_msg[0] != '\0') {
        pspDebugScreenSetXY(2, 22);
        pspDebugScreenSetTextColor(COLOR_STATUS_OK);
        pspDebugScreenPrintf("[OK] %s", status_msg);
    }

    pspDebugScreenSetXY(2, 30);
    pspDebugScreenSetTextColor(COLOR_MUTED);
    pspDebugScreenPrintf("D-PAD: Navegar   X: Seleccionar   O: Limpiar   HOME: Salir");
}

int main(int argc, char *argv[]) {
    (void)argc;
    (void)argv;

    const int item_count = (int)(sizeof(k_menu_items) / sizeof(k_menu_items[0]));
    int selected = 0;
    int needs_redraw = 1;
    uint32_t prev_buttons = 0;
    char status_msg[96] = "Listo. Esperando seleccion.";
    SceCtrlData pad;

    setup_callbacks();
    pspDebugScreenInit();
    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_DIGITAL);

    while (g_running) {
        if (needs_redraw) {
            sceDisplayWaitVblankStart();
            render_screen(selected, status_msg);
            needs_redraw = 0;
        } else {
            sceDisplayWaitVblankStart();
        }

        sceCtrlReadBufferPositive(&pad, 1);
        uint32_t pressed = pad.Buttons & ~prev_buttons;
        prev_buttons = pad.Buttons;

        if (pressed & PSP_CTRL_UP) {
            selected = (selected + item_count - 1) % item_count;
            needs_redraw = 1;
        } else if (pressed & PSP_CTRL_DOWN) {
            selected = (selected + 1) % item_count;
            needs_redraw = 1;
        } else if (pressed & PSP_CTRL_CROSS) {
            snprintf(status_msg, sizeof(status_msg), "Modulo seleccionado: %s", k_menu_items[selected]);
            needs_redraw = 1;
        } else if (pressed & PSP_CTRL_CIRCLE) {
            status_msg[0] = '\0';
            needs_redraw = 1;
        }
    }

    sceKernelExitGame();
    return 0;
}
