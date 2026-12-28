#ifndef LAUNCHER_GAME_LAUNCHER_H
#define LAUNCHER_GAME_LAUNCHER_H

#include "../library/library.h"

/* Lanza una entrada valida (.iso, .cso, PS1 EBOOT.PBP o homebrew EBOOT.PBP) bajo ARK-5/PRO */
int game_launcher_exec(const LibraryEntry *entry, LauncherCategory cat);

#endif /* LAUNCHER_GAME_LAUNCHER_H */
