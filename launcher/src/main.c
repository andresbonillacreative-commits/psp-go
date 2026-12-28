#include <pspkernel.h>
#include <pspctrl.h>
#include <stdint.h>
#include <stdio.h>

#include "config/config.h"
#include "fs/fs_scanner.h"
#include "launch/game_launcher.h"
#include "library/library.h"
#include "nav/navigation.h"
#include "ui/ui_renderer.h"

PSP_MODULE_INFO("PSPGoModernLauncher", 0, 2, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);
PSP_HEAP_SIZE_KB(-1024);

static volatile int g_running = 1;
static GameLibrary  g_library; /* Estático para evitar overflow de pila y mantener RAM controlada */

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

static void setup_callbacks(void) {
    int thid = sceKernelCreateThread("update_thread", callback_thread, 0x11, 0xFA0, 0, NULL);
    if (thid >= 0) {
        sceKernelStartThread(thid, 0, NULL);
    }
}

int main(int argc, char *argv[]) {
    (void)argc;
    (void)argv;

    LauncherConfig cfg;
    NavState nav;
    uint32_t frame_tick = 0;

    setup_callbacks();
    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_DIGITAL);

    config_load(&cfg);
    fs_detect_storage_root(cfg.storage_root, (int)sizeof(cfg.storage_root));
    config_apply_cpu_profile(cfg.cpu_profile);

    fs_scan_all_categories(cfg.storage_root, &g_library);
    nav_init(&nav, cfg.last_category);

    ui_init();

    while (g_running) {
        NavAction action = nav_poll_and_update(&nav, &cfg, &g_library);
        if (action == NAV_ACTION_SAVE_CONFIG) {
            config_save(&cfg);
        } else if (action == NAV_ACTION_RESCAN) {
            ui_invalidate_cache();
            fs_scan_all_categories(cfg.storage_root, &g_library);
            snprintf(nav.status_line, sizeof(nav.status_line),
                     "Biblioteca actualizada (%d PSP, %d PS1, %d EMU)",
                     library_count(&g_library, CAT_PSP_GAMES),
                     library_count(&g_library, CAT_PS1),
                     library_count(&g_library, CAT_EMULATORS));
        } else if (action == NAV_ACTION_LAUNCH) {
            int cat = nav.active_category;
            int sel = nav.selected_item[cat];
            if (sel >= 0 && sel < library_count(&g_library, (LauncherCategory)cat)) {
                config_save(&cfg);
                ui_shutdown();
                int rc = game_launcher_exec(&g_library.items[cat][sel], (LauncherCategory)cat);
                /* Solo regresa aqui si el lanzamiento fallo */
                ui_init();
                snprintf(nav.status_line, sizeof(nav.status_line),
                         "Error al iniciar (0x%08X). Verifica que ARK-5 este activo.", (unsigned int)rc);
            }
        }

        ui_render_frame(&nav, &cfg, &g_library, frame_tick++);
    }

    config_save(&cfg);
    ui_shutdown();
    sceKernelExitGame();
    return 0;
}
