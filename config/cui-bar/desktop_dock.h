/* Persistent, per-monitor desktop dock. A compact shaped X window keeps the
 * rest of the desktop clickable; it never takes keyboard focus. */
#ifndef CUI_BAR_DESKTOP_DOCK_H
#define CUI_BAR_DESKTOP_DOCK_H
#include "window_icon.h"
#include "dock_apps.h"
#define DESKTOP_DOCK_HEIGHT 144
#define DESKTOP_DOCK_GAP 8
typedef struct { Window win; cui_texture texture; int width, height; } DesktopIcon;
struct DesktopDock {
    Window win, input; GC gc; Colormap colormap; Visual *visual; int depth, argb;
    cui_ctx *ui; DockData data;
    cui_rect hit[11], surface; cui_id hit_id[11]; int hit_count, mouse_x, mouse_y, mouse_inside;
    DesktopIcon icons[DWM_DOCK_MAX_WINDOWS]; int icon_count;
    DockPin pins[DOCK_MAX_PINS]; int pin_count, launch_index;
    int x, y, width, mapped, dirty, page, pressed, press_page, monitor;
    unsigned long generation, press_generation; double frame_at;
};
static int desktop_dock_capacity(int width) {
    int n = (width - 32 + 8) / 56;
    if (n < 1) n = 1;
    if (n > 10) n = 10;
    return n;
}
/* Use the application's EWMH icon without recoloring or adding a tile. */
static void desktop_icon_load(Bar *b, DesktopDock *d, DesktopIcon *icon) {
    Atom type = None; int format = 0, w = 0, h = 0; unsigned long n = 0, left = 0;
    unsigned char *property = NULL, *rgba = NULL;
    if (XGetWindowProperty(b->dpy, icon->win, b->dock_icon_atom, 0, WINDOW_ICON_PROPERTY_LONGS,
                           False, XA_CARDINAL, &type, &format, &n, &left, &property) == Success &&
        property && type == XA_CARDINAL && format == 32 && !left)
        rgba = window_icon_rgba((const unsigned long *)property, n, &w, &h);
    if (property) XFree(property);
    if (rgba) { icon->texture = cui_image_create(d->ui, w, h, rgba); icon->width = w; icon->height = h; free(rgba); }
}
/* Do not remove another monitor's subscription if a window just moved. */
static void desktop_icon_unwatch(Bar *b, DesktopDock *owner, Window win) {
    int p, i;
    for (p = 0; p < b->panel_count; p++) {
        DesktopDock *other = b->panels[p].dock;
        if (!other || other == owner) continue;
        for (i = 0; i < other->icon_count; i++) if (other->icons[i].win == win) return;
    }
    XSelectInput(b->dpy, win, NoEventMask);
}
static void desktop_icons_sync(Bar *b, DesktopDock *d) {
    DesktopIcon next[DWM_DOCK_MAX_WINDOWS] = {{0}}; int i, j;
    for (i = 0; i < d->data.count; i++) {
        Window w = d->data.items[i].win;
        for (j = 0; j < d->icon_count && d->icons[j].win != w; j++);
        if (j < d->icon_count) { next[i] = d->icons[j]; d->icons[j].win = None; }
        else { next[i].win = w; XSelectInput(b->dpy, w, PropertyChangeMask); desktop_icon_load(b, d, &next[i]); }
    }
    for (j = 0; j < d->icon_count; j++) if (d->icons[j].win) {
        desktop_icon_unwatch(b, d, d->icons[j].win);
        if (d->icons[j].texture) cui_image_destroy(d->ui, d->icons[j].texture);
    }
    memcpy(d->icons, next, sizeof next); d->icon_count = d->data.count;
}
static void desktop_dock_icon_changed(Bar *b, int index, Window win) {
    DesktopDock *d = b->panels[index].dock; int i;
    if (!d) return;
    for (i = 0; i < d->icon_count; i++) if (d->icons[i].win == win) {
        if (d->icons[i].texture) cui_image_destroy(d->ui, d->icons[i].texture);
        d->icons[i].texture = 0; d->icons[i].width = d->icons[i].height = 0;
        desktop_icon_load(b, d, &d->icons[i]); d->dirty = 1; return;
    }
}
/* CUI owns dock layout, spring animation, tooltips and click handling. The
 * pinned CUI extension adds support for application image icons. */
