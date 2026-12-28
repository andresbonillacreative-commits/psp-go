#ifndef LAUNCHER_COVER_LOADER_H
#define LAUNCHER_COVER_LOADER_H

#include <stdint.h>

typedef struct {
    uint32_t *pixels;  /* RGBA8888 (ABGR en memoria PSP), alineado a 16 bytes */
    int       width;
    int       height;
    int       tex_w;   /* Potencia de 2 para sceGuTexImage */
    int       tex_h;
} GuTexture;

/* Extrae el titulo oficial TITLE desde PARAM.SFO en .iso, .cso o EBOOT.PBP */
int cover_read_sfo_title(const char *file_path, char *out_title, int max_len);

/* Carga ICON0.PNG (portada) o PIC1.PNG (fondo) desde .iso, .cso o EBOOT.PBP */
int cover_load_texture(const char *file_path, int want_pic1, GuTexture *out_tex);

void cover_free_texture(GuTexture *tex);

#endif /* LAUNCHER_COVER_LOADER_H */
