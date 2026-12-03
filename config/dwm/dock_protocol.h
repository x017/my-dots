#ifndef DWM_DOCK_PROTOCOL_H
#define DWM_DOCK_PROTOCOL_H
#define DWM_DOCK_PROPERTY "_DWM_VISIBLE_WINDOWS_V1"
#define DWM_DOCK_VERSION 1
#define DWM_DOCK_MAX_WINDOWS 128
#define DWM_DOCK_FOCUS_COMMAND 4
#define DWM_DOCK_REGISTER_COMMAND 5
#define DWM_DOCK_UNRESERVE_COMMAND 6
#define DWM_DOCK_SELECTED 1
#define DWM_DOCK_URGENT 2
/* Validate an override-redirect dock at the lower edge before reserving space. */
static inline int dock_reserve_geometry(int mx, int my, int mw, int mh,
                                        int x, int y, int w, int h, int override_redirect) {
    long long right = (long long)mx + mw, bottom = (long long)my + mh;
    long long gap = bottom - ((long long)y + h), reserve;
    if (!override_redirect || mw <= 0 || mh <= 0 || w <= 0 || h <= 0 || h > 160 ||
        x < mx || (long long)x + w > right || y < my || gap < 0 || gap > 32) return 0;
    /* The upper part of the shaped window is for CUI's hover animation and
     * tooltip, not a permanently occupied desktop strip. */
    reserve = gap + (h < 80 ? h : 80);
    if (reserve >= mh) return 0;
    return (int)reserve;
}
static inline int dock_unreserve_allowed(unsigned long registered, unsigned long requested) {
    return requested != 0 && registered == requested;
}
static inline int dock_focus_allowed(int same_monitor, int visible, int fullscreen_locked, int already_focused) {
    return same_monitor && visible && (!fullscreen_locked || already_focused);
}
#endif
