/* Export the bindings compiled into this dwm, not a second hard-coded map.
 * The property lives on wmcheckwin, so it disappears when dwm exits/crashes. */
#ifndef DWM_KEYMAP_EXPORT_H
#define DWM_KEYMAP_EXPORT_H
#include "keymap_protocol.h"

static const char *keymap_action(void (*fn)(const Arg *), const Arg *arg, int *category, char *buf, size_t size) {
    *category = 1;
    if (fn == view || fn == toggleview || fn == tag || fn == toggletag) {
        unsigned int mask = arg->ui & TAGMASK, i;
        const char *name = fn == view ? "View" : fn == toggleview ? "Toggle view" : fn == tag ? "Move window to" : "Toggle window on";
        *category = 0;
        if (!arg->ui && fn == view) return "Previous workspace";
        if (mask == TAGMASK) { snprintf(buf, size, "%s all workspaces", name); return buf; }
        if (mask && !(mask & (mask - 1))) {
            for (i = 0; !(mask & (1u << i)); i++) ;
            snprintf(buf, size, "%s workspace %u", name, i + 1); return buf;
        }
        snprintf(buf, size, "%s workspace mask 0x%x", name, mask); return buf;
    }
    if (fn == focusstack) return arg->i > 0 ? "Focus next window" : "Focus previous window";
    if (fn == focusdir) return arg->i == 0 ? "Focus window left" : arg->i == 1 ? "Focus window right" : arg->i == 2 ? "Focus window up" : "Focus window down";
    if (fn == focusmon) return arg->i > 0 ? "Focus next monitor" : "Focus previous monitor";
    if (fn == tagmon) return arg->i > 0 ? "Move window to next monitor" : "Move window to previous monitor";
    if (fn == movemouse) return "Move window";
    if (fn == resizemouse) return "Resize window";
    if (fn == togglefloating) return "Toggle floating";
    if (fn == killclient) return "Close window";
    if (fn == zoom) return "Promote window to master";
    if (fn == alttab) return arg->i > 0 ? "Switch window forward" : "Switch window backward";
    if (fn == setmfact) return arg->f > 0 ? "Increase master area" : "Decrease master area";
    if (fn == setgaps) return arg->i == GAP_TOGGLE ? "Toggle gaps" : arg->i == GAP_RESET ? "Reset gaps" : arg->i > 0 ? "Increase gaps" : "Decrease gaps";
    if (fn == setlayout) return "Change layout";
    *category = 2;
    if (fn == dashboardnative) return "Open native control center";
    if (fn == dashboardcontrol) return "Open CUI control center";
#ifdef DWM_CUI
    if (fn == dashboardcui) return "Open CUI control center";
    if (fn == applauncher) return "Open application launcher";
#endif
    if (fn == displaymodeswitcher) return "Choose display mode";
    if (fn == monitorswitcher) return "Choose monitor";
    if (fn == wallpaperswitcher) return "Choose wallpaper";
    if (fn == screenshotmonitor) return "Screenshot monitor";
    if (fn == screenshotarea) return "Screenshot selection";
    if (fn == togglekeyboardgroup) return "Switch keyboard layout";
    if (fn == togglezen) return "Toggle Zen mode";
    *category = 3;
    if (fn == lockscreen) return "Lock screen";
    if (fn == spawn) {
        const char *const *cmd = arg->v;
        if (arg->v == powercmd) return "Open power menu";
        if (cmd && cmd[0]) { snprintf(buf, size, "Launch %s", cmd[0]); return buf; }
        return "Launch command";
    }
    *category = 4; return fn ? "Custom dwm action" : "No action";
}
static void keymap_clean(char *out, size_t cap, const char *s) {
    size_t n = 0;
    if (!s) s = "Unknown";
    while (*s && n + 1 < cap) {
        unsigned char c = (unsigned char)*s++;
        out[n++] = c < 32 || c == 127 ? ' ' : (char)c;
    }
    out[n] = 0;
}
static void publishkeymap(Atom utf8) {
    char *data, *dst, key[96], desc[160], temp[160]; size_t cap = DWM_KEYMAP_MAX_BYTES, left;
    size_t i; int n, category, emitted = 0; Atom property;
    data = malloc(cap); if (!data) return;
    n = snprintf(data, cap, "DWMKEYMAP1\t%zu\t%zu\n", LENGTH(keys), LENGTH(buttons));
    if (n < 0 || (size_t)n >= cap) { free(data); return; }
    dst = data + n; left = cap - (size_t)n;
    for (i = 0; i < LENGTH(keys) + LENGTH(buttons) && emitted < DWM_KEYMAP_MAX_ENTRIES; i++) {
        int mouse = i >= LENGTH(keys); unsigned int mod, code; const char *name, *action;
        if (!mouse) {
            const Key *k = &keys[i]; mod = k->mod; code = (unsigned int)k->keysym;
            name = XKeysymToString(k->keysym); action = keymap_action(k->func, &k->arg, &category, temp, sizeof temp);
            if (!name) { snprintf(key, sizeof key, "Keysym 0x%x", code); name = key; }
        } else {
            const Button *b = &buttons[i - LENGTH(keys)]; mod = b->mask; code = b->button;
            snprintf(key, sizeof key, "Mouse %u (%s)", code, b->click == ClkClientWin ? "window" : b->click == ClkRootWin ? "desktop" : "other");
            name = key; action = keymap_action(b->func, &b->arg, &category, temp, sizeof temp);
        }
        { char clean_key[96]; keymap_clean(clean_key, sizeof clean_key, name); keymap_clean(desc, sizeof desc, action);
          n = snprintf(dst, left, "%c\t%u\t%u\t%d\t%s\t%s\n", mouse ? 'M' : 'K', mod, code, category, clean_key, desc); }
        if (n < 0 || (size_t)n >= left) break;
        dst += n; left -= (size_t)n; emitted++;
    }
    property = XInternAtom(dpy, DWM_KEYMAP_PROPERTY, False);
    XChangeProperty(dpy, wmcheckwin, property, utf8, 8, PropModeReplace, (unsigned char *)data, (int)(dst - data));
    free(data);
}
#endif
