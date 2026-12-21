/* Read the running dwm's palette capabilities and send only fixed action IDs. */
#ifndef DWM_LAUNCHER_ACTIONS_H
#define DWM_LAUNCHER_ACTIONS_H
#include <string.h>
#include <X11/Xatom.h>
#include <X11/Xlib.h>
#include "../palette_protocol.h"

typedef struct { int available, cui, tags; } LauncherCapabilities;
typedef struct { const char *title; int action; } LauncherAction;
#define LAUNCHER_MAX_ACTIONS 37
static LauncherCapabilities launcher_capabilities(Display *display) {
    LauncherCapabilities c = {0}; Atom type, atom; int format;
    unsigned long count, left; unsigned char *data = NULL;
    if (!display) return c;
    atom = XInternAtom(display, DWM_PALETTE_PROPERTY, True);
    if (atom != None && XGetWindowProperty(display, DefaultRootWindow(display), atom, 0, 3,
                                           False, XA_CARDINAL, &type, &format, &count, &left, &data) == Success &&
        data && type == XA_CARDINAL && format == 32 && count == 3 && left == 0) {
        unsigned long *v = (unsigned long *)data;
        if (v[0] == DWM_PALETTE_VERSION && v[2] > 0 && v[2] <= 31) {
            c.available = 1; c.cui = !!(v[1] & DWM_PALETTE_CUI); c.tags = (int)v[2];
        }
    }
    if (data) XFree(data);
    return c;
}
static int launcher_actions(LauncherCapabilities c, LauncherAction *out) {
    static const char *const tag_names[] = {"View workspace 1", "View workspace 2", "View workspace 3",
        "View workspace 4", "View workspace 5", "View workspace 6", "View workspace 7", "View workspace 8",
        "View workspace 9", "View workspace 10", "View workspace 11", "View workspace 12", "View workspace 13",
        "View workspace 14", "View workspace 15", "View workspace 16", "View workspace 17", "View workspace 18",
        "View workspace 19", "View workspace 20", "View workspace 21", "View workspace 22", "View workspace 23",
        "View workspace 24", "View workspace 25", "View workspace 26", "View workspace 27", "View workspace 28",
        "View workspace 29", "View workspace 30", "View workspace 31"};
    int n = 0, i;
    if (!c.available) return 0;
    out[n++] = (LauncherAction){"Open native control center", PALETTE_NATIVE_DASHBOARD};
    if (c.cui) out[n++] = (LauncherAction){"Open CUI control center", PALETTE_CUI_DASHBOARD};
    out[n++] = (LauncherAction){"Choose wallpaper", PALETTE_WALLPAPER};
    out[n++] = (LauncherAction){"Change display mode", PALETTE_DISPLAY};
    out[n++] = (LauncherAction){"Lock screen", PALETTE_LOCK};
    out[n++] = (LauncherAction){"Open power menu", PALETTE_POWER};
    for (i = 0; i < c.tags && i < 31; i++) out[n++] = (LauncherAction){tag_names[i], PALETTE_VIEW_BASE + i};
    return n;
}
static int launcher_send_action(int action) {
    Display *d = XOpenDisplay(NULL); XEvent event; LauncherCapabilities caps;
    LauncherAction actions[LAUNCHER_MAX_ACTIONS]; int n, i, found = 0, ok;
    if (!d) return 0;
    caps = launcher_capabilities(d); n = launcher_actions(caps, actions);
    for (i = 0; i < n; i++) if (actions[i].action == action) found = 1;
    if (!found) { XCloseDisplay(d); return 0; }
    memset(&event, 0, sizeof event); event.xclient.type = ClientMessage;
    event.xclient.window = DefaultRootWindow(d);
    event.xclient.message_type = XInternAtom(d, "_DWM_BAR_COMMAND", False);
    event.xclient.format = 32; event.xclient.data.l[0] = DWM_BAR_PALETTE_COMMAND;
    event.xclient.data.l[1] = action; event.xclient.data.l[2] = -1;
    ok = XSendEvent(d, event.xclient.window, False, SubstructureRedirectMask | SubstructureNotifyMask, &event);
    XFlush(d); XCloseDisplay(d); return ok != 0;
}
#endif
