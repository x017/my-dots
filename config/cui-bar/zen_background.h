/* Reversible, input-transparent Zen background. The user's root pixmap and
 * wallpaper files are never modified. dwm keeps these windows below clients. */
#ifndef CUI_BAR_ZEN_BACKGROUND_H
#define CUI_BAR_ZEN_BACKGROUND_H

static int zen_background_shape(Display *dpy, Window win) {
    typedef int (*QueryExtension)(Display *, int *, int *);
    typedef int (*QueryVersion)(Display *, int *, int *);
    typedef void (*CombineRectangles)(Display *, Window, int, int, int, XRectangle *, int, int, int);
    static void *lib; QueryExtension query; QueryVersion version; CombineRectangles combine;
    int event, error, major, minor;
    if (!lib) lib = dlopen("libXext.so.6", RTLD_LAZY | RTLD_LOCAL);
    if (!lib) return 0;
    *(void **)(&query) = dlsym(lib, "XShapeQueryExtension");
    *(void **)(&version) = dlsym(lib, "XShapeQueryVersion");
    *(void **)(&combine) = dlsym(lib, "XShapeCombineRectangles");
    if (!query || !version || !combine || !query(dpy, &event, &error) ||
        !version(dpy, &major, &minor) || major < 1 || (major == 1 && minor < 1)) return 0;
    /* Empty ShapeInput: desktop clicks reach the root, not this window. */
    combine(dpy, win, 2 /* ShapeInput */, 0, 0, NULL, 0, 0 /* ShapeSet */, 0 /* Unsorted */);
    return 1;
}
#ifndef ZEN_BACKGROUND_SHAPE
#define ZEN_BACKGROUND_SHAPE(dpy, win) zen_background_shape((dpy), (win))
#endif
/* Keep the composition proportional on laptops and larger monitors, but avoid
 * allocating a monitor-sized image just to paint the centered clock. */
