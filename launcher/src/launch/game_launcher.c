#include "game_launcher.h"
#include <pspkernel.h>
#include <psploadexec_kernel.h>
#include <string.h>

/* Importados desde SystemCtrlForUser (ARK-5 / PRO / ME) via sctrl_stubs.S */
extern void sctrlSESetUmdFile(const char *file);
extern void sctrlSESetBootConfFileIndex(int index);
extern int  sctrlKernelLoadExecVSHWithApitype(int apitype, const char *file, struct SceKernelLoadExecVSHParam *param);

#define BOOT_INFERNO            5
#define APITYPE_MS_GAME         0x141
#define APITYPE_EF_GAME         0x152
#define APITYPE_MS_POPS         0x144
#define APITYPE_EF_POPS         0x155
#define APITYPE_MS_EMU          0x123
#define APITYPE_EF_EMU          0x125

static int is_ef0_path(const char *path) {
    return (path && strncmp(path, "ef0:", 4) == 0);
}

int game_launcher_exec(const LibraryEntry *entry, LauncherCategory cat) {
    if (!entry || !entry->valid || entry->path[0] == '\0') {
        return -1;
    }

    struct SceKernelLoadExecVSHParam param;
    memset(&param, 0, sizeof(param));
    param.size = sizeof(param);

    int on_ef0 = is_ef0_path(entry->path);

    if (cat == CAT_PSP_GAMES) {
        static const char disc_eboot[] = "disc0:/PSP_GAME/SYSDIR/EBOOT.BIN";
        sctrlSESetUmdFile(entry->path);
        sctrlSESetBootConfFileIndex(BOOT_INFERNO);
        param.argp = (void *)disc_eboot;
        param.args = (SceSize)(strlen(disc_eboot) + 1);
        param.key = "umdemu";
        return sctrlKernelLoadExecVSHWithApitype(on_ef0 ? APITYPE_EF_EMU : APITYPE_MS_EMU, disc_eboot, &param);
    }

    if (cat == CAT_PS1) {
        param.argp = (void *)entry->path;
        param.args = (SceSize)(strlen(entry->path) + 1);
        param.key = "pops";
        return sctrlKernelLoadExecVSHWithApitype(on_ef0 ? APITYPE_EF_POPS : APITYPE_MS_POPS, entry->path, &param);
    }

    if (cat == CAT_EMULATORS || cat == CAT_APPS) {
        param.argp = (void *)entry->path;
        param.args = (SceSize)(strlen(entry->path) + 1);
        param.key = "game";
        return sctrlKernelLoadExecVSHWithApitype(on_ef0 ? APITYPE_EF_GAME : APITYPE_MS_GAME, entry->path, &param);
    }

    return -1;
}
