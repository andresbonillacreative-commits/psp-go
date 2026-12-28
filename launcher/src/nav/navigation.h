#ifndef LAUNCHER_NAVIGATION_H
#define LAUNCHER_NAVIGATION_H

#include <stdint.h>
#include "../config/config.h"
#include "../library/library.h"

typedef enum {
    NAV_ACTION_NONE = 0,
    NAV_ACTION_REDRAW,
    NAV_ACTION_RESCAN,
    NAV_ACTION_SAVE_CONFIG,
    NAV_ACTION_LAUNCH,
    NAV_ACTION_NET_REFRESH,
    NAV_ACTION_NET_CONNECT,
    NAV_ACTION_NET_DISCONNECT,
    NAV_ACTION_SHOW_SYSINFO,
    NAV_ACTION_RESET_CONFIG
} NavAction;

typedef struct {
    int      active_category;
    int      selected_item[MAX_CATEGORIES];
    int      scroll_offset[MAX_CATEGORIES];
    int      quick_menu_open;
    uint32_t prev_buttons;
    char     status_line[128];
} NavState;

void      nav_init(NavState *nav, int initial_category);
NavAction nav_poll_and_update(NavState *nav, LauncherConfig *cfg, const GameLibrary *lib);

#endif /* LAUNCHER_NAVIGATION_H */
