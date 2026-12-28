#include "fs_scanner.h"
#include "../media/cover_loader.h"
#include <pspiofilemgr.h>
#include <ctype.h>
#include <stdio.h>
#include <string.h>

static int ends_with_ci(const char *str, const char *suffix) {
    size_t slen = strlen(str);
    size_t suflen = strlen(suffix);
    if (slen < suflen) return 0;
    const char *p = str + (slen - suflen);
    for (size_t i = 0; i < suflen; i++) {
        if (tolower((unsigned char)p[i]) != tolower((unsigned char)suffix[i])) {
            return 0;
        }
    }
    return 1;
}

static int contains_ci(const char *haystack, const char *needle) {
    size_t nlen = strlen(needle);
    if (nlen == 0) return 1;
    for (; *haystack; haystack++) {
        size_t i = 0;
        while (i < nlen && haystack[i] &&
               tolower((unsigned char)haystack[i]) == tolower((unsigned char)needle[i])) {
            i++;
        }
        if (i == nlen) return 1;
    }
    return 0;
}

static void strip_extension(const char *filename, char *out, size_t max_len) {
    strncpy(out, filename, max_len - 1);
    out[max_len - 1] = '\0';
    char *dot = strrchr(out, '.');
    if (dot && dot != out) {
        *dot = '\0';
    }
}

void fs_detect_storage_root(char *out_root, int max_len) {
    SceUID dir = sceIoDopen("ef0:/PSP");
    if (dir >= 0) {
        sceIoDclose(dir);
        strncpy(out_root, "ef0:", (size_t)max_len - 1);
        out_root[max_len - 1] = '\0';
        return;
    }
    strncpy(out_root, "ms0:", (size_t)max_len - 1);
    out_root[max_len - 1] = '\0';
}

int fs_validate_psp_image(const char *full_path, char *out_tag, int tag_len) {
    SceUID fd = sceIoOpen(full_path, PSP_O_RDONLY, 0);
    if (fd < 0) {
        snprintf(out_tag, (size_t)tag_len, "ERR");
        return 0;
    }

    unsigned char hdr[64];
    int rd = sceIoRead(fd, hdr, sizeof(hdr));
    if (rd >= 24 && memcmp(hdr, "CISO", 4) == 0) {
        sceIoClose(fd);
        snprintf(out_tag, (size_t)tag_len, "CSO");
        return 1;
    }

    if (sceIoLseek(fd, 32768, PSP_SEEK_SET) == 32768) {
        unsigned char pvd[80];
        if (sceIoRead(fd, pvd, sizeof(pvd)) >= 40 && memcmp(pvd + 1, "CD001", 5) == 0) {
            sceIoClose(fd);
            if (memcmp(pvd + 8, "PSP GAME", 8) == 0) {
                snprintf(out_tag, (size_t)tag_len, "ISO");
                return 1;
            }
            snprintf(out_tag, (size_t)tag_len, "NO-PSP");
            return 0;
        }
    }

    sceIoClose(fd);
    snprintf(out_tag, (size_t)tag_len, "INV");
    return 0;
}

static void scan_iso_dir(const char *storage_root, GameLibrary *lib) {
    char dir_path[128];
    snprintf(dir_path, sizeof(dir_path), "%s/ISO", storage_root);

    SceUID dfd = sceIoDopen(dir_path);
    if (dfd < 0) return;

    SceIoDirent dent;
    memset(&dent, 0, sizeof(dent));
    while (sceIoDread(dfd, &dent) > 0) {
        if (dent.d_name[0] == '.') {
            memset(&dent, 0, sizeof(dent));
            continue;
        }
        if (FIO_SO_ISREG(dent.d_stat.st_attr) &&
            (ends_with_ci(dent.d_name, ".iso") || ends_with_ci(dent.d_name, ".cso"))) {
            LibraryEntry entry;
            memset(&entry, 0, sizeof(entry));
            strip_extension(dent.d_name, entry.title, sizeof(entry.title));
            snprintf(entry.path, sizeof(entry.path), "%s/%s", dir_path, dent.d_name);
            entry.size_mb = (uint32_t)(dent.d_stat.st_size / (1024 * 1024));
            entry.valid = fs_validate_psp_image(entry.path, entry.tag, sizeof(entry.tag));
            if (entry.valid) {
                char sfo_title[MAX_TITLE_LEN];
                if (cover_read_sfo_title(entry.path, sfo_title, sizeof(sfo_title)) == 0 && sfo_title[0] != '\0') {
                    strncpy(entry.title, sfo_title, sizeof(entry.title) - 1);
                    entry.title[sizeof(entry.title) - 1] = '\0';
                }
            }
            library_add_entry(lib, CAT_PSP_GAMES, &entry);
        }
        memset(&dent, 0, sizeof(dent));
    }
    sceIoDclose(dfd);
}

