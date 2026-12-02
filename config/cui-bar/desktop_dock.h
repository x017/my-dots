/* Persistent, per-monitor desktop dock. A compact shaped X window keeps the
 * rest of the desktop clickable; it never takes keyboard focus. */
#ifndef CUI_BAR_DESKTOP_DOCK_H
#define CUI_BAR_DESKTOP_DOCK_H
#define DESKTOP_DOCK_HEIGHT 144
#define DESKTOP_DOCK_GAP 8
struct DesktopDock {
    Window win; cui_ctx *ui; DockData data;
    cui_rect hit[11]; cui_id hit_id[11]; int hit_count, mouse_x, mouse_y, mouse_inside;
    int x, y, width, mapped, dirty, page, pressed, press_page, monitor;
    unsigned long generation, press_generation; double frame_at;
};
static int desktop_dock_capacity(int width) {
    int n = (width - 105) / 58 - 1;
    if (n < 1) n = 1;
    if (n > 10) n = 10;
    return n;
}
/* The gallery's actual dock defaults provide its spring, tooltip and sizing.
 * Class-based icons are a fallback; they are not application-provided icons. */
static cui_color desktop_dock_color(const DockItem *e) {
    const char *icon = dock_icon(e->class_name); cui_color color;
    if (!strcmp(icon, CUI_ICON_GLOBE)) color = CUI_RGB(0x3b82f6);
    else if (!strcmp(icon, CUI_ICON_FOLDER)) color = CUI_RGB(0x0ea5e9);
    else if (!strcmp(icon, CUI_ICON_MUSIC)) color = CUI_RGB(0xec4899);
    else if (!strcmp(icon, CUI_ICON_VIDEO)) color = CUI_RGB(0xef4444);
    else if (!strcmp(icon, CUI_ICON_CODE)) color = CUI_RGB(0x8b5cf6);
    else if (!strcmp(icon, CUI_ICON_TERMINAL)) color = CUI_RGB(0x27272a);
    else color = CUI_RGB(0x4b5563);
    if (e->urgent) return CUI_RGB(0xef4444);
    return e->selected ? color : cui_mix(color, CUI_RGB(0x202124), .18f);
}
/* Return None for no action, or a window. The separate flag opens the list. */
static Window desktop_dock_component(cui_ctx *ui, DesktopDock *d, int *list) {
    int cap = desktop_dock_capacity(d->width), first, end, i; Window chosen = None;
    int pages = (d->data.count + cap - 1) / cap;
    if (pages < 1) pages = 1;
    if (d->page >= pages) d->page = pages - 1;
    if (d->page < 0) d->page = 0;
    first = d->page * cap; end = first + cap; if (end > d->data.count) end = d->data.count;
    d->hit_count = 0;
    /* Leave room above the dock for CUI's magnification and tooltip. */
    cui_column(ui, .width = CUI_FILL, .height = CUI_FILL) {
        cui_box(ui, .width = CUI_FILL, .height = CUI_PX(DESKTOP_DOCK_HEIGHT - 74)) { }
        cui_dock(ui, "desktop-dock") {
            if (cui_dock_item(ui, CUI_ICON_GRID_3X3, "All windows", .badge = pages > 1 ? d->data.count : 0)) *list = 1;
            d->hit_id[0] = cui_last_id(ui); d->hit[0] = cui_get_rect(ui, d->hit_id[0]); d->hit_count = 1;
            if (end > first) cui_dock_separator(ui);
            for (i = first; i < end; i++) {
                DockItem *e = &d->data.items[i];
                if (cui_dock_item(ui, dock_icon(e->class_name), e->title, .running = true,
                                  .color = desktop_dock_color(e))) chosen = e->win;
                d->hit_id[d->hit_count] = cui_last_id(ui); d->hit[d->hit_count] = cui_get_rect(ui, d->hit_id[d->hit_count]); d->hit_count++;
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
    if (d->ui) cui_destroy(d->ui);
    if (d->win) XDestroyWindow(b->dpy, d->win);
    free(d); p->dock = NULL;
}
/* CUI's renderer clears to an opaque background. Convert pixels differing
 * from that background to a 1-bit X Shape mask, so the dock, springing icons,
 * shadows and CUI's own tooltip remain visible without a rectangular window. */
static int desktop_dock_mask(unsigned char *mask, int width, int height,
                             const unsigned char *pixels, int stride, cui_color bg) {
    int x, y, head = 0, tail = 0, bytes = (width + 7) / 8, size = width * height;
    unsigned char *outside = calloc((size_t)size, 1);
    int *queue = malloc((size_t)size * sizeof *queue);
    if (!outside || !queue) { free(outside); free(queue); return 0; }
    memset(mask, 0, (size_t)bytes * height);
    /* Flood only the unchanged background reachable from the viewport edge.
     * Enclosed background-coloured glyphs remain in the shape, so a dark
     * character inside a bright tooltip is not punched out as a hole. */
    for (y = 0; y < height; y++) for (x = 0; x < width; x++) {
        const unsigned char *p = pixels + (size_t)y * stride + x * 4;
        int k = y * width + x;
        if (p[0] != bg.b || p[1] != bg.g || p[2] != bg.r) outside[k] = 1;
        else if (x == 0 || y == 0 || x == width-1 || y == height-1) { outside[k] = 2; queue[tail++] = k; }
    }
    while (head < tail) {
        int k = queue[head++], px = k % width, py = k / width, j;
        int neighbours[4] = {k-1, k+1, k-width, k+width};
        for (j = 0; j < 4; j++) {
            int n = neighbours[j];
            if ((j == 0 && px == 0) || (j == 1 && px == width-1) ||
                (j == 2 && py == 0) || (j == 3 && py == height-1)) continue;
            if (!outside[n]) { outside[n] = 2; queue[tail++] = n; }
        }
    }
    for (y = 0; y < height; y++) for (x = 0; x < width; x++)
        if (outside[y * width + x] != 2) mask[(size_t)y * bytes + x/8] |= (unsigned char)(1u << (x%8));
    free(outside); free(queue); return 1;
}
static void desktop_dock_shape(Bar *b, DesktopDock *d, XImage *image, cui_color bg) {
    typedef void (*Combine)(Display *, Window, int, int, int, Pixmap, int);
    static void *lib; Combine combine; unsigned char *bits; Pixmap mask;
    int stride = (d->width + 7) / 8;
    if (!lib) lib = dlopen("libXext.so.6", RTLD_LAZY | RTLD_LOCAL);
    if (!lib) return;
    *(void **)(&combine) = dlsym(lib, "XShapeCombineMask"); if (!combine) return;
    bits = calloc((size_t)stride, DESKTOP_DOCK_HEIGHT); if (!bits) return;
    if (!desktop_dock_mask(bits, d->width, DESKTOP_DOCK_HEIGHT, (unsigned char *)image->data, image->bytes_per_line, bg)) { free(bits); return; }
    mask = XCreateBitmapFromData(b->dpy, d->win, (char *)bits, d->width, DESKTOP_DOCK_HEIGHT); free(bits);
    if (!mask) return;
    combine(b->dpy, d->win, 0, 0, 0, mask, 0); XFreePixmap(b->dpy, mask);
}
static int desktop_dock_click_valid(const DesktopDock *d) {
    return !d->pressed || (d->generation == d->press_generation && d->page == d->press_page);
}
static void desktop_dock_draw(Bar *b, int index) {
    Panel *p = &b->panels[index]; DesktopDock *d = p->dock; XImage *image; int list = 0; Window target;
    if (!d || !d->mapped) return;
    image = XCreateImage(b->dpy, DefaultVisual(b->dpy,b->screen), DefaultDepth(b->dpy,b->screen), ZPixmap, 0, NULL, d->width, DESKTOP_DOCK_HEIGHT, 32, 0);
    if (!image) return;
    if (image->bits_per_pixel != 32 || image->byte_order != LSBFirst || image->red_mask != 0xff0000 || image->green_mask != 0xff00 || image->blue_mask != 0xff) { XDestroyImage(image); return; }
    image->data = calloc((size_t)image->bytes_per_line, DESKTOP_DOCK_HEIGHT); if (!image->data) { XDestroyImage(image); return; }
    cui_set_viewport(d->ui, d->width, DESKTOP_DOCK_HEIGHT, 1);
    cui_begin_frame(d->ui, frame_delta(&d->frame_at)); target = desktop_dock_component(d->ui, d, &list); cui_end_frame(d->ui);
    { int i; for (i=0; i<d->hit_count; i++) d->hit[i]=cui_get_rect(d->ui,d->hit_id[i]); }
    cui_sw_render(b->renderer, cui_get_draw_data(d->ui), image->data, d->width, DESKTOP_DOCK_HEIGHT, image->bytes_per_line, CUI_SW_BGRA);
    desktop_dock_shape(b, d, image, cui_get_draw_data(d->ui)->clear_color); XPutImage(b->dpy, d->win, b->gc, image, 0, 0, 0, 0, d->width, DESKTOP_DOCK_HEIGHT);
    XDestroyImage(image); d->dirty = 0;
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
    if (refresh) { dock_load(b,p->id,&d->data); d->generation++; d->dirty=1; }
    if (p->fullscreen) { if (d->mapped) {
        XUnmapWindow(b->dpy,d->win);
        cui_input_mouse_leave(d->ui); cui_input_focus(d->ui,false);
        d->mapped=0; d->pressed=1; d->generation++; d->mouse_inside=0;
    } }
    else if (!d->mapped) { d->mapped=1; d->dirty=1; cui_input_focus(d->ui,true); desktop_dock_draw(b,index); d->pressed=0; XMapRaised(b->dpy,d->win); }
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
