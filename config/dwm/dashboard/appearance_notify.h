#ifndef DWM_APPEARANCE_NOTIFY_H
#define DWM_APPEARANCE_NOTIFY_H
#include <X11/Xlib.h>
#include <X11/Xatom.h>
/* File is the source of truth. The property is only a change notification. */
static int appearance_notify(void) {
    Display *d = XOpenDisplay(NULL); unsigned long version = 1; Atom atom;
    if (!d) return 0;
    atom = XInternAtom(d, DWM_APPEARANCE_ATOM, False);
    XChangeProperty(d, DefaultRootWindow(d), atom, XA_CARDINAL, 32, PropModeReplace,
                    (unsigned char *)&version, 1);
    XSync(d, False); XCloseDisplay(d); return 1;
}
#endif