static Window desktop_dock_component(cui_ctx *ui, DesktopDock *d) {
    struct { int pin, window; } entries[DWM_DOCK_MAX_WINDOWS + DOCK_MAX_PINS];
    int used[DWM_DOCK_MAX_WINDOWS] = {0}, count=0, cap=desktop_dock_capacity(d->width), first, end, i, j, pages;
    Window chosen=None; d->launch_index=-1;
    for (i=0;i<d->pin_count;i++) {
        int match=-1;
        for (j=0;j<d->data.count;j++) if (!used[j] && dock_pin_matches(&d->pins[i].app,d->data.items[j].class_name)) { match=j; break; }
        entries[count].pin=i; entries[count++].window=match;
        if(match>=0) used[match]=1;
    }
    for (i=0;i<d->data.count;i++) if(!used[i]) { entries[count].pin=-1; entries[count++].window=i; }
    pages=(count+cap-1)/cap; if(pages<1) pages=1;
    if(d->page>=pages) d->page=pages-1;
    if(d->page<0) d->page=0;
    first=d->page*cap; end=first+cap; if(end>count) end=count;
    d->hit_count=0;
    cui_column(ui, .width = CUI_FILL, .height = CUI_FILL) {
        cui_box(ui, .width = CUI_FILL, .height = CUI_PX(DESKTOP_DOCK_HEIGHT - 74)) { }
        if (count) cui_dock(ui, "desktop-dock") {
            for (i=first;i<end;i++) {
                int pin=entries[i].pin, win=entries[i].window;
                DockItem *e=win>=0 ? &d->data.items[win] : NULL;
                DesktopIcon *icon=e && win<d->icon_count && d->icons[win].win==e->win ? &d->icons[win] : NULL;
                DockPin *p=pin>=0 ? &d->pins[pin] : NULL;
                cui_texture texture=icon && icon->texture ? icon->texture : p ? p->texture : 0;
                int iw=icon && icon->texture ? icon->width : p ? p->width : 0;
                int ih=icon && icon->texture ? icon->height : p ? p->height : 0;
                const char *label=e ? e->title : p->app.name;
                const char *glyph=dock_icon(e ? e->class_name : p->app.binary);
                if (!strcmp(glyph, CUI_ICON_GRID_3X3)) glyph=CUI_ICON_SQUARE;
                if(cui_dock_item(ui, glyph, label, .plain=true, .running=e!=NULL,
                                 .image=texture, .image_width=iw, .image_height=ih)) {
                    if(e) chosen=e->win; else d->launch_index=pin;
                }
                d->hit_id[d->hit_count]=cui_last_id(ui); d->hit_count++;
            }
        }
    }
    return chosen;
}
static void desktop_dock_set_reserve(Bar *b, int enabled) {
    int i; b->dock_reserve = !!enabled;
    for (i = 0; i < b->panel_count; i++) if (b->panels[i].dock)
        send_command(b, enabled ? DWM_DOCK_REGISTER_COMMAND : DWM_DOCK_UNRESERVE_COMMAND,
                     (long)b->panels[i].dock->win, b->panels[i].id);
}
static int desktop_dock_index(Bar *b, Window win) {
    int i; for (i = 0; i < b->panel_count; i++) if (b->panels[i].dock && (b->panels[i].dock->win == win || b->panels[i].dock->input == win)) return i;
    return -1;
}
static void desktop_dock_destroy(Bar *b, Panel *p) {
    DesktopDock *d = p->dock; if (!d) return;
    if (d->ui) {
        int i; for (i = 0; i < d->icon_count; i++) {
            desktop_icon_unwatch(b, d, d->icons[i].win);
            if (d->icons[i].texture) cui_image_destroy(d->ui, d->icons[i].texture);
        }
        for (i = 0; i < d->pin_count; i++) if (d->pins[i].texture) cui_image_destroy(d->ui, d->pins[i].texture);
        cui_destroy(d->ui);
    }
    if (d->input) XDestroyWindow(b->dpy, d->input);
    if (d->gc) XFreeGC(b->dpy, d->gc);
    if (d->win) XDestroyWindow(b->dpy, d->win);
    if (d->colormap) XFreeColormap(b->dpy, d->colormap);
    free(d); p->dock = NULL;
}
/* CUI's software renderer clears to opaque. Render against black and white
 * to recover coverage and premultiplied color, instead of confusing dark icon
 * pixels or enclosed transparent holes with a dark dock background. */
