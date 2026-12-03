#define main cui_bar_program_main
#include "../bar.c"
#undef main
#include <assert.h>
static XClientMessageEvent events[8]; static int count;
Status XSendEvent(Display *d, Window w, Bool propagate, long mask, XEvent *event) {
    (void)d; (void)propagate; assert(w==8 && mask==(SubstructureRedirectMask|SubstructureNotifyMask));
    events[count++]=event->xclient; return 1;
}
int XFlush(Display *d) { (void)d; return 0; }
int main(void) {
    Bar *b=calloc(1,sizeof *b); DesktopDock *a=calloc(1,sizeof *a), *c=calloc(1,sizeof *c);
    assert(b && a && c); b->dpy=(Display*)1; b->root=8; b->command_atom=9; b->panel_count=2;
    b->panels[0].id=4; b->panels[0].dock=a; a->win=111;
    b->panels[1].id=7; b->panels[1].dock=c; c->win=222;
    desktop_dock_set_reserve(b,0); assert(!b->dock_reserve && count==2);
    assert(events[0].data.l[0]==DWM_DOCK_UNRESERVE_COMMAND && events[0].data.l[1]==111 && events[0].data.l[2]==4);
    assert(events[1].data.l[0]==DWM_DOCK_UNRESERVE_COMMAND && events[1].data.l[1]==222 && events[1].data.l[2]==7);
    desktop_dock_set_reserve(b,1); assert(b->dock_reserve && count==4);
    assert(events[2].data.l[0]==DWM_DOCK_REGISTER_COMMAND && events[2].data.l[1]==111);
    assert(events[3].data.l[0]==DWM_DOCK_REGISTER_COMMAND && events[3].data.l[1]==222);
    free(a); free(c); free(b); puts("dock space commands sent to each monitor"); return 0;
}
