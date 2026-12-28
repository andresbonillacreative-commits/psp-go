#include "config.h"
#include <pspiofilemgr.h>
#include <psppower.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CONFIG_FILENAME "launcher.cfg"

void config_set_defaults(LauncherConfig *cfg) {
    if (!cfg) return;
    memset(cfg, 0, sizeof(*cfg));
    cfg->last_category = 0;
    cfg->cpu_profile = CPU_PROFILE_BALANCED;
    cfg->glow_enabled = 1;
    cfg->show_extensions = 0;
    strncpy(cfg->storage_root, "ef0:", sizeof(cfg->storage_root) - 1);
}

int config_load(LauncherConfig *cfg) {
    if (!cfg) return -1;
    config_set_defaults(cfg);

    FILE *fp = fopen(CONFIG_FILENAME, "r");
    if (!fp) {
        return 0; /* Primera ejecucion: usa valores por defecto */
    }

    char line[128];
    while (fgets(line, sizeof(line), fp)) {
        char key[64];
        int val = 0;
        if (sscanf(line, "%63[^=]=%d", key, &val) == 2) {
            if (strcmp(key, "last_category") == 0 && val >= 0 && val < 8) {
                cfg->last_category = val;
            } else if (strcmp(key, "cpu_profile") == 0 && val >= 0 && val <= 2) {
                cfg->cpu_profile = val;
            } else if (strcmp(key, "glow_enabled") == 0) {
                cfg->glow_enabled = (val != 0);
            } else if (strcmp(key, "show_extensions") == 0) {
                cfg->show_extensions = (val != 0);
            }
        }
    }

    fclose(fp);
    return 1;
}

int config_save(const LauncherConfig *cfg) {
    if (!cfg) return -1;

    FILE *fp = fopen(CONFIG_FILENAME, "w");
    if (!fp) {
        return -1;
    }

    fprintf(fp, "last_category=%d\n", cfg->last_category);
    fprintf(fp, "cpu_profile=%d\n", cfg->cpu_profile);
    fprintf(fp, "glow_enabled=%d\n", cfg->glow_enabled);
    fprintf(fp, "show_extensions=%d\n", cfg->show_extensions);
    fclose(fp);
    return 0;
}

void config_apply_cpu_profile(int cpu_profile) {
    switch (cpu_profile) {
        case CPU_PROFILE_ECO:
            scePowerSetClockFrequency(222, 222, 111);
            break;
        case CPU_PROFILE_BOOST:
            scePowerSetClockFrequency(333, 333, 166);
            break;
        case CPU_PROFILE_BALANCED:
        default:
            scePowerSetClockFrequency(266, 266, 133);
            break;
    }
}

const char *config_cpu_profile_label(int cpu_profile) {
    switch (cpu_profile) {
        case CPU_PROFILE_ECO:      return "ECO (222/111 MHz)";
        case CPU_PROFILE_BOOST:    return "BOOST (333/166 MHz)";
        case CPU_PROFILE_BALANCED:
        default:                   return "EQUILIBRADO (266/133 MHz)";
    }
}
