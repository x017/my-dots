/* The visible windows on each monitor, updated together with bar state. */
#ifndef DWM_DOCK_EXPORT_H
#define DWM_DOCK_EXPORT_H
#include "dock_protocol.h"
static void publishdock(void) {
    unsigned long data[4 + DWM_DOCK_MAX_WINDOWS * 3] = {DWM_DOCK_VERSION, 0, 0, 0};
    Monitor *m; Client *c; unsigned long total = 0, count = 0;
    if (!dockatom || !wmcheckwin) return;
    data[1] = wmcheckwin;
    for (m = mons; m; m = m->next) for (c = m->clients; c; c = c->next) {
        if (!ISVISIBLE(c)) continue;
        total++;
        if (count < DWM_DOCK_MAX_WINDOWS) {
            int at = 4 + 3 * (int)count++;
            data[at] = c->win; data[at + 1] = (unsigned long)m->num;
            data[at + 2] = (m == selmon && c == m->sel ? DWM_DOCK_SELECTED : 0) | (c->isurgent ? DWM_DOCK_URGENT : 0);
        }
    }
    data[2] = total; data[3] = count;
    XChangeProperty(dpy, root, dockatom, XA_CARDINAL, 32, PropModeReplace, (unsigned char *)data, 4 + (int)count * 3);
}
#endif
