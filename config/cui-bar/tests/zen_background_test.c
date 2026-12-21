/* Exercise background lifecycle and clock painting without an X server. */
#include <X11/Xlib.h>
static int mock_shape(Display *d, Window w);
#define ZEN_BACKGROUND_SHAPE(d, w) mock_shape((d), (w))
#define main cui_bar_program_main
#include "../bar.c"
#undef main
#include <assert.h>
static int creates, maps, lowers, moves, destroys, color_frees, requests, shape_ok = 1;
static int mock_shape(Display *d, Window w) { (void)d; assert(w == 42); return shape_ok; }
Status XAllocColor(Display *d, Colormap c, XColor *x) { (void)d; (void)c; x->pixel = 0x0e0e0e; return 1; }
int XFreeColors(Display *d, Colormap c, unsigned long *pixels, int n, unsigned long planes) {
    (void)d; (void)c; (void)planes; assert(n == 1 && *pixels == 0x0e0e0e); color_frees++; return 0;
}
Window XCreateWindow(Display *d, Window parent, int x, int y, unsigned int w, unsigned int h, unsigned int bw,
                     int depth, unsigned int cls, Visual *vis, unsigned long mask, XSetWindowAttributes *a) {
    (void)d; (void)parent; (void)x; (void)y; (void)w; (void)h; (void)bw; (void)depth; (void)vis;
    assert(cls == InputOutput && (mask & CWOverrideRedirect) && a->override_redirect && a->background_pixel == 0x0e0e0e);
    creates++; return 42;
}
int XMapWindow(Display *d, Window w) { (void)d; assert(w == 42); maps++; return 0; }
int XLowerWindow(Display *d, Window w) { (void)d; assert(w == 42); lowers++; return 0; }
int XMoveResizeWindow(Display *d, Window w, int x, int y, unsigned int width, unsigned int height) {
    (void)d; (void)x; (void)y; assert(w == 42 && width == 1280 && height == 720); moves++; return 0;
}
int XDestroyWindow(Display *d, Window w) { (void)d; assert(w == 42); destroys++; return 0; }
Status XSendEvent(Display *d, Window w, Bool prop, long mask, XEvent *e) {
    (void)d; (void)w; (void)prop; (void)mask;
    assert(e->xclient.data.l[0] == DWM_ZEN_BACKGROUND_COMMAND && e->xclient.data.l[1] == 42 && e->xclient.data.l[2] == 3);
    requests++; return 1;
}
int XFlush(Display *d) { (void)d; return 0; }
XImage *XCreateImage(Display *d, Visual *v, unsigned int depth, int format, int offset, char *data,
                     unsigned int width, unsigned int height, int pad, int bytes) {
    (void)d; (void)v; (void)depth; (void)format; (void)offset; (void)data; (void)width; (void)height; (void)pad; (void)bytes;
    return NULL; /* Lifecycle test: separate renderer test below. */
}
int main(void) {
    Bar b = {0}; Panel p = {.id = 3}; Screen screen = {0}; Visual visual = {0};
    _XPrivDisplay fake = calloc(1, sizeof *fake); int i, lit = 0, date_lit = 0;
    ZenClockLayout layout, small; unsigned char *pixels, *next; size_t bytes;
    cui_sw_renderer *renderer = cui_sw_create();
    cui_ctx *ui = cui_create(&(cui_ctx_desc){.renderer = cui_sw_iface(renderer), .theme = CUI_THEME_DARK});
    assert(renderer && ui && fake); fake->screens = &screen; fake->nscreens = 1;
    screen.root_visual = &visual; screen.root_depth = 24; screen.cmap = 1;
    b.dpy = (Display *)fake; b.renderer = renderer; b.zen_mode = b.zen_background_supported = 1;
    strcpy(b.clock, "12:34");
    zen_background_sync(&b, &p, -1280, 0, 1920, 1080);
    assert(p.zen_bg == 42 && creates == 1 && maps == 1 && lowers == 1 && requests == 1);
    zen_background_sync(&b, &p, -1280, 0, 1920, 1080); assert(creates == 1 && requests == 1);
    zen_background_sync(&b, &p, 0, 0, 1280, 720); assert(moves == 1 && requests == 2);
    b.zen_mode = 0; zen_background_sync(&b, &p, 0, 0, 1280, 720); assert(!p.zen_bg && destroys == 1);
    b.zen_mode = 1; shape_ok = 0; zen_background_sync(&b, &p, 0, 0, 1280, 720);
    assert(!p.zen_bg && destroys == 2 && color_frees == 2 && p.bg_shape_failed && requests == 2);
    zen_background_sync(&b, &p, 0, 0, 1280, 720); assert(creates == 2);
    b.zen_mode = 0; zen_background_sync(&b, &p, 0, 0, 1280, 720); assert(!p.bg_shape_failed);
    layout = zen_clock_layout(1920,1080);
    assert(layout.pitch == 18 && layout.show_date && layout.width <= 1920 && layout.height <= 1080);
    assert(layout.date_pitch >= 1.5f && 59 * layout.date_pitch <= 29 * layout.pitch);
    small = zen_clock_layout(50,50); assert(!small.show_date && small.width <= 50 && small.height <= 50);
    small = zen_clock_layout(800,600); assert(small.show_date && small.width <= 800 && small.height <= 600);
    small = zen_clock_layout(1920,120); assert(small.width <= 1920 && small.height <= 120);
    bytes = (size_t)layout.width * layout.height * 4;
    pixels = calloc(1, bytes); next = calloc(1, bytes); assert(pixels && next);
    zen_style(ui, 1); cui_set_reduced_motion(ui, true);
    zen_clock_frame(ui,"12:34","2026-11-09",layout);
    cui_sw_render(renderer,cui_get_draw_data(ui),pixels,layout.width,layout.height,layout.width*4,CUI_SW_BGRA);
    for (i=0;i<layout.width*layout.height;i++) {
        int y = i / layout.width;
        if (pixels[i*4] > 80 && pixels[i*4+1] > 80 && pixels[i*4+2] > 80) {
            if (y > layout.height * 3 / 4) date_lit++; else lit++;
        }
    }
    assert(lit > 100 && lit < layout.width*layout.height/2 && date_lit > 50);
    zen_clock_frame(ui,"12:35","2026-11-09",layout);
    cui_sw_render(renderer,cui_get_draw_data(ui),next,layout.width,layout.height,layout.width*4,CUI_SW_BGRA);
    assert(memcmp(pixels,next,bytes));
    zen_clock_frame(ui,"12:34","2026-11-10",layout);
    cui_sw_render(renderer,cui_get_draw_data(ui),next,layout.width,layout.height,layout.width*4,CUI_SW_BGRA);
    assert(memcmp(pixels,next,bytes));
    free(pixels); free(next);
    cui_destroy(b.zen_clock_ui); cui_destroy(ui); cui_sw_destroy(renderer); free(fake);
    puts("Zen background lifecycle, fallback and CUI clock rendering passed"); return 0;
}
