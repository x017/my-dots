/* Persistent, per-monitor desktop dock. A compact shaped X window keeps the
 * rest of the desktop clickable; it never takes keyboard focus. */
#ifndef CUI_BAR_DESKTOP_DOCK_H
#define CUI_BAR_DESKTOP_DOCK_H
#define DESKTOP_DOCK_HEIGHT 80
#define DESKTOP_DOCK_GAP 8
struct DesktopDock {
    Window win, tip; cui_ctx *ui, *tip_ui; DockData data;
    cui_rect hit[11]; cui_id hit_id[11]; int hit_item[11], hit_count, mouse_x, mouse_y, mouse_inside, tip_index;
    int x, y, width, mapped, dirty, page, pressed, press_page, monitor;
    unsigned long generation, press_generation; double settle_until;
};
static int desktop_dock_capacity(int width) {
    int n = (width - 80) / 52 - 1;
    if (n < 1) n = 1;
    if (n > 10) n = 10;
    return n;
}
/* Return None for no action, or a window.  The separate flag opens the full list. */
static Window desktop_dock_component(cui_ctx *ui, DesktopDock *d, int *list) {
    int cap = desktop_dock_capacity(d->width), first, end, i; Window chosen = None;
    int pages = (d->data.count + cap - 1) / cap;
    if (pages < 1) pages = 1;
    if (d->page >= pages) d->page = pages - 1;
    if (d->page < 0) d->page = 0;
    first = d->page * cap; end = first + cap; if (end > d->data.count) end = d->data.count;
    d->hit_count = 0;
    cui_column(ui, .width = CUI_FILL, .height = CUI_FILL, .gap = 0) {
        cui_box(ui, .width = CUI_FILL, .height = CUI_PX(10)) { }
        cui_dock(ui, "desktop-dock", .size = 44, .magnify = 1.2f) {
            if (cui_dock_item(ui, CUI_ICON_GRID_3X3, NULL, .color = CUI_RGB(0x405366), .badge = pages > 1 ? d->data.count : 0)) *list = 1;
            d->hit_id[0] = cui_last_id(ui); d->hit[0] = cui_get_rect(ui, d->hit_id[0]); d->hit_item[0] = -1; d->hit_count = 1;
            if (end > first) cui_dock_separator(ui);
            for (i = first; i < end; i++) {
                DockItem *e = &d->data.items[i];
                if (cui_dock_item(ui, dock_icon(e->class_name), NULL, .running = true,
                    .color = e->urgent ? CUI_RGB(0x784b50) : e->selected ? CUI_RGB(0x426984) : CUI_RGB(0x303b46))) chosen = e->win;
                d->hit_id[d->hit_count] = cui_last_id(ui); d->hit[d->hit_count] = cui_get_rect(ui, d->hit_id[d->hit_count]); d->hit_item[d->hit_count++] = i;
            }
        }
    }
    return chosen;
}
static int desktop_dock_index(Bar *b, Window win) {
    int i; for (i = 0; i < b->panel_count; i++) if (b->panels[i].dock && b->panels[i].dock->win == win) return i;
    return -1;
}
static void desktop_dock_destroy(Bar *b, Panel *p) {
    DesktopDock *d = p->dock; if (!d) return;
    if (d->tip_ui) cui_destroy(d->tip_ui);
    if (d->tip) XDestroyWindow(b->dpy, d->tip);
    if (d->ui) cui_destroy(d->ui);
    if (d->win) XDestroyWindow(b->dpy, d->win);
    free(d); p->dock = NULL;
}
/* Shape just the CUI surface: no surrounding black rectangle or click trap. */
static void desktop_dock_shape(Bar *b, DesktopDock *d, cui_rect r) {
    typedef int (*Query)(Display *, int *, int *);
    typedef void (*Combine)(Display *, Window, int, int, int, Pixmap, int);
    static void *lib; Query query; Combine combine; int ev, err, x, y, w, h, radius; Pixmap mask; GC gc;
    if (!lib) lib = dlopen("libXext.so.6", RTLD_LAZY | RTLD_LOCAL);
    if (!lib) return;
    *(void **)(&query) = dlsym(lib, "XShapeQueryExtension"); *(void **)(&combine) = dlsym(lib, "XShapeCombineMask");
    if (!query || !combine || !query(b->dpy, &ev, &err)) return;
    x = (int)r.x; y = (int)r.y; w = (int)r.w; h = (int)r.h; radius = 26; if (radius > h/2) radius = h/2;
    if (x < 0 || y < 0 || w < 2 || h < 2 || x+w > d->width || y+h > DESKTOP_DOCK_HEIGHT) return;
    if (radius > w/2) radius = w/2;
    mask = XCreatePixmap(b->dpy, d->win, d->width, DESKTOP_DOCK_HEIGHT, 1);
    gc = XCreateGC(b->dpy, mask, 0, NULL); XSetForeground(b->dpy, gc, 0);
    XFillRectangle(b->dpy, mask, gc, 0, 0, d->width, DESKTOP_DOCK_HEIGHT);
    XSetForeground(b->dpy, gc, 1); XFillRectangle(b->dpy, mask, gc, x+radius, y, w-2*radius, h);
    XFillRectangle(b->dpy, mask, gc, x, y+radius, w, h-2*radius);
    XFillArc(b->dpy, mask, gc, x, y, radius*2, radius*2, 0, 360*64);
    XFillArc(b->dpy, mask, gc, x+w-radius*2, y, radius*2, radius*2, 0, 360*64);
    XFillArc(b->dpy, mask, gc, x, y+h-radius*2, radius*2, radius*2, 0, 360*64);
    XFillArc(b->dpy, mask, gc, x+w-radius*2, y+h-radius*2, radius*2, radius*2, 0, 360*64);
    /* Magnified icons can extend above the dock's surface. Include their
     * rounded silhouettes, without turning the empty area into a black box. */
    { int i; for (i=0; i<d->hit_count; i++) {
        cui_rect v=d->hit[i]; int ix=(int)v.x, iy=(int)v.y, iw=(int)v.w, ih=(int)v.h, rr=8;
        if (iw<16 || ih<16 || ix<0 || iy<0 || ix+iw>d->width || iy+ih>DESKTOP_DOCK_HEIGHT) continue;
        XFillRectangle(b->dpy,mask,gc,ix+rr,iy,iw-2*rr,ih);
        XFillRectangle(b->dpy,mask,gc,ix,iy+rr,iw,ih-2*rr);
        XFillArc(b->dpy,mask,gc,ix,iy,rr*2,rr*2,0,360*64);
        XFillArc(b->dpy,mask,gc,ix+iw-2*rr,iy,rr*2,rr*2,0,360*64);
        XFillArc(b->dpy,mask,gc,ix,iy+ih-2*rr,rr*2,rr*2,0,360*64);
        XFillArc(b->dpy,mask,gc,ix+iw-2*rr,iy+ih-2*rr,rr*2,rr*2,0,360*64);
    } }
    combine(b->dpy, d->win, 0, 0, 0, mask, 0); XFreeGC(b->dpy, gc); XFreePixmap(b->dpy, mask);
}
static void desktop_dock_tip(Bar *b, Panel *p, DesktopDock *d) {
    int i, hit = -2, w, x, y; const char *title; XImage *image; cui_renderer_iface iface;
    if (d->mouse_inside) for (i=0; i<d->hit_count; i++) {
        cui_rect r=d->hit[i];
        if (d->mouse_x>=r.x && d->mouse_x<r.x+r.w && d->mouse_y>=r.y && d->mouse_y<r.y+r.h) { hit=d->hit_item[i]; break; }
    }
    if (hit == -2) { if (d->tip) XUnmapWindow(b->dpy,d->tip); d->tip_index=-2; return; }
    if (d->tip && d->tip_index==hit) return;
    title = hit < 0 ? "All windows" : d->data.items[hit].title;
    w = p->width < 300 ? p->width : 300; x = d->x + d->mouse_x - w/2;
    if (x < p->x) x=p->x;
    if (x+w > p->x+p->width) x=p->x+p->width-w;
    y = d->y - 38; if (y < p->y+HEIGHT) return;
    if (!d->tip) {
        XSetWindowAttributes a; a.override_redirect=True; a.background_pixel=BlackPixel(b->dpy,b->screen);
        d->tip=XCreateWindow(b->dpy,b->root,x,y,w,32,0,DefaultDepth(b->dpy,b->screen),InputOutput,DefaultVisual(b->dpy,b->screen),CWOverrideRedirect|CWBackPixel,&a);
        iface=cui_sw_iface(b->renderer); d->tip_ui=cui_create(&(cui_ctx_desc){.renderer=iface,.theme=CUI_THEME_DARK});
        if (!d->tip || !d->tip_ui) { if(d->tip) XDestroyWindow(b->dpy,d->tip); if(d->tip_ui) cui_destroy(d->tip_ui); d->tip=None; d->tip_ui=NULL; return; }
        style(d->tip_ui); cui_set_reduced_motion(d->tip_ui,true); cui_persian_fallback(d->tip_ui);
    }
    image=XCreateImage(b->dpy,DefaultVisual(b->dpy,b->screen),DefaultDepth(b->dpy,b->screen),ZPixmap,0,NULL,w,32,32,0);
    if (!image) return;
    if (image->bits_per_pixel!=32 || image->byte_order!=LSBFirst || image->red_mask!=0xff0000 || image->green_mask!=0xff00 || image->blue_mask!=0xff) { XDestroyImage(image); return; }
    image->data=calloc((size_t)image->bytes_per_line,32); if(!image->data) { XDestroyImage(image); return; }
    cui_set_viewport(d->tip_ui,w,32,1); cui_begin_frame(d->tip_ui,1.0f/60);
    cui_row(d->tip_ui, .width=CUI_FILL, .height=CUI_FILL, .pad=8, .align=CUI_ALIGN_CENTER, .bg=CUI_COLOR_SURFACE_RAISED) {
        cui_text(d->tip_ui,title,.width=CUI_FILL,.size=12,.nowrap=true);
    }
    cui_end_frame(d->tip_ui); cui_sw_render(b->renderer,cui_get_draw_data(d->tip_ui),image->data,w,32,image->bytes_per_line,CUI_SW_BGRA);
    XMoveResizeWindow(b->dpy,d->tip,x,y,w,32); shape_window(b,d->tip,w,32,10);
    XMapRaised(b->dpy,d->tip); XPutImage(b->dpy,d->tip,b->gc,image,0,0,0,0,w,32); XDestroyImage(image); d->tip_index=hit;
}
static int desktop_dock_click_valid(const DesktopDock *d) {
    return !d->pressed || (d->generation == d->press_generation && d->page == d->press_page);
}
static void desktop_dock_draw(Bar *b, int index) {
    Panel *p = &b->panels[index]; DesktopDock *d = p->dock; XImage *image; int list = 0; Window target; cui_rect surface;
    if (!d || !d->mapped) return;
    image = XCreateImage(b->dpy, DefaultVisual(b->dpy,b->screen), DefaultDepth(b->dpy,b->screen), ZPixmap, 0, NULL, d->width, DESKTOP_DOCK_HEIGHT, 32, 0);
    if (!image) return;
    if (image->bits_per_pixel != 32 || image->byte_order != LSBFirst || image->red_mask != 0xff0000 || image->green_mask != 0xff00 || image->blue_mask != 0xff) { XDestroyImage(image); return; }
    image->data = calloc((size_t)image->bytes_per_line, DESKTOP_DOCK_HEIGHT); if (!image->data) { XDestroyImage(image); return; }
    cui_set_viewport(d->ui, d->width, DESKTOP_DOCK_HEIGHT, 1);
    cui_begin_frame(d->ui, 1.0f/60); target = desktop_dock_component(d->ui, d, &list); cui_end_frame(d->ui);
    surface = cui_get_rect(d->ui, cui_make_id(d->ui, "desktop-dock"));
    { int i; for (i=0; i<d->hit_count; i++) d->hit[i]=cui_get_rect(d->ui,d->hit_id[i]); }
    cui_sw_render(b->renderer, cui_get_draw_data(d->ui), image->data, d->width, DESKTOP_DOCK_HEIGHT, image->bytes_per_line, CUI_SW_BGRA);
    desktop_dock_shape(b, d, surface); XPutImage(b->dpy, d->win, b->gc, image, 0, 0, 0, 0, d->width, DESKTOP_DOCK_HEIGHT);
    XDestroyImage(image); d->dirty = 0;
    desktop_dock_tip(b,p,d);
    if (!desktop_dock_click_valid(d)) { target = None; list = 0; }
    if (target) send_command(b, DWM_DOCK_FOCUS_COMMAND, (long)target, p->id);
    if (list) { use_panel(b, index); open_popup(b, 9); use_panel(b, 0); }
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
    if (p->width < 120 || p->height < DESKTOP_DOCK_HEIGHT + HEIGHT + 30) { desktop_dock_destroy(b,p); return; }
    width = p->width < 760 ? p->width : 760; x = p->x + (p->width-width)/2; y = p->y + p->height-DESKTOP_DOCK_HEIGHT-DESKTOP_DOCK_GAP;
    if (!d) {
        static int shape_warning;
        XSetWindowAttributes a; cui_renderer_iface iface;
        if (!desktop_dock_shape_available(b)) {
            if (!shape_warning) { fprintf(stderr,"cui-bar: desktop dock needs the X Shape extension; use Open windows instead\n"); shape_warning=1; }
            return;
        }
        d = calloc(1,sizeof *d); if (!d) return;
        a.override_redirect = True; a.background_pixel = BlackPixel(b->dpy,b->screen);
        a.event_mask = ExposureMask | ButtonPressMask | ButtonReleaseMask | PointerMotionMask | EnterWindowMask | LeaveWindowMask;
        d->win = XCreateWindow(b->dpy,b->root,x,y,width,DESKTOP_DOCK_HEIGHT,0,DefaultDepth(b->dpy,b->screen),InputOutput,DefaultVisual(b->dpy,b->screen),CWOverrideRedirect|CWBackPixel|CWEventMask,&a);
        iface = cui_sw_iface(b->renderer); d->ui = cui_create(&(cui_ctx_desc){.renderer=iface,.theme=CUI_THEME_DARK});
        if (!d->win || !d->ui) { if(d->win) XDestroyWindow(b->dpy,d->win); if(d->ui) cui_destroy(d->ui); free(d); return; }
        style(d->ui); cui_persian_fallback(d->ui); p->dock = d; refresh = 1;
    }
    changed = d->width != width || d->x != x || d->y != y || d->monitor != p->id;
    if (changed) {
        d->width=width; d->x=x; d->y=y; d->monitor=p->id; refresh=1; XMoveResizeWindow(b->dpy,d->win,x,y,width,DESKTOP_DOCK_HEIGHT);
        send_command(b,DWM_DOCK_REGISTER_COMMAND,(long)d->win,p->id); d->dirty=1;
    }
    if (refresh) { dock_load(b,p->id,&d->data); d->generation++; d->dirty=1; d->tip_index=-2; }
    if (p->fullscreen) { if (d->mapped) {
        XUnmapWindow(b->dpy,d->win); if (d->tip) XUnmapWindow(b->dpy,d->tip);
        cui_input_mouse_leave(d->ui); cui_input_focus(d->ui,false);
        d->mapped=0; d->pressed=1; d->generation++; d->mouse_inside=0; d->tip_index=-2;
    } }
    else if (!d->mapped) { d->mapped=1; d->dirty=1; cui_input_focus(d->ui,true); desktop_dock_draw(b,index); d->pressed=0; XMapRaised(b->dpy,d->win); }
}
static void desktop_dock_event(Bar *b, int index, XEvent *e) {
    DesktopDock *d=b->panels[index].dock; if (!d || !d->mapped) return;
    if (e->type==Expose) d->dirty=1;
    else if (e->type==MotionNotify) { d->mouse_inside=1; d->mouse_x=e->xmotion.x; d->mouse_y=e->xmotion.y; cui_input_mouse_move(d->ui,d->mouse_x,d->mouse_y); d->dirty=1; }
    else if (e->type==EnterNotify) { d->mouse_inside=1; d->mouse_x=e->xcrossing.x; d->mouse_y=e->xcrossing.y; cui_input_mouse_move(d->ui,d->mouse_x,d->mouse_y); d->dirty=1; }
    else if (e->type==LeaveNotify) { d->mouse_inside=0; d->settle_until=island_now()+0.5; cui_input_mouse_leave(d->ui); d->dirty=1; }
    else if (e->type==ButtonPress || e->type==ButtonRelease) {
        int down=e->type==ButtonPress, button=e->xbutton.button;
        cui_input_mouse_move(d->ui,e->xbutton.x,e->xbutton.y);
        if (button==Button1) {
            if (down) { d->pressed=1; d->press_generation=d->generation; d->press_page=d->page; }
            cui_input_mouse_button(d->ui,CUI_MOUSE_LEFT,down); desktop_dock_draw(b,index);
            if (!down) d->pressed=0;
        } else if (down && button==Button3) { use_panel(b,index); open_popup(b,9); use_panel(b,0); }
        else if (down && (button==Button4 || button==Button5)) { d->page += button==Button5 ? 1 : -1; d->tip_index=-2; d->dirty=1; }
    }
}
#endif