static void desktop_dock_alpha(unsigned char *black, const unsigned char *white, int width, int height, int stride, int argb) {
    int x, y, c;
    for (y = 0; y < height; y++) for (x = 0; x < width; x++) {
        unsigned char *p = black + (size_t)y * stride + 4*x;
        const unsigned char *q = white + (size_t)y * stride + 4*x;
        int diff = 0, alpha;
        for (c = 0; c < 3; c++) { int delta = (int)q[c] - p[c]; diff += delta < 0 ? 0 : delta; }
        alpha = 255 - (diff + 1) / 3;
        if (alpha < 0) alpha = 0;
        if (alpha > 255) alpha = 255;
        if (!argb && alpha) for (c = 0; c < 3; c++) {
            int v = ((int)p[c] * 255 + alpha / 2) / alpha; p[c] = v > 255 ? 255 : v;
        }
        p[3] = (unsigned char)alpha;
    }
}
static int desktop_dock_mask(unsigned char *mask, int width, int height,
                             const unsigned char *pixels, int stride, int threshold) {
    int x, y, bytes = (width + 7) / 8;
    memset(mask, 0, (size_t)bytes * height);
    for (y = 0; y < height; y++) for (x = 0; x < width; x++)
        if (pixels[(size_t)y * stride + 4*x + 3] >= threshold)
            mask[(size_t)y * bytes + x/8] |= (unsigned char)(1u << (x%8));
    return 1;
}
static void desktop_dock_input_mask(unsigned char *bits, int width, int height, const cui_rect *hit, int count) {
    int i, x, y, stride=(width+7)/8;
    memset(bits, 0, (size_t)stride * height);
    for (i=0; i<count; i++) {
        int x0=(int)floorf(hit[i].x), x1=(int)ceilf(hit[i].x+hit[i].w);
        int y0=(int)floorf(hit[i].y), y1=(int)ceilf(hit[i].y+hit[i].h);
        if (x0<0) x0=0;
        if (y0<0) y0=0;
        if (x1>width) x1=width;
        if (y1>height) y1=height;
        for(y=y0;y<y1;y++) for(x=x0;x<x1;x++) bits[(size_t)y*stride+x/8] |= 1u<<(x%8);
    }
}
/* Include the visible CUI panel in the pointer target as well as each icon.
 * Use its rendered alpha so its rounded corners remain click-through. */
