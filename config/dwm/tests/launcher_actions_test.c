/* Exercise capability negotiation and the allowlisted X11 message, without X. */
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "../dashboard/launcher_actions.h"
static _XPrivDisplay fake;
static Screen screen;
static unsigned long property[3] = {DWM_PALETTE_VERSION, DWM_PALETTE_CUI, 9};
static int has_property = 1, bad_format, sent, closed;
static XEvent last;
Display *XOpenDisplay(const char *name) { (void)name; return (Display *)fake; }
int XCloseDisplay(Display *d) { assert(d == (Display *)fake); closed++; return 0; }
Atom XInternAtom(Display *d, const char *name, Bool only) {
    assert(d == (Display *)fake);
    if (!strcmp(name, DWM_PALETTE_PROPERTY)) return has_property ? 9 : None;
    assert(!strcmp(name, "_DWM_BAR_COMMAND") && !only); return 10;
}
int XGetWindowProperty(Display *d, Window w, Atom a, long off, long len, Bool del, Atom requested,
                       Atom *type, int *format, unsigned long *count, unsigned long *left, unsigned char **data) {
    (void)d; assert(w == 77 && a == 9 && !off && len == 3 && !del && requested == XA_CARDINAL);
    *type = XA_CARDINAL; *format = bad_format ? 8 : 32; *count = 3; *left = 0;
    *data = malloc(sizeof property); assert(*data); memcpy(*data, property, sizeof property); return Success;
}
int XFree(void *data) { free(data); return 0; }
Status XSendEvent(Display *d, Window w, Bool propagate, long mask, XEvent *e) {
    assert(d == (Display *)fake && w == 77 && !propagate && mask == (SubstructureRedirectMask | SubstructureNotifyMask));
    last = *e; sent++; return 1;
}
int XFlush(Display *d) { assert(d == (Display *)fake); return 0; }
int main(void) {
    LauncherCapabilities c; LauncherAction actions[LAUNCHER_MAX_ACTIONS]; int n;
    assert(palette_action_valid(PALETTE_CUI_DASHBOARD, 9, 1));
    assert(!palette_action_valid(PALETTE_CUI_DASHBOARD, 9, 0));
    assert(palette_action_valid(PALETTE_VIEW_BASE + 8, 9, 0));
    assert(!palette_action_valid(PALETTE_VIEW_BASE + 9, 9, 1));
    assert(!palette_action_valid(-1, 9, 1) && !palette_action_valid(9999, 9, 1));
    assert(!palette_action_valid(PALETTE_VIEW_BASE, 32, 1));
    fake = calloc(1, sizeof *fake); assert(fake); fake->default_screen = 0; fake->screens = &screen; screen.root = 77;
    c = launcher_capabilities((Display *)fake); assert(c.available && c.cui && c.tags == 9);
    n = launcher_actions(c, actions); assert(n == 15 && actions[1].action == PALETTE_CUI_DASHBOARD);
    assert(actions[n-1].action == PALETTE_VIEW_BASE + 8);
    assert(launcher_send_action(PALETTE_VIEW_BASE + 8));
    assert(sent == 1 && last.xclient.message_type == 10 && last.xclient.format == 32 &&
           last.xclient.data.l[0] == DWM_BAR_PALETTE_COMMAND && last.xclient.data.l[1] == PALETTE_VIEW_BASE + 8);
    assert(!launcher_send_action(PALETTE_VIEW_BASE + 9) && sent == 1);
    assert(!launcher_send_action(9999) && sent == 1);
    property[1] = 0; assert(!launcher_send_action(PALETTE_CUI_DASHBOARD) && sent == 1);
    n = launcher_actions(launcher_capabilities((Display *)fake), actions); assert(n == 14);
    property[2] = 31; n = launcher_actions(launcher_capabilities((Display *)fake), actions); assert(n == 36);
    property[2] = 32; assert(!launcher_capabilities((Display *)fake).available);
    property[2] = 0; assert(!launcher_capabilities((Display *)fake).available);
    property[2] = 9; property[0] = 7; assert(!launcher_capabilities((Display *)fake).available);
    property[0] = DWM_PALETTE_VERSION; bad_format = 1; assert(!launcher_capabilities((Display *)fake).available);
    bad_format = 0; has_property = 0; assert(!launcher_send_action(PALETTE_LOCK) && sent == 1);
    assert(closed >= 5); free(fake); puts("palette capabilities and fixed action messages passed"); return 0;
}
