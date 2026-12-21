/* Exercise the exporter against compiled synthetic Key/Button arrays. */
#include <X11/Xlib.h>
#include <X11/keysym.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef union { int i; unsigned int ui; float f; const void *v; } Arg;
typedef struct { unsigned int mod; KeySym keysym; void (*func)(const Arg *); const Arg arg; } Key;
typedef struct { unsigned int click, mask, button; void (*func)(const Arg *); const Arg arg; } Button;
enum { ClkClientWin, ClkRootWin };
#define LENGTH(a) (sizeof(a) / sizeof((a)[0]))
#define TAGMASK 511u
#define GAP_RESET 0
#define GAP_TOGGLE 100
#define STUB(name) static void name(const Arg *a) { (void)a; }
STUB(view) STUB(toggleview) STUB(tag) STUB(toggletag) STUB(focusstack) STUB(focusdir)
STUB(focusmon) STUB(tagmon) STUB(movemouse) STUB(resizemouse) STUB(togglefloating) STUB(killclient)
STUB(zoom) STUB(alttab) STUB(setmfact) STUB(setgaps) STUB(setlayout) STUB(dashboardnative)
STUB(dashboardcontrol) STUB(dashboardcui) STUB(applauncher) STUB(displaymodeswitcher) STUB(monitorswitcher) STUB(wallpaperswitcher)
STUB(screenshotmonitor) STUB(screenshotarea) STUB(togglekeyboardgroup) STUB(togglezen) STUB(lockscreen) STUB(spawn) STUB(custom)
static const char *powercmd[] = {"mel", "--power", NULL};
static const char *termcmd[] = {"my\tterminal", NULL};
static const Key keys[] = {
    {Mod1Mask, XK_p, applauncher, {0}},
    {Mod1Mask, XK_q, spawn, {.v = termcmd}},
    {Mod1Mask, XK_m, spawn, {.v = powercmd}},
    {Mod1Mask, XK_1, view, {.ui = 1}},
    {Mod1Mask | ShiftMask, XK_1, tag, {.ui = 1}},
    {Mod1Mask | ControlMask, XK_Tab, view, {.ui = 0}},
    {0, XK_Print, screenshotmonitor, {0}},
    {Mod1Mask, XK_Left, focusdir, {.i = 0}},
    {Mod4Mask, XK_space, custom, {0}},
    {Mod1Mask | ShiftMask, XK_z, togglezen, {0}},
    {Mod1Mask | ControlMask | ShiftMask, XK_d, dashboardcontrol, {0}},
};
static const Button buttons[] = {{ClkClientWin, Mod1Mask, 1, movemouse, {0}}, {ClkRootWin, 0, 3, custom, {0}}};
static Display *dpy = (Display *)1; static Window wmcheckwin = 42;
#define DWM_CUI
#include "../keymap_export.h"
static char captured[DWM_KEYMAP_MAX_BYTES];
Atom XInternAtom(Display *d, const char *name, Bool only) { assert(d == dpy && !only && !strcmp(name, DWM_KEYMAP_PROPERTY)); return 17; }
char *XKeysymToString(KeySym k) {
    switch (k) { case XK_p: return "p"; case XK_q: return "q"; case XK_m: return "m"; case XK_1: return "1";
        case XK_Tab: return "Tab"; case XK_Print: return "Print"; case XK_Left: return "Left"; case XK_space: return "space"; case XK_z: return "z"; case XK_d: return "d"; default: return NULL; }
}
int XChangeProperty(Display *d, Window w, Atom prop, Atom type, int format, int mode, const unsigned char *data, int n) {
    assert(d == dpy && w == 42 && prop == 17 && type == 99 && format == 8 && mode == PropModeReplace);
    assert(n > 0 && (size_t)n < sizeof captured); memcpy(captured, data, (size_t)n); captured[n] = 0; return 0;
}
int main(void) {
    publishkeymap(99);
    assert(strstr(captured, "DWMKEYMAP1\t11\t2\n"));
    assert(strstr(captured, "K\t8\t112\t2\tp\tOpen application launcher\n"));
    assert(strstr(captured, "Launch my terminal\n"));
    assert(strstr(captured, "Open power menu\n"));
    assert(strstr(captured, "View workspace 1\n") && strstr(captured, "Move window to workspace 1\n"));
    assert(strstr(captured, "Previous workspace\n") && strstr(captured, "Screenshot monitor\n"));
    assert(strstr(captured, "Toggle Zen mode\n") && strstr(captured, "Open CUI control center\n"));
    assert(strstr(captured, "Focus window left\n") && strstr(captured, "Custom dwm action\n"));
    assert(strstr(captured, "M\t8\t1\t1\tMouse 1 (window)\tMove window\n"));
    assert(strstr(captured, "Mouse 3 (desktop)\tCustom dwm action\n"));
    puts("compiled keyboard and mouse bindings exported correctly"); return 0;
}