static void desktop_dock_input_surface(unsigned char *bits, int width, int height,
                                       const unsigned char *pixels, int stride,
                                       cui_rect surface, int threshold) {
    int x, y, x0=(int)floorf(surface.x), x1=(int)ceilf(surface.x+surface.w);
    int y0=(int)floorf(surface.y), y1=(int)ceilf(surface.y+surface.h), bytes=(width+7)/8;
    if (x0<0) x0=0;
    if (y0<0) y0=0;
    if (x1>width) x1=width;
    if (y1>height) y1=height;
    for (y=y0;y<y1;y++) for (x=x0;x<x1;x++)
        if (pixels[(size_t)y*stride+4*x+3]>=threshold)
            bits[(size_t)y*bytes+x/8] |= (unsigned char)(1u<<(x%8));
}
static int desktop_dock_shape(Bar *b, DesktopDock *d, XImage *image) {
    typedef void (*Combine)(Display *, Window, int, int, int, Pixmap, int);
    static void *lib; Combine combine; unsigned char *bits; Pixmap mask;
    int stride = (d->width + 7) / 8;
    if (!lib) lib = dlopen("libXext.so.6", RTLD_LAZY | RTLD_LOCAL);
    if (!lib) return 0;
    *(void **)(&combine) = dlsym(lib, "XShapeCombineMask"); if (!combine) return 0;
    bits = calloc((size_t)stride, DESKTOP_DOCK_HEIGHT); if (!bits) return 0;
    desktop_dock_mask(bits, d->width, DESKTOP_DOCK_HEIGHT, (unsigned char *)image->data, image->bytes_per_line, d->argb ? 8 : 128);
    mask = XCreateBitmapFromData(b->dpy, d->win, (char *)bits, d->width, DESKTOP_DOCK_HEIGHT); free(bits);
    if (!mask) return 0;
    combine(b->dpy, d->win, 0, 0, 0, mask, 0); XFreePixmap(b->dpy, mask);
    /* A separate InputOnly window covers icon hit boxes and the visible panel. */
    bits = calloc((size_t)stride, DESKTOP_DOCK_HEIGHT); if (!bits) return 0;
    desktop_dock_input_mask(bits, d->width, DESKTOP_DOCK_HEIGHT, d->hit, d->hit_count);
    desktop_dock_input_surface(bits, d->width, DESKTOP_DOCK_HEIGHT,
                               (unsigned char *)image->data, image->bytes_per_line,
                               d->surface, d->argb ? 8 : 128);
    mask = XCreateBitmapFromData(b->dpy, d->input, (char *)bits, d->width, DESKTOP_DOCK_HEIGHT); free(bits);
    if (!mask) return 0;
    combine(b->dpy, d->input, 0, 0, 0, mask, 0); XFreePixmap(b->dpy, mask);
    return 1;
}
static int desktop_dock_click_valid(const DesktopDock *d) {
    return !d->pressed || (d->generation == d->press_generation && d->page == d->press_page);
}
static void desktop_dock_draw(Bar *b, int index) {
    Panel *p = &b->panels[index]; DesktopDock *d = p->dock; XImage *image; Window target;
    unsigned char *white; cui_draw_data dd;
    if (!d || !d->mapped) return;
    image = XCreateImage(b->dpy, d->visual, d->depth, ZPixmap, 0, NULL, d->width, DESKTOP_DOCK_HEIGHT, 32, 0);
    if (!image) return;
    if (image->bits_per_pixel != 32 || image->byte_order != LSBFirst || image->red_mask != 0xff0000 || image->green_mask != 0xff00 || image->blue_mask != 0xff) { XDestroyImage(image); return; }
    image->data = calloc((size_t)image->bytes_per_line, DESKTOP_DOCK_HEIGHT); if (!image->data) { XDestroyImage(image); return; }
    cui_set_viewport(d->ui, d->width, DESKTOP_DOCK_HEIGHT, 1);
    cui_begin_frame(d->ui, frame_delta(&d->frame_at)); target = desktop_dock_component(d->ui, d); cui_end_frame(d->ui);
    { int i; for (i=0; i<d->hit_count; i++) d->hit[i]=cui_get_rect(d->ui,d->hit_id[i]); }
    d->surface = d->hit_count ? cui_get_rect(d->ui,cui_make_id(d->ui,"desktop-dock")) : (cui_rect){0};
    white = malloc((size_t)image->bytes_per_line * DESKTOP_DOCK_HEIGHT);
    if (!white) { XDestroyImage(image); return; }
    dd = *cui_get_draw_data(d->ui); dd.clear_color = CUI_RGB(0);
    cui_sw_render(b->renderer, &dd, image->data, d->width, DESKTOP_DOCK_HEIGHT, image->bytes_per_line, CUI_SW_BGRA);
    dd.clear_color = CUI_RGB(0xffffff);
    cui_sw_render(b->renderer, &dd, white, d->width, DESKTOP_DOCK_HEIGHT, image->bytes_per_line, CUI_SW_BGRA);
    desktop_dock_alpha((unsigned char *)image->data, white, d->width, DESKTOP_DOCK_HEIGHT, image->bytes_per_line, d->argb);
    free(white);
    if (!desktop_dock_shape(b, d, image)) { XDestroyImage(image); XUnmapWindow(b->dpy,d->win); XUnmapWindow(b->dpy,d->input); d->mapped=0; return; }
    XPutImage(b->dpy, d->win, d->gc, image, 0, 0, 0, 0, d->width, DESKTOP_DOCK_HEIGHT);
    XDestroyImage(image); d->dirty = 0;
    if (!desktop_dock_click_valid(d)) { target = None; d->launch_index = -1; }
    if (d->launch_index >= 0 && d->launch_index < d->pin_count) dock_pin_launch(&d->pins[d->launch_index].app);
    if (target) send_command(b, DWM_DOCK_FOCUS_COMMAND, (long)target, p->id);
}
static int desktop_dock_shape_available(Bar *b) {
    typedef int (*Query)(Display *, int *, int *);
    static void *lib; Query query; int ev, err;
    if (!lib) lib=dlopen("libXext.so.6",RTLD_LAZY|RTLD_LOCAL);
    if (!lib) return 0;
    *(void **)(&query)=dlsym(lib,"XShapeQueryExtension");
    return query && dlsym(lib,"XShapeCombineMask") && query(b->dpy,&ev,&err);
}
static void desktop_dock_sync(Bar *b, int index, int refresh) {
    Panel *p = &b->panels[index]; DesktopDock *d = p->dock; int width, x, y, changed;
    if (!b->dock_enabled || p->width < 120 || p->height < DESKTOP_DOCK_HEIGHT + HEIGHT + 30) { desktop_dock_destroy(b,p); return; }
    width = p->width < 760 ? p->width : 760; x = p->x + (p->width-width)/2; y = p->y + p->height-DESKTOP_DOCK_HEIGHT-DESKTOP_DOCK_GAP;
    if (!d) {
        static int shape_warning;
        XSetWindowAttributes a; cui_renderer_iface iface;
        if (!desktop_dock_shape_available(b)) {
            if (!shape_warning) { fprintf(stderr,"cui-bar: desktop dock needs the X Shape extension; use Open windows instead\n"); shape_warning=1; }
            return;
        }
        d = calloc(1,sizeof *d); if (!d) return;
        {
            XVisualInfo info; char selection[32]; Atom compositor;
            snprintf(selection, sizeof selection, "_NET_WM_CM_S%d", b->screen);
            compositor = XInternAtom(b->dpy, selection, False);
            d->visual = DefaultVisual(b->dpy,b->screen); d->depth = DefaultDepth(b->dpy,b->screen);
            if (XGetSelectionOwner(b->dpy, compositor) && XMatchVisualInfo(b->dpy,b->screen,32,TrueColor,&info) &&
                info.red_mask == 0xff0000 && info.green_mask == 0xff00 && info.blue_mask == 0xff) {
                d->visual = info.visual; d->depth = 32; d->argb = 1;
                d->colormap = XCreateColormap(b->dpy,b->root,d->visual,AllocNone);
            }
        }
        a.override_redirect = True; a.background_pixel = 0; a.border_pixel = 0;
        a.colormap = d->colormap;
        a.event_mask = ExposureMask | ButtonPressMask | ButtonReleaseMask | PointerMotionMask | EnterWindowMask | LeaveWindowMask;
        d->win = XCreateWindow(b->dpy,b->root,x,y,width,DESKTOP_DOCK_HEIGHT,0,d->depth,InputOutput,d->visual,
                               CWOverrideRedirect|CWBackPixel|CWBorderPixel|CWEventMask|(d->colormap ? CWColormap : 0),&a);
        if (d->win) d->input = XCreateWindow(b->dpy,b->root,x,y,width,DESKTOP_DOCK_HEIGHT,0,0,InputOnly,CopyFromParent,
                                             CWOverrideRedirect|CWEventMask,&a);
        if (d->win) d->gc = XCreateGC(b->dpy,d->win,0,NULL);
        iface = cui_sw_iface(b->renderer); d->ui = cui_create(&(cui_ctx_desc){.renderer=iface,.theme=CUI_THEME_DARK});
        if (!d->win || !d->input || !d->gc || !d->ui) { if(d->input) XDestroyWindow(b->dpy,d->input); if(d->gc) XFreeGC(b->dpy,d->gc); if(d->win) XDestroyWindow(b->dpy,d->win); if(d->colormap) XFreeColormap(b->dpy,d->colormap); if(d->ui) cui_destroy(d->ui); free(d); return; }
        style(d->ui); ui_fonts_setup_override(d->ui, getenv("CUI_BAR_FONT"));
        d->pin_count = dock_pins_load(d->ui,d->pins); p->dock = d; refresh = 1;
    }
    changed = d->width != width || d->x != x || d->y != y || d->monitor != p->id;
    if (changed) {
        d->width=width; d->x=x; d->y=y; d->monitor=p->id; refresh=1; XMoveResizeWindow(b->dpy,d->win,x,y,width,DESKTOP_DOCK_HEIGHT); XMoveResizeWindow(b->dpy,d->input,x,y,width,DESKTOP_DOCK_HEIGHT);
        if (b->dock_reserve) send_command(b,DWM_DOCK_REGISTER_COMMAND,(long)d->win,p->id);
        d->dirty=1;
    }
    if (refresh) { dock_load(b,p->id,&d->data); desktop_icons_sync(b,d); d->generation++; d->dirty=1; }
    if (p->fullscreen) { if (d->mapped) {
        XUnmapWindow(b->dpy,d->win); XUnmapWindow(b->dpy,d->input);
        cui_input_mouse_leave(d->ui); cui_input_focus(d->ui,false);
        d->mapped=0; d->pressed=1; d->generation++; d->mouse_inside=0;
    } }
    else if (!d->mapped) { d->mapped=1; d->dirty=1; cui_input_focus(d->ui,true); desktop_dock_draw(b,index); d->pressed=0; if (d->mapped) { XMapRaised(b->dpy,d->win); XMapRaised(b->dpy,d->input); } }
}
static void desktop_dock_set_enabled(Bar *b, int enabled) {
    int i; b->dock_enabled = !!enabled;
    if (!enabled) for (i = 0; i < b->panel_count; i++) if (b->panels[i].dock) {
        send_command(b, DWM_DOCK_UNRESERVE_COMMAND, (long)b->panels[i].dock->win, b->panels[i].id);
        desktop_dock_destroy(b, &b->panels[i]);
    }
    if (enabled) for (i = 0; i < b->panel_count; i++) desktop_dock_sync(b, i, 1);
}
static void desktop_dock_event(Bar *b, int index, XEvent *e) {
    DesktopDock *d=b->panels[index].dock; if (!d || !d->mapped) return;
    if (e->type==Expose) d->dirty=1;
    else if (e->type==MotionNotify) { d->mouse_inside=1; d->mouse_x=e->xmotion.x; d->mouse_y=e->xmotion.y; cui_input_mouse_move(d->ui,d->mouse_x,d->mouse_y); d->dirty=1; }
    else if (e->type==EnterNotify) { d->mouse_inside=1; d->mouse_x=e->xcrossing.x; d->mouse_y=e->xcrossing.y; cui_input_mouse_move(d->ui,d->mouse_x,d->mouse_y); d->dirty=1; }
    else if (e->type==LeaveNotify) { d->mouse_inside=0; cui_input_mouse_leave(d->ui); d->dirty=1; }
    else if (e->type==ButtonPress || e->type==ButtonRelease) {
        int down=e->type==ButtonPress, button=e->xbutton.button;
        cui_input_mouse_move(d->ui,e->xbutton.x,e->xbutton.y);
        if (button==Button1) {
            if (down) { d->pressed=1; d->press_generation=d->generation; d->press_page=d->page; }
            cui_input_mouse_button(d->ui,CUI_MOUSE_LEFT,down); desktop_dock_draw(b,index);
            if (!down) d->pressed=0;
        } else if (down && button==Button3) { use_panel(b,index); open_popup(b,9); use_panel(b,0); }
        else if (down && (button==Button4 || button==Button5)) { d->page += button==Button5 ? 1 : -1; d->dirty=1; }
    }
}
#endif
