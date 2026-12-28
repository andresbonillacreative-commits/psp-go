#ifndef LAUNCHER_FS_SCANNER_H
#define LAUNCHER_FS_SCANNER_H

#include "../config/config.h"
#include "../library/library.h"
#include "../net/net_info.h"

/* Detecta si ef0: (PSP Go interno) esta disponible; si no, usa ms0: */
void fs_detect_storage_root(char *out_root, int max_len);

/* Escanea todas las categorias en modo estrictamente de solo lectura */
int  fs_scan_all_categories(const char *storage_root, GameLibrary *lib);

/* Actualiza etiquetas con valores en vivo para Internet y Configuracion */
void fs_refresh_dynamic_menus(const LauncherConfig *cfg, const NetStatus *net, GameLibrary *lib);

/* Valida rapidamente cabecera ISO9660 PSP GAME o CISO (solo lectura) */
int  fs_validate_psp_image(const char *full_path, char *out_tag, int tag_len);

#endif /* LAUNCHER_FS_SCANNER_H */
