/* Read-only, bounded decoding of the running dwm's exported key bindings. */
#ifndef CUI_BAR_KEYMAP_H
#define CUI_BAR_KEYMAP_H
#include "../dwm/keymap_protocol.h"
#include <ctype.h>
#include <limits.h>

static int keymap_uint(const char *s, unsigned long *out) {
    char *end; unsigned long v;
    if (!s || !*s || !isdigit((unsigned char)*s)) return 0;
    errno = 0; v = strtoul(s, &end, 10);
    if (errno || *end) return 0;
    *out = v; return 1;
}
static int keymap_fields(char *line, char **parts, int n) {
    int i; char *p = line;
    for (i = 0; i < n - 1; i++) { parts[i] = p; p = strchr(p, '\t'); if (!p) return 0; *p++ = 0; }
    parts[n - 1] = p; return !strchr(p, '\t');
}
static void keymap_combo(KeymapEntry *e) {
    unsigned int m = e->mods;
    snprintf(e->combo, sizeof e->combo, "%s%s%s%s%s%s%s%s%s%s",
        (m & ControlMask) ? "Ctrl + " : "", (m & ShiftMask) ? "Shift + " : "",
        (m & Mod1Mask) ? "Alt + " : "", (m & Mod4Mask) ? "Super + " : "",
        (m & Mod2Mask) ? "Mod2 + " : "", (m & Mod3Mask) ? "Mod3 + " : "",
        (m & Mod5Mask) ? "Mod5 + " : "", (m & LockMask) ? "Lock + " : "",
        (m & ~255u) ? "Other modifiers + " : "", e->name);
}
static int keymap_parse(KeymapData *out, const unsigned char *data, size_t length) {
    KeymapData *next; char *copy, *line, *save, *f[6]; unsigned long a, b, c;
    unsigned long parsed_keys = 0, parsed_mouse = 0;
    int ok = 0;
    if (!data || !length || length >= DWM_KEYMAP_MAX_BYTES || memchr(data, 0, length)) return 0;
    copy = malloc(length + 1); next = calloc(1, sizeof *next);
    if (!copy || !next) { free(copy); free(next); return 0; }
    memcpy(copy, data, length); copy[length] = 0;
    line = strtok_r(copy, "\n", &save);
    if (!line || !keymap_fields(line, f, 3) || strcmp(f[0], "DWMKEYMAP1") ||
        !keymap_uint(f[1], &next->total_keys) || !keymap_uint(f[2], &next->total_mouse) ||
        next->total_keys > 100000 || next->total_mouse > 100000) goto done;
    while ((line = strtok_r(NULL, "\n", &save))) {
        KeymapEntry *e;
        if (next->count >= DWM_KEYMAP_MAX_ENTRIES || !keymap_fields(line, f, 6) ||
            (strcmp(f[0], "K") && strcmp(f[0], "M")) ||
            !keymap_uint(f[1], &a) || !keymap_uint(f[2], &b) || !keymap_uint(f[3], &c) ||
            a > UINT_MAX || b > UINT_MAX || c > 4 || !*f[4] || !*f[5] ||
            strlen(f[4]) >= sizeof next->entries[0].name || strlen(f[5]) >= sizeof next->entries[0].action)
            goto done;
        e = &next->entries[next->count++]; e->mouse = f[0][0] == 'M';
        if (e->mouse) parsed_mouse++; else parsed_keys++;
        e->mods = (unsigned int)a; e->code = (unsigned int)b; e->category = (int)c;
        copystr(e->name, sizeof e->name, f[4]); copystr(e->action, sizeof e->action, f[5]); keymap_combo(e);
    }
    if (parsed_keys > next->total_keys || parsed_mouse > next->total_mouse) goto done;
    next->available = 1; next->diagram_mods = CUI_MOD_ALT; *out = *next; ok = 1;
done:
    free(copy); free(next); return ok;
}
/* Verify both EWMH manager-check links before trusting properties left by a WM. */
static Window bar_wm_owner(Bar *b) {
    Atom type; int format; unsigned long count, left; unsigned char *data = NULL;
    Window wm = None;
    if (XGetWindowProperty(b->dpy, b->root, b->wm_atom, 0, 1, False, XA_WINDOW, &type, &format, &count, &left, &data) == Success &&
        data && type == XA_WINDOW && format == 32 && count == 1 && !left) wm = ((Window *)data)[0];
    if (data) XFree(data);
    data = NULL;
    if (wm == None) return None;
    if (XGetWindowProperty(b->dpy, wm, b->wm_atom, 0, 1, False, XA_WINDOW, &type, &format, &count, &left, &data) != Success ||
        !data || type != XA_WINDOW || format != 32 || count != 1 || left || ((Window *)data)[0] != wm) wm = None;
    if (data) XFree(data);
    return wm;
}
static void keymap_read(Bar *b) {
    Atom type, prop, utf8; int format; unsigned long count, left; unsigned char *data = NULL;
    Window wm; KeymapData *map = &b->keymap;
    memset(map, 0, sizeof *map);
    wm = bar_wm_owner(b); if (wm == None) return;
    prop = XInternAtom(b->dpy, DWM_KEYMAP_PROPERTY, True); utf8 = XInternAtom(b->dpy, "UTF8_STRING", True);
    if (prop != None && utf8 != None &&
        XGetWindowProperty(b->dpy, wm, prop, 0, DWM_KEYMAP_MAX_BYTES / 4, False, utf8, &type, &format, &count, &left, &data) == Success &&
        data && type == utf8 && format == 8 && !left) keymap_parse(map, data, count);
    if (data) XFree(data);
}
static cui_key keymap_cui_key(unsigned int sym) {
    if (sym >= XK_a && sym <= XK_z) return (cui_key)(CUI_KEY_A + sym - XK_a);
    if (sym >= XK_A && sym <= XK_Z) return (cui_key)(CUI_KEY_A + sym - XK_A);
    if (sym >= XK_0 && sym <= XK_9) return (cui_key)(CUI_KEY_0 + sym - XK_0);
    if (sym >= XK_F1 && sym <= XK_F12) return (cui_key)(CUI_KEY_F1 + sym - XK_F1);
    switch (sym) {
    case XK_Tab: return CUI_KEY_TAB; case XK_Return: return CUI_KEY_ENTER; case XK_Escape: return CUI_KEY_ESCAPE;
    case XK_BackSpace: return CUI_KEY_BACKSPACE; case XK_Delete: return CUI_KEY_DELETE; case XK_space: return CUI_KEY_SPACE;
    case XK_Left: return CUI_KEY_LEFT; case XK_Right: return CUI_KEY_RIGHT; case XK_Up: return CUI_KEY_UP; case XK_Down: return CUI_KEY_DOWN;
    case XK_Home: return CUI_KEY_HOME; case XK_End: return CUI_KEY_END; case XK_Page_Up: return CUI_KEY_PAGE_UP; case XK_Page_Down: return CUI_KEY_PAGE_DOWN;
    case XK_minus: return CUI_KEY_MINUS; case XK_equal: return CUI_KEY_EQUAL; case XK_comma: return CUI_KEY_COMMA; case XK_period: return CUI_KEY_PERIOD;
    case XK_slash: return CUI_KEY_SLASH; case XK_bracketleft: return CUI_KEY_LEFT_BRACKET; case XK_bracketright: return CUI_KEY_RIGHT_BRACKET;
    case XK_semicolon: return CUI_KEY_SEMICOLON; case XK_apostrophe: return CUI_KEY_APOSTROPHE; case XK_backslash: return CUI_KEY_BACKSLASH; case XK_grave: return CUI_KEY_GRAVE;
    default: return CUI_KEY_NONE;
    }
}
static int keymap_cui_mods(unsigned int m) {
    int mods = 0;
    if (m & ~(ShiftMask | ControlMask | Mod1Mask | Mod4Mask)) return -1;
    if (m & ShiftMask) mods |= CUI_MOD_SHIFT;
    if (m & ControlMask) mods |= CUI_MOD_CTRL;
    if (m & Mod1Mask) mods |= CUI_MOD_ALT;
    if (m & Mod4Mask) mods |= CUI_MOD_SUPER;
    return mods;
}
static int keymap_match(const char *text, const char *query) {
    size_t n = strlen(query);
    if (!n) return 1;
    for (; *text; text++) if (!strncasecmp(text, query, n)) return 1;
    return 0;
}
static int keymap_page(cui_ctx *ui, KeymapData *map, int width) {
    cui_keymap_binding diagram[DWM_KEYMAP_MAX_ENTRIES];
    static const char *const categories[] = {"Workspaces", "Windows", "Desktop", "Session", "Custom"};
    int i, n = 0, matches = 0, close = 0; char summary[160];
    for (i = 0; i < map->count; i++) {
        KeymapEntry *e = &map->entries[i]; int mods = keymap_cui_mods(e->mods); cui_key key = keymap_cui_key(e->code);
        if (!e->mouse && key != CUI_KEY_NONE && mods >= 0)
            diagram[n++] = (cui_keymap_binding){ {mods, key}, e->action, e->category };
    }
    cui_scroll(ui, .id = "keymap-page", .width = CUI_FILL, .height = CUI_FILL, .pad = 20, .gap = 14) {
        cui_row(ui, .width = CUI_FILL, .align = CUI_ALIGN_CENTER, .gap = 10) {
            cui_column(ui, .width = CUI_GROW(1), .gap = 3) {
                cui_text(ui, "Keyboard shortcuts", .font = CUI_FONT_MEDIUM, .size = 20);
                cui_text(ui, "Bindings from your running dwm", .size = 12, .color = CUI_COLOR_TEXT_SECONDARY);
            }
            if (cui_button(ui, "Close", .variant = CUI_BUTTON_GHOST, .size = CUI_SIZE_SM)) close = 1;
        }
        if (!map->available) {
            cui_text(ui, "Shortcut data unavailable", .font = CUI_FONT_MEDIUM, .size = 16);
            cui_secondary(ui, "Build and restart dwm with keymap support, then reopen this page.");
        } else {
            snprintf(summary, sizeof summary, "%lu keyboard · %lu mouse bindings", map->total_keys, map->total_mouse);
            cui_text(ui, summary, .size = 12, .color = CUI_COLOR_INFO);
            if ((unsigned long)map->count < map->total_keys + map->total_mouse)
                cui_secondary(ui, "Large keymap: the list is truncated to the supported limit.");
            if (width >= 620 && n) {
                cui_keymap(ui, "keyboard-diagram", diagram, n, .width = CUI_FILL,
                           .categories = categories, .category_count = 5, .mods = &map->diagram_mods);
                cui_secondary(ui, "The diagram offers preset modifier views. All combinations and mouse shortcuts are listed below.");
            } else if (n) cui_secondary(ui, "Open on a wider monitor for the keyboard diagram. All shortcuts are listed below.");
            cui_search(ui, "shortcut-search", map->query, sizeof map->query, .placeholder = "Search shortcuts or actions", .width = CUI_FILL);
            for (i = 0; i < map->count; i++) {
                KeymapEntry *e = &map->entries[i];
                if (!keymap_match(e->action, map->query) && !keymap_match(e->combo, map->query)) continue;
                matches++;
                cui_column(ui, .width = CUI_FILL, .gap = 3) {
                    cui_text(ui, e->action, .width = CUI_FILL, .font = CUI_FONT_MEDIUM, .size = 13, .nowrap = true);
                    cui_text(ui, e->combo, .width = CUI_FILL, .size = 12, .nowrap = true, .color = CUI_COLOR_TEXT_SECONDARY);
                }
                cui_separator(ui);
            }
            if (!matches) cui_secondary(ui, "No matching shortcuts.");
            cui_secondary(ui, "Keyboard-layout shortcuts may be handled by XKB. Other programs can define additional shortcuts.");
        }
    }
    return close;
}
#endif
