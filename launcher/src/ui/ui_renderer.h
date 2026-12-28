#ifndef LAUNCHER_UI_RENDERER_H
#define LAUNCHER_UI_RENDERER_H

#include <stdint.h>
#include "../config/config.h"
#include "../library/library.h"
#include "../nav/navigation.h"

int  ui_init(void);
void ui_shutdown(void);
void ui_invalidate_cache(void);
void ui_render_frame(const NavState *nav, const LauncherConfig *cfg,
                     const GameLibrary *lib, uint32_t frame_tick);

#endif /* LAUNCHER_UI_RENDERER_H */
