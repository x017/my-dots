#define main cui_bar_program_main
#include "../bar.c"
#undef main
#include <assert.h>
static int reads, subscriptions, unsubscribes, changes, truncated;
int XSelectInput(Display *display, Window window, long mask) {
    (void)display; assert(window == 10 || window == 11); if (mask == PropertyChangeMask) subscriptions++; else { assert(mask == NoEventMask); unsubscribes++; } return Success;
}
int XGetWindowProperty(Display *display, Window window, Atom property, long offset, long length, Bool del, Atom requested,
                       Atom *type, int *format, unsigned long *n, unsigned long *left, unsigned char **data) {
    unsigned long *p; (void)display; (void)offset; (void)del;
    assert((window==10 || window==11) && property==77 && requested==XA_CARDINAL && length==WINDOW_ICON_PROPERTY_LONGS);
    reads++; *type=XA_CARDINAL; *format=32; *n=6; *left=truncated ? 1 : 0;
    p=calloc(6,sizeof *p); assert(p); p[0]=2; p[1]=2; p[2]=changes ? 0xff00ff00 : 0xffff0000; p[3]=p[4]=p[5]=p[2];
    *data=(unsigned char *)p; return Success;
}
int XFree(void *data) { free(data); return 0; }
int main(void) {
    Bar *b=calloc(1,sizeof *b); DesktopDock *d=calloc(1,sizeof *d); cui_sw_renderer *r=cui_sw_create();
    cui_ctx *ui=cui_create(&(cui_ctx_desc){.renderer=cui_sw_iface(r),.theme=CUI_THEME_DARK});
    cui_texture first; assert(b && d && r && ui); b->dpy=(Display *)1; b->dock_icon_atom=77; b->panels[0].dock=d; d->ui=ui;
    d->data.count=1; d->data.items[0].win=10;
    desktop_icons_sync(b,d); assert(reads==1 && subscriptions==1 && d->icons[0].texture && d->icons[0].width==2);
    first=d->icons[0].texture; desktop_icons_sync(b,d); assert(reads==1 && d->icons[0].texture==first);
    changes=1; desktop_dock_icon_changed(b,0,10); assert(reads==2 && d->dirty && d->icons[0].texture);
    desktop_dock_icon_changed(b,0,99); assert(reads==2);
    d->data.items[0].win=11; truncated=1; desktop_icons_sync(b,d);
    assert(reads==3 && subscriptions==2 && unsubscribes==1 && !d->icons[0].texture);
    d->data.count=0; desktop_icons_sync(b,d); assert(d->icon_count==0 && unsubscribes==2);
    { /* A monitor move must not cancel the new monitor's property watch. */
        DesktopDock *other=calloc(1,sizeof *other); assert(other);
        b->panel_count=2; b->panels[1].dock=other;
        other->icon_count=1; other->icons[0].win=10;
        desktop_icon_unwatch(b,d,10); assert(unsubscribes==2);
        other->icon_count=0; desktop_icon_unwatch(b,d,10); assert(unsubscribes==3);
        free(other);
    }
    cui_destroy(ui); cui_sw_destroy(r); free(d); free(b);
    puts("window icon fetching, cache, update and truncated property handling passed"); return 0;
}
