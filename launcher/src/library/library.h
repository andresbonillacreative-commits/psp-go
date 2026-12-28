#ifndef LAUNCHER_LIBRARY_H
#define LAUNCHER_LIBRARY_H

#include <stdint.h>

#define MAX_CATEGORIES       8
#define MAX_ENTRIES_PER_CAT  64
#define MAX_TITLE_LEN        64
#define MAX_PATH_LEN         256

typedef enum {
    CAT_PSP_GAMES = 0,
    CAT_PS1       = 1,
    CAT_EMULATORS = 2,
    CAT_APPS      = 3,
    CAT_MUSIC     = 4,
    CAT_VIDEO     = 5,
    CAT_INTERNET  = 6,
    CAT_SETTINGS  = 7
} LauncherCategory;

typedef struct {
    char     title[MAX_TITLE_LEN];
    char     path[MAX_PATH_LEN];
    char     tag[12];
    uint32_t size_mb;
    int      valid;
} LibraryEntry;

typedef struct {
    LibraryEntry items[MAX_CATEGORIES][MAX_ENTRIES_PER_CAT];
    int          counts[MAX_CATEGORIES];
} GameLibrary;

void        library_clear(GameLibrary *lib);
int         library_add_entry(GameLibrary *lib, LauncherCategory cat, const LibraryEntry *entry);
const char *library_category_name(LauncherCategory cat);
int         library_count(const GameLibrary *lib, LauncherCategory cat);

#endif /* LAUNCHER_LIBRARY_H */
