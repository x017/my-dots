/* Fixed, non-shell desktop actions accepted by dwm's X11 palette protocol. */
#ifndef DWM_PALETTE_PROTOCOL_H
#define DWM_PALETTE_PROTOCOL_H
#define DWM_PALETTE_PROPERTY "_DWM_PALETTE_ACTIONS"
#define DWM_PALETTE_VERSION 1
#define DWM_PALETTE_CUI 1
#define DWM_BAR_PALETTE_COMMAND 3
enum {
    PALETTE_NATIVE_DASHBOARD = 1, PALETTE_CUI_DASHBOARD, PALETTE_WALLPAPER,
    PALETTE_DISPLAY, PALETTE_LOCK, PALETTE_POWER,
    PALETTE_VIEW_BASE = 100
};
/* Verify every received ID again in the window manager. */
static inline int palette_action_valid(long action, unsigned int tags, int has_cui) {
    if (action >= PALETTE_VIEW_BASE && action < PALETTE_VIEW_BASE + (long)tags && tags <= 31) return 1;
    if (action == PALETTE_CUI_DASHBOARD) return has_cui != 0;
    return action == PALETTE_NATIVE_DASHBOARD || action == PALETTE_WALLPAPER ||
           action == PALETTE_DISPLAY || action == PALETTE_LOCK || action == PALETTE_POWER;
}
#endif
