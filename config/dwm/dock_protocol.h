#ifndef DWM_DOCK_PROTOCOL_H
#define DWM_DOCK_PROTOCOL_H
#define DWM_DOCK_PROPERTY "_DWM_VISIBLE_WINDOWS_V1"
#define DWM_DOCK_VERSION 1
#define DWM_DOCK_MAX_WINDOWS 128
#define DWM_DOCK_FOCUS_COMMAND 4
#define DWM_DOCK_SELECTED 1
#define DWM_DOCK_URGENT 2
static inline int dock_focus_allowed(int same_monitor, int visible, int fullscreen_locked, int already_focused) {
    return same_monitor && visible && (!fullscreen_locked || already_focused);
}
#endif
