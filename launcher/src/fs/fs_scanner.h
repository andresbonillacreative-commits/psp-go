#ifndef LAUNCHER_FS_SCANNER_H
#define LAUNCHER_FS_SCANNER_H

#include "../library/library.h"

/* Detecta si ef0: (PSP Go interno) esta disponible; si no, usa ms0: */
void fs_detect_storage_root(char *out_root, int max_len);

/* Escanea todas las categorias en modo estrictamente de solo lectura */
int  fs_scan_all_categories(const char *storage_root, GameLibrary *lib);

/* Valida rapidamente cabecera ISO9660 PSP GAME o CISO (solo lectura) */
int  fs_validate_psp_image(const char *full_path, char *out_tag, int tag_len);

#endif /* LAUNCHER_FS_SCANNER_H */
