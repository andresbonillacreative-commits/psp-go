#include "library.h"
#include <string.h>

static const char *const k_category_names[MAX_CATEGORIES] = {
    "JUEGOS PSP",
    "PLAYSTATION 1",
    "EMULADORES",
    "APLICACIONES",
    "MUSICA",
    "VIDEOS",
    "INTERNET",
    "CONFIGURACION"
};

void library_clear(GameLibrary *lib) {
    if (!lib) return;
    memset(lib, 0, sizeof(*lib));
}

int library_add_entry(GameLibrary *lib, LauncherCategory cat, const LibraryEntry *entry) {
    if (!lib || !entry) return -1;
    if ((int)cat < 0 || (int)cat >= MAX_CATEGORIES) return -1;

    int count = lib->counts[cat];
    if (count >= MAX_ENTRIES_PER_CAT) return -1;

    lib->items[cat][count] = *entry;
    lib->counts[cat] = count + 1;
    return 0;
}

const char *library_category_name(LauncherCategory cat) {
    if ((int)cat < 0 || (int)cat >= MAX_CATEGORIES) return "DESCONOCIDO";
    return k_category_names[cat];
}

int library_count(const GameLibrary *lib, LauncherCategory cat) {
    if (!lib || (int)cat < 0 || (int)cat >= MAX_CATEGORIES) return 0;
    return lib->counts[cat];
}