typedef struct { float pitch, date_pitch, gap; int width, height, show_date; } ZenClockLayout;
static ZenClockLayout zen_clock_layout(int width, int height) {
    ZenClockLayout l = {0};
    float horizontal = (width - 40) * 0.64f / 29.0f;
    float vertical = (height - 40) * 0.35f / 10.0f;
    l.pitch = horizontal < vertical ? horizontal : vertical;
    if (l.pitch > 18) l.pitch = 18;
    if (l.pitch < 1.5f) l.pitch = 1.5f;
    l.show_date = l.pitch >= 4.0f;
    if (l.show_date) {
        l.date_pitch = l.pitch * 0.24f;
        if (l.date_pitch < 1.5f) l.date_pitch = 1.5f;
        l.gap = l.pitch * 1.1f;
    }
    l.width = (int)ceilf(29 * l.pitch) + 4;
    l.height = (int)ceilf(7 * l.pitch + l.gap + 7 * l.date_pitch) + 8;
    return l;
}
static void zen_clock_frame(cui_ctx *ui, const char *clock, const char *date, ZenClockLayout l) {
    cui_set_viewport(ui, l.width, l.height, 1);
    cui_begin_frame(ui, 1.0f / 60);
    /* No frame or card: the dot-matrix is the focal point on the plain desktop. */
    cui_column(ui, .width = CUI_FILL, .height = CUI_FILL, .align = CUI_ALIGN_CENTER,
               .justify = CUI_JUSTIFY_CENTER, .gap = l.gap, .bg = CUI_RGB(0x0e0e0e)) {
        cui_dot_display(ui, clock, .pitch = l.pitch, .color = CUI_RGB(0xe0e0e0));
        if (l.show_date && date && date[0])
            cui_dot_display(ui, date, .pitch = l.date_pitch, .color = CUI_RGB(0xb0b0b0), .no_dim = true);
    }
    cui_end_frame(ui);
}
static int zen_background_draw(Bar *b, Panel *p) {
    XImage *image; ZenClockLayout l; int width, height, x, y;
    if (!p->zen_bg || !b->zen_clock_ui || p->bg_width < 50 || p->bg_height < 50) return 0;
    l = zen_clock_layout(p->bg_width, p->bg_height);
    width = l.width; height = l.height;
    if (width > p->bg_width || height > p->bg_height) return 0;
    image = XCreateImage(b->dpy, DefaultVisual(b->dpy, b->screen), DefaultDepth(b->dpy, b->screen),
                         ZPixmap, 0, NULL, width, height, 32, 0);
    if (!image) return 0;
    if (image->bits_per_pixel != 32 || image->byte_order != LSBFirst || image->red_mask != 0xff0000 ||
        image->green_mask != 0xff00 || image->blue_mask != 0xff) { XDestroyImage(image); return 0; }
    image->data = calloc((size_t)image->bytes_per_line, (size_t)height);
    if (!image->data) { XDestroyImage(image); return 0; }
    zen_clock_frame(b->zen_clock_ui, b->clock, b->date, l);
    cui_sw_render(b->renderer, cui_get_draw_data(b->zen_clock_ui), image->data, width, height, image->bytes_per_line, CUI_SW_BGRA);
    x = (p->bg_width - width) / 2; y = (p->bg_height - height) / 2;
    XClearWindow(b->dpy, p->zen_bg);
    XPutImage(b->dpy, p->zen_bg, b->gc, image, 0, 0, x, y, width, height);
    XDestroyImage(image);
    copystr(p->bg_clock, sizeof p->bg_clock, b->clock);
    copystr(p->bg_date, sizeof p->bg_date, b->date); return 1;
}
static void zen_background_destroy(Bar *b, Panel *p) {
    if (p->zen_bg) XDestroyWindow(b->dpy, p->zen_bg);
    if (p->bg_color_allocated) {
        XFreeColors(b->dpy, DefaultColormap(b->dpy, b->screen), &p->bg_pixel, 1, 0);
        p->bg_color_allocated = 0;
    }
    p->zen_bg = None; p->bg_clock[0] = p->bg_date[0] = 0;
    p->bg_width = p->bg_height = 0;
}
static void zen_background_sync(Bar *b, Panel *p, int x, int y, int width, int height) {
    int changed;
    if (!b->zen_mode || !b->zen_background_supported || width < 50 || height < 50 || width > 32767 || height > 32767) {
        zen_background_destroy(b, p); p->bg_shape_failed = 0; return;
    }
    if (p->bg_shape_failed) return;
    changed = p->bg_x != x || p->bg_y != y || p->bg_width != width || p->bg_height != height;
    if (!p->zen_bg) {
        XSetWindowAttributes attr; XColor color; Colormap map = DefaultColormap(b->dpy, b->screen);
        if (!b->zen_clock_ui) {
            b->zen_clock_ui = cui_create(&(cui_ctx_desc){.renderer = cui_sw_iface(b->renderer), .theme = CUI_THEME_DARK});
            if (!b->zen_clock_ui) return;
            zen_style(b->zen_clock_ui, 1);
        }
        color.red = color.green = color.blue = 0x0e0e; color.flags = DoRed | DoGreen | DoBlue;
        p->bg_color_allocated = XAllocColor(b->dpy, map, &color);
        p->bg_pixel = p->bg_color_allocated ? color.pixel : BlackPixel(b->dpy, b->screen);
        attr.background_pixel = p->bg_pixel;
        attr.override_redirect = True; attr.event_mask = ExposureMask;
        p->zen_bg = XCreateWindow(b->dpy, b->root, x, y, width, height, 0, DefaultDepth(b->dpy, b->screen),
                                  InputOutput, DefaultVisual(b->dpy, b->screen), CWOverrideRedirect | CWBackPixel | CWEventMask, &attr);
        if (!p->zen_bg) { zen_background_destroy(b, p); return; }
        if (!ZEN_BACKGROUND_SHAPE(b->dpy, p->zen_bg)) {
            fprintf(stderr, "cui-bar: Zen background needs X Shape input support; wallpaper unchanged\n");
            zen_background_destroy(b, p); p->bg_shape_failed = 1; return;
        }
        p->bg_x = x; p->bg_y = y; p->bg_width = width; p->bg_height = height;
        XMapWindow(b->dpy, p->zen_bg); XLowerWindow(b->dpy, p->zen_bg);
        send_command(b, DWM_ZEN_BACKGROUND_COMMAND, (long)p->zen_bg, p->id);
        zen_background_draw(b, p);
    } else if (changed) {
        p->bg_x = x; p->bg_y = y; p->bg_width = width; p->bg_height = height;
        XMoveResizeWindow(b->dpy, p->zen_bg, x, y, width, height);
        send_command(b, DWM_ZEN_BACKGROUND_COMMAND, (long)p->zen_bg, p->id);
        zen_background_draw(b, p);
    }
}
#endif
