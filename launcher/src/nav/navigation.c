#include "navigation.h"
#include <pspctrl.h>
#include <stdio.h>
#include <string.h>

#define VISIBLE_ROWS 5

void nav_init(NavState *nav, int initial_category) {
    if (!nav) return;
    memset(nav, 0, sizeof(*nav));
    if (initial_category >= 0 && initial_category < MAX_CATEGORIES) {
        nav->active_category = initial_category;
    }
    snprintf(nav->status_line, sizeof(nav->status_line),
             "Listo. D-PAD navega | X selecciona | O vuelve | START acceso rapido");
}

NavAction nav_poll_and_update(NavState *nav, LauncherConfig *cfg, const GameLibrary *lib) {
    SceCtrlData pad;
    sceCtrlReadBufferPositive(&pad, 1);
    uint32_t pressed = pad.Buttons & ~nav->prev_buttons;
    nav->prev_buttons = pad.Buttons;

    if (pressed == 0) {
        return NAV_ACTION_NONE;
    }

    if (pressed & PSP_CTRL_START) {
        nav->quick_menu_open = !nav->quick_menu_open;
        snprintf(nav->status_line, sizeof(nav->status_line),
                 nav->quick_menu_open ? "Acceso rapido abierto (O o START para cerrar)"
                                      : "Acceso rapido cerrado");
        return NAV_ACTION_REDRAW;
    }

    if (pressed & PSP_CTRL_CIRCLE) {
        if (nav->quick_menu_open) {
            nav->quick_menu_open = 0;
            snprintf(nav->status_line, sizeof(nav->status_line), "Volviendo a biblioteca");
            return NAV_ACTION_REDRAW;
        }
        snprintf(nav->status_line, sizeof(nav->status_line), "Categoria: %s",
                 library_category_name((LauncherCategory)nav->active_category));
        return NAV_ACTION_REDRAW;
    }

    if (nav->quick_menu_open) {
        if (pressed & PSP_CTRL_CROSS) {
            cfg->cpu_profile = (cfg->cpu_profile + 1) % 3;
            config_apply_cpu_profile(cfg->cpu_profile);
            snprintf(nav->status_line, sizeof(nav->status_line),
                     "CPU ajustado: %s", config_cpu_profile_label(cfg->cpu_profile));
            return NAV_ACTION_SAVE_CONFIG;
        }
        return NAV_ACTION_NONE;
    }

    if (pressed & PSP_CTRL_LEFT) {
        nav->active_category = (nav->active_category + MAX_CATEGORIES - 1) % MAX_CATEGORIES;
        cfg->last_category = nav->active_category;
        snprintf(nav->status_line, sizeof(nav->status_line),
                 "%s (%d elementos)",
                 library_category_name((LauncherCategory)nav->active_category),
                 library_count(lib, (LauncherCategory)nav->active_category));
        return NAV_ACTION_SAVE_CONFIG;
    }

    if (pressed & PSP_CTRL_RIGHT) {
        nav->active_category = (nav->active_category + 1) % MAX_CATEGORIES;
        cfg->last_category = nav->active_category;
        snprintf(nav->status_line, sizeof(nav->status_line),
                 "%s (%d elementos)",
                 library_category_name((LauncherCategory)nav->active_category),
                 library_count(lib, (LauncherCategory)nav->active_category));
        return NAV_ACTION_SAVE_CONFIG;
    }

    int cat = nav->active_category;
    int count = library_count(lib, (LauncherCategory)cat);

    if (count > 0 && (pressed & PSP_CTRL_UP)) {
        int sel = (nav->selected_item[cat] + count - 1) % count;
        nav->selected_item[cat] = sel;
        if (sel < nav->scroll_offset[cat]) {
            nav->scroll_offset[cat] = sel;
        } else if (sel >= nav->scroll_offset[cat] + VISIBLE_ROWS) {
            nav->scroll_offset[cat] = sel - VISIBLE_ROWS + 1;
        }
        return NAV_ACTION_REDRAW;
    }

    if (count > 0 && (pressed & PSP_CTRL_DOWN)) {
        int sel = (nav->selected_item[cat] + 1) % count;
        nav->selected_item[cat] = sel;
        if (sel < nav->scroll_offset[cat]) {
            nav->scroll_offset[cat] = sel;
        } else if (sel >= nav->scroll_offset[cat] + VISIBLE_ROWS) {
            nav->scroll_offset[cat] = sel - VISIBLE_ROWS + 1;
        }
        return NAV_ACTION_REDRAW;
    }

    if (count > 0 && (pressed & PSP_CTRL_CROSS)) {
        int sel = nav->selected_item[cat];
        if (cat == CAT_INTERNET) {
            if (sel == 0 || sel == 1) {
                return NAV_ACTION_NET_REFRESH;
            } else if (sel == 2) {
                return NAV_ACTION_NET_CONNECT;
            } else if (sel == 3) {
                return NAV_ACTION_NET_DISCONNECT;
            }
            return NAV_ACTION_REDRAW;
        }
        if (cat == CAT_SETTINGS) {
            if (sel == 0) {
                cfg->cpu_profile = (cfg->cpu_profile + 1) % 3;
                config_apply_cpu_profile(cfg->cpu_profile);
                snprintf(nav->status_line, sizeof(nav->status_line),
                         "Perfil CPU aplicado: %s", config_cpu_profile_label(cfg->cpu_profile));
                return NAV_ACTION_SAVE_CONFIG;
            } else if (sel == 1) {
                cfg->glow_enabled = !cfg->glow_enabled;
                snprintf(nav->status_line, sizeof(nav->status_line),
                         "Ondas y brillo: %s", cfg->glow_enabled ? "ACTIVADO" : "APAGADO");
                return NAV_ACTION_SAVE_CONFIG;
            } else if (sel == 2) {
                cfg->show_extensions = !cfg->show_extensions;
                snprintf(nav->status_line, sizeof(nav->status_line),
                         "Mostrar extensiones: %s", cfg->show_extensions ? "SI" : "NO");
                return NAV_ACTION_SAVE_CONFIG;
            } else if (sel == 3) {
                snprintf(nav->status_line, sizeof(nav->status_line),
                         "Reescaneando biblioteca en %s...", cfg->storage_root);
                return NAV_ACTION_RESCAN;
            } else if (sel == 4) {
                return NAV_ACTION_SHOW_SYSINFO;
            } else if (sel == 5) {
                return NAV_ACTION_RESET_CONFIG;
            }
        } else {
            const LibraryEntry *item = &lib->items[cat][sel];
            if (!item->valid) {
                snprintf(nav->status_line, sizeof(nav->status_line),
                         "[AVISO] %s no es imagen PSP valida (%s)", item->title, item->tag);
                return NAV_ACTION_REDRAW;
            }
            if (cat == CAT_PSP_GAMES || cat == CAT_PS1 || cat == CAT_EMULATORS || cat == CAT_APPS) {
                snprintf(nav->status_line, sizeof(nav->status_line),
                         "Iniciando %s...", item->title);
                return NAV_ACTION_LAUNCH;
            }
            snprintf(nav->status_line, sizeof(nav->status_line),
                     "Seleccionado [%s]: %s (%lu MB)", item->tag, item->title, (unsigned long)item->size_mb);
            return NAV_ACTION_REDRAW;
        }
    }

    return NAV_ACTION_NONE;
}
