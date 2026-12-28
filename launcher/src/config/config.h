#ifndef LAUNCHER_CONFIG_H
#define LAUNCHER_CONFIG_H

#include <stdint.h>

typedef enum {
    CPU_PROFILE_ECO = 0,     /* 222/111 MHz - ahorro de bateria */
    CPU_PROFILE_BALANCED = 1,/* 266/133 MHz - equilibrado */
    CPU_PROFILE_BOOST = 2    /* 333/166 MHz - maxima fluidez */
} CpuProfile;

typedef struct {
    int last_category;
    int cpu_profile;
    int glow_enabled;
    int show_extensions;
    char storage_root[16]; /* "ef0:" en PSP Go, fallback "ms0:" */
} LauncherConfig;

void config_set_defaults(LauncherConfig *cfg);
int  config_load(LauncherConfig *cfg);
int  config_save(const LauncherConfig *cfg);
void config_apply_cpu_profile(int cpu_profile);
const char *config_cpu_profile_label(int cpu_profile);

#endif /* LAUNCHER_CONFIG_H */
