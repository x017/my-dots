/* Persistent, validated appearance shared by dwm and its CUI surfaces. */
#ifndef DWM_APPEARANCE_H
#define DWM_APPEARANCE_H
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define DWM_APPEARANCE_ATOM "_DWM_APPEARANCE_CHANGED"
#define DWM_APPEARANCE_COUNT 4
#ifndef PATH_MAX
#define PATH_MAX 4096
#endif
/* bar_preset -1 follows the desktop; layouts: centered, left, compact. */
typedef struct { int preset; unsigned int accent; int bar_preset; unsigned int bar_accent; int bar_layout; } Appearance;
typedef struct {
    const char *name, *detail;
    unsigned int background, surface, raised, muted, foreground, secondary, muted_text, border, accent;
} AppearancePreset;
static const AppearancePreset appearance_presets[DWM_APPEARANCE_COUNT] = {
    {"Editor", "Cool and balanced", 0x090b0d, 0x12141a, 0x181a1e, 0x1e2228, 0xe9eff6, 0xadbac7, 0x8a949e, 0x2d3035, 0x7fa8c9},
    {"Graphite", "Quiet monochrome", 0x0e0e0e, 0x181818, 0x202020, 0x292929, 0xececec, 0xbdbdbd, 0x969696, 0x373737, 0xb8b8b8},
    {"Midnight", "Deep and atmospheric", 0x090e18, 0x101828, 0x182235, 0x202c40, 0xe6eef9, 0xacbcd0, 0x8495ad, 0x2b3b52, 0x89aef0},
    {"Ember", "Soft and warm", 0x110e0d, 0x1c1715, 0x261e1b, 0x302722, 0xf3eae4, 0xc5b5aa, 0xa08f83, 0x40342e, 0xd8a882}
};
static inline Appearance appearance_default(void) { Appearance a = {0, 0x7fa8c9, -1, 0x7fa8c9, 0}; return a; }
static inline Appearance appearance_preset(int n) {
    Appearance a = appearance_default();
    if (n >= 0 && n < DWM_APPEARANCE_COUNT) { a.preset = n; a.accent = appearance_presets[n].accent; }
    return a;
}
static inline int appearance_valid(Appearance a) {
    return a.preset >= 0 && a.preset < DWM_APPEARANCE_COUNT && a.accent <= 0xffffffu &&
           a.bar_preset >= -1 && a.bar_preset < DWM_APPEARANCE_COUNT && a.bar_accent <= 0xffffffu &&
           a.bar_layout >= 0 && a.bar_layout <= 2;
}
static inline int appearance_paths(char *base, char *dir, char *path, size_t cap) {
    const char *xdg = getenv("XDG_CONFIG_HOME"), *home = getenv("HOME");
    int n;
    if (xdg && xdg[0] == '/') n = snprintf(base, cap, "%s", xdg);
    else if (home && home[0] == '/') n = snprintf(base, cap, "%s/.config", home);
    else return 0;
    if (n < 0 || (size_t)n >= cap) return 0;
    n = snprintf(dir, cap, "%s/dwm", base); if (n < 0 || (size_t)n >= cap) return 0;
    n = snprintf(path, cap, "%s/appearance.conf", dir); return n >= 0 && (size_t)n < cap;
}
/* Returns 1 only for a complete, valid file. Never partially applies input. */
static inline int appearance_load(Appearance *out) {
    char base[PATH_MAX], dir[PATH_MAX], path[PATH_MAX], line[128], hex[7], barhex[7], extra;
    unsigned int rgb, bar_rgb; int n, preset, bar_preset, bar_layout; FILE *f;
    Appearance a = appearance_default();
    *out = a;
    if (!appearance_paths(base, dir, path, sizeof path) || !(f = fopen(path, "r"))) return 0;
    if (!fgets(line, sizeof line, f) || (!feof(f) && !strchr(line, '\n'))) { fclose(f); return 0; }
    if (fgetc(f) != EOF) { fclose(f); return 0; }
    fclose(f);
    if (!strncmp(line, "v1 ", 3)) {
        n = sscanf(line, "v1 %d %6[0-9a-fA-F] %c", &preset, hex, &extra);
        if (n != 2 || strlen(hex) != 6 || sscanf(hex, "%x", &rgb) != 1) return 0;
        a.preset = preset; a.accent = rgb;
    } else {
        n = sscanf(line, "v2 %d %6[0-9a-fA-F] %d %6[0-9a-fA-F] %d %c",
                   &preset, hex, &bar_preset, barhex, &bar_layout, &extra);
        if (n != 5 || strlen(hex) != 6 || strlen(barhex) != 6 ||
            sscanf(hex, "%x", &rgb) != 1 || sscanf(barhex, "%x", &bar_rgb) != 1) return 0;
        a.preset = preset; a.accent = rgb; a.bar_preset = bar_preset;
        a.bar_accent = bar_rgb; a.bar_layout = bar_layout;
    }
    if (!appearance_valid(a)) return 0;
    *out = a; return 1;
}
static inline int appearance_save(Appearance a) {
    char base[PATH_MAX], dir[PATH_MAX], path[PATH_MAX], temp[PATH_MAX]; FILE *f;
    int fd, ok, n;
    if (!appearance_valid(a) || !appearance_paths(base, dir, path, sizeof path)) return 0;
    if (mkdir(base, 0700) && errno != EEXIST) return 0;
    if (mkdir(dir, 0700) && errno != EEXIST) return 0;
    n = snprintf(temp, sizeof temp, "%s.tmp.XXXXXX", path); if (n < 0 || (size_t)n >= sizeof temp) return 0;
    fd = mkstemp(temp); if (fd < 0) return 0;
    f = fdopen(fd, "w"); if (!f) { close(fd); unlink(temp); return 0; }
    ok = fprintf(f, "v2 %d %06x %d %06x %d\n", a.preset, a.accent, a.bar_preset, a.bar_accent, a.bar_layout) > 0 && fflush(f) == 0 && fsync(fd) == 0;
    if (fclose(f)) ok = 0;
    if (ok && !rename(temp, path)) return 1;
    unlink(temp); return 0;
}
#endif
