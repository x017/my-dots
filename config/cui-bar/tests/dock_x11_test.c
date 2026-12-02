/* Mock X11 properties, including a disappearing manager or client. */
#define main cui_bar_program_main
#include "../bar.c"
#undef main
#include <assert.h>
static int invalid_owner, wrong_version, missing_snapshot, gone_client, malformed_title, freed;
Atom XInternAtom(Display *d, const char *name, Bool only) { (void)d; (void)name; (void)only; return 0; }
int XGetWindowProperty(Display *d, Window w, Atom a, long off, long len, Bool del, Atom req,
                       Atom *type, int *format, unsigned long *n, unsigned long *left, unsigned char **data) {
    (void)d; (void)off; (void)len; (void)del; *left = 0; *data = NULL; *type = None; *format = 0; *n = 0;
    if (a == 22) {
        Window *v = malloc(sizeof *v); assert(req == XA_WINDOW); *v = (w == 7 && invalid_owner) ? 99 : 7;
        *data = (unsigned char *)v; *type = XA_WINDOW; *format = 32; *n = 1; return Success;
    }
    if (a == 33) {
        unsigned long values[] = {DWM_DOCK_VERSION,7,2,2, 11,0,1, 12,1,0};
        assert(w == 4 && req == XA_CARDINAL); if (missing_snapshot) return Success;
        if (wrong_version) values[0]++;
        *data = malloc(sizeof values); memcpy(*data, values, sizeof values); *type = XA_CARDINAL; *format = 32; *n = 10; return Success;
    }
    assert(a == 44 && w == 11 && req == 55);
    if (gone_client) return BadWindow;
    *data = (unsigned char *)strdup("Browser"); *type = malformed_title ? XA_STRING : 55; *format = 8; *n = 7; return Success;
}
Status XFetchName(Display *d, Window w, char **name) { (void)d; (void)w; *name = NULL; return 0; }
Status XGetClassHint(Display *d, Window w, XClassHint *hint) {
    (void)d; (void)w; if (gone_client) return 0; hint->res_name = strdup("browser"); hint->res_class = strdup("Firefox"); return 1;
}
int XFree(void *p) { freed++; free(p); return 0; }
int main(void) {
    Bar *b = calloc(1,sizeof *b); assert(b); b->root=4; b->dpy=(Display *)1; b->wm_atom=22; b->dock_atom=33; b->dock_title_atom=44; b->dock_utf8_atom=55;
    dock_read(b); assert(b->dock_data.available && b->dock_data.count==1 && !strcmp(b->dock_data.items[0].title,"Browser") && !strcmp(b->dock_data.items[0].class_name,"Firefox"));
    assert(freed == 6 && b->dock_generation == 1);
    invalid_owner=1; dock_read(b); assert(!b->dock_data.available); invalid_owner=0;
    wrong_version=1; dock_read(b); assert(!b->dock_data.available); wrong_version=0;
    missing_snapshot=1; dock_read(b); assert(!b->dock_data.available); missing_snapshot=0;
    gone_client=1; dock_read(b); assert(b->dock_data.available && !strcmp(b->dock_data.items[0].title,"Window")); gone_client=0;
    malformed_title=1; dock_read(b); assert(b->dock_data.available && !strcmp(b->dock_data.items[0].title,"Firefox"));
    free(b); puts("dock manager, property validation and disappearing clients passed"); return 0;
}