static void scan_psp_game_dir(const char *storage_root, GameLibrary *lib) {
    char dir_path[128];
    snprintf(dir_path, sizeof(dir_path), "%s/PSP/GAME", storage_root);

    SceUID dfd = sceIoDopen(dir_path);
    if (dfd < 0) return;

    SceIoDirent dent;
    memset(&dent, 0, sizeof(dent));
    while (sceIoDread(dfd, &dent) > 0) {
        if (dent.d_name[0] == '.') {
            memset(&dent, 0, sizeof(dent));
            continue;
        }
        if (FIO_SO_ISDIR(dent.d_stat.st_attr)) {
            if (contains_ci(dent.d_name, "PSPGoModernLauncher")) {
                memset(&dent, 0, sizeof(dent));
                continue;
            }
            char eboot_path[256];
            snprintf(eboot_path, sizeof(eboot_path), "%s/%s/EBOOT.PBP", dir_path, dent.d_name);
            SceIoStat st;
            if (sceIoGetstat(eboot_path, &st) >= 0) {
                LibraryEntry entry;
                memset(&entry, 0, sizeof(entry));
                strncpy(entry.title, dent.d_name, sizeof(entry.title) - 1);
                strncpy(entry.path, eboot_path, sizeof(entry.path) - 1);
                char sfo_title[MAX_TITLE_LEN];
                if (cover_read_sfo_title(eboot_path, sfo_title, sizeof(sfo_title)) == 0 && sfo_title[0] != '\0') {
                    strncpy(entry.title, sfo_title, sizeof(entry.title) - 1);
                    entry.title[sizeof(entry.title) - 1] = '\0';
                }
                entry.size_mb = (uint32_t)(st.st_size / (1024 * 1024));
                entry.valid = 1;

                LauncherCategory target = CAT_APPS;
                if (contains_ci(dent.d_name, "snes") || contains_ci(dent.d_name, "s9x") ||
                    contains_ci(dent.d_name, "gba")  || contains_ci(dent.d_name, "nes") ||
                    contains_ci(dent.d_name, "gb")   || contains_ci(dent.d_name, "emu")) {
                    target = CAT_EMULATORS;
                    snprintf(entry.tag, sizeof(entry.tag), "EMU");
                } else if (contains_ci(dent.d_name, "crash") || contains_ci(dent.d_name, "ps1") ||
                           contains_ci(dent.d_name, "psx")   || entry.size_mb >= 64) {
                    target = CAT_PS1;
                    snprintf(entry.tag, sizeof(entry.tag), "PS1");
                } else {
                    snprintf(entry.tag, sizeof(entry.tag), "APP");
                }
                library_add_entry(lib, target, &entry);
            }
        }
        memset(&dent, 0, sizeof(dent));
    }
    sceIoDclose(dfd);
}

static void scan_media_dir(const char *storage_root, const char *subdir,
                           LauncherCategory cat, const char *tag, GameLibrary *lib) {
    char dir_path[128];
    snprintf(dir_path, sizeof(dir_path), "%s/%s", storage_root, subdir);

    SceUID dfd = sceIoDopen(dir_path);
    if (dfd < 0) return;

    SceIoDirent dent;
    memset(&dent, 0, sizeof(dent));
    while (sceIoDread(dfd, &dent) > 0) {
        if (dent.d_name[0] == '.') {
            memset(&dent, 0, sizeof(dent));
            continue;
        }
        if (FIO_SO_ISREG(dent.d_stat.st_attr)) {
            LibraryEntry entry;
            memset(&entry, 0, sizeof(entry));
            strip_extension(dent.d_name, entry.title, sizeof(entry.title));
            snprintf(entry.path, sizeof(entry.path), "%s/%s", dir_path, dent.d_name);
            entry.size_mb = (uint32_t)(dent.d_stat.st_size / (1024 * 1024));
            entry.valid = 1;
            snprintf(entry.tag, sizeof(entry.tag), "%s", tag);
            library_add_entry(lib, cat, &entry);
        }
        memset(&dent, 0, sizeof(dent));
    }
    sceIoDclose(dfd);
}

int fs_scan_all_categories(const char *storage_root, GameLibrary *lib) {
    if (!storage_root || !lib) return -1;
    library_clear(lib);

    scan_iso_dir(storage_root, lib);
    scan_psp_game_dir(storage_root, lib);
    scan_media_dir(storage_root, "MUSIC", CAT_MUSIC, "MP3", lib);
    scan_media_dir(storage_root, "VIDEO", CAT_VIDEO, "MP4", lib);
    return 0;
}

void fs_refresh_dynamic_menus(const LauncherConfig *cfg, const NetStatus *net, GameLibrary *lib) {
    if (!cfg || !net || !lib) return;

    lib->counts[CAT_INTERNET] = 0;
    lib->counts[CAT_SETTINGS] = 0;

    LibraryEntry e;

    /* --- INTERNET (4 opciones reales) --- */
    memset(&e, 0, sizeof(e));
    snprintf(e.title, sizeof(e.title), "Estado Wi-Fi: %s",
             net->connected ? net->ip_addr : (net->wlan_switch_on ? "WLAN ENCENDIDO" : "WLAN APAGADO"));
    snprintf(e.tag, sizeof(e.tag), "NET");
    e.valid = 1;
    library_add_entry(lib, CAT_INTERNET, &e);

    memset(&e, 0, sizeof(e));
    snprintf(e.title, sizeof(e.title), "Direccion MAC: %s", net->mac_addr);
    snprintf(e.tag, sizeof(e.tag), "MAC");
    e.valid = 1;
    library_add_entry(lib, CAT_INTERNET, &e);

    memset(&e, 0, sizeof(e));
    snprintf(e.title, sizeof(e.title), "Conectar a Wi-Fi guardado (Perfil 1)");
    snprintf(e.tag, sizeof(e.tag), "CON");
    e.valid = 1;
    library_add_entry(lib, CAT_INTERNET, &e);

    memset(&e, 0, sizeof(e));
    snprintf(e.title, sizeof(e.title), "Desconectar Wi-Fi (ahorro de bateria)");
    snprintf(e.tag, sizeof(e.tag), "OFF");
    e.valid = 1;
    library_add_entry(lib, CAT_INTERNET, &e);

    /* --- CONFIGURACION (6 opciones reales con estado en vivo) --- */
    memset(&e, 0, sizeof(e));
    snprintf(e.title, sizeof(e.title), "Perfil CPU: %s", config_cpu_profile_label(cfg->cpu_profile));
    snprintf(e.tag, sizeof(e.tag), "CPU");
    e.valid = 1;
    library_add_entry(lib, CAT_SETTINGS, &e);

    memset(&e, 0, sizeof(e));
    snprintf(e.title, sizeof(e.title), "Ondas XMB y brillo: %s", cfg->glow_enabled ? "ACTIVADO" : "APAGADO");
    snprintf(e.tag, sizeof(e.tag), "GFX");
    e.valid = 1;
    library_add_entry(lib, CAT_SETTINGS, &e);

    memset(&e, 0, sizeof(e));
    snprintf(e.title, sizeof(e.title), "Mostrar extensiones: %s", cfg->show_extensions ? "SI" : "NO");
    snprintf(e.tag, sizeof(e.tag), "EXT");
    e.valid = 1;
    library_add_entry(lib, CAT_SETTINGS, &e);

    memset(&e, 0, sizeof(e));
    snprintf(e.title, sizeof(e.title), "Reescanear biblioteca (%s)", cfg->storage_root);
    snprintf(e.tag, sizeof(e.tag), "SCN");
    e.valid = 1;
    library_add_entry(lib, CAT_SETTINGS, &e);

    memset(&e, 0, sizeof(e));
    snprintf(e.title, sizeof(e.title), "Diagnostico sistema (RAM, bateria, temp.)");
    snprintf(e.tag, sizeof(e.tag), "SYS");
    e.valid = 1;
    library_add_entry(lib, CAT_SETTINGS, &e);

    memset(&e, 0, sizeof(e));
    snprintf(e.title, sizeof(e.title), "Restaurar ajustes por defecto");
    snprintf(e.tag, sizeof(e.tag), "RST");
    e.valid = 1;
    library_add_entry(lib, CAT_SETTINGS, &e);
}
