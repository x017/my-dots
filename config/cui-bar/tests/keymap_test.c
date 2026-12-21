/* Decode and exercise the live-keymap UI without a running X server. */
#define main cui_bar_program_main
#include "../bar.c"
#undef main
#include <assert.h>
static const char fixture[] = "DWMKEYMAP1\t5\t1\n"
    "K\t8\t112\t2\tp\tOpen application launcher\n"
    "K\t9\t119\t2\tw\tChoose wallpaper\n"
    "K\t13\t49\t0\t1\tToggle window on workspace 1\n"
    "K\t64\t32\t2\tspace\tSwitch keyboard layout\n"
    "K\t0\t65377\t2\tPrint\tScreenshot monitor\n"
    "M\t8\t1\t1\tMouse 1 (window)\tMove window\n";
static Window root = 4, wm = 7;
static int bad_owner, missing, free_count;
Atom XInternAtom(Display *d, const char *name, Bool only) {
    (void)d; assert(only);
    if (!strcmp(name, DWM_KEYMAP_PROPERTY)) return missing ? None : 33;
    assert(!strcmp(name, "UTF8_STRING")); return 34;
}
int XGetWindowProperty(Display *d, Window w, Atom a, long offset, long len, Bool del, Atom requested,
                       Atom *type, int *format, unsigned long *count, unsigned long *left, unsigned char **data) {
    (void)d; (void)offset; (void)len; (void)del;
    *left = 0;
    if (a == 22) {
        Window *v = malloc(sizeof *v); assert(v); *v = w == root ? wm : bad_owner ? 99 : wm;
        *data = (unsigned char *)v; *type = XA_WINDOW; *format = 32; *count = 1;
        assert(requested == XA_WINDOW); return Success;
    }
    assert(w == wm && a == 33 && requested == 34); *type = 34; *format = 8; *count = sizeof fixture - 1;
    *data = malloc(sizeof fixture); assert(*data); memcpy(*data, fixture, sizeof fixture); return Success;
}
int XFree(void *p) { free_count++; free(p); return 0; }
static void frame(cui_ctx *ui, KeymapData *m, int width) {
    cui_begin_frame(ui, 1.0f / 60); keymap_page(ui, m, width); cui_end_frame(ui);
}
int main(void) {
    KeymapData *map = calloc(1, sizeof *map); Bar *bar = calloc(1, sizeof *bar);
    cui_sw_renderer *r = cui_sw_create(); cui_ctx *ui = cui_create(&(cui_ctx_desc){.renderer = cui_sw_iface(r), .theme = CUI_THEME_DARK});
    int width, i; cui_rect input;
    assert(map && bar && r && ui);
    assert(keymap_parse(map, (const unsigned char *)fixture, strlen(fixture)) && map->count == 6 && map->total_keys == 5 && map->total_mouse == 1);
    assert(!strcmp(map->entries[0].combo, "Alt + p"));
    assert(!strcmp(map->entries[2].combo, "Ctrl + Shift + Alt + 1"));
    assert(!strcmp(map->entries[5].combo, "Alt + Mouse 1 (window)"));
    assert(keymap_cui_key(XK_p) == CUI_KEY_P && keymap_cui_key(XK_F12) == CUI_KEY_F12 && keymap_cui_key(XK_Print) == CUI_KEY_NONE);
    assert(keymap_cui_mods(Mod1Mask | ShiftMask) == (CUI_MOD_ALT | CUI_MOD_SHIFT));
    assert(keymap_cui_mods(Mod2Mask) == -1 && keymap_match("Choose Wallpaper", "wallP"));
    { const char *bad = "DWMKEYMAP1\t1\t0\nK\t-1\t1\t2\ta\tA\n";
      assert(!keymap_parse(map, (const unsigned char *)bad, strlen(bad))); }
    assert(!keymap_parse(map, (const unsigned char *)"broken", 6));
    bar->root = root; bar->wm_atom = 22; bar->dpy = (Display *)1;
    keymap_read(bar); assert(bar->keymap.available && bar->keymap.count == 6 && free_count == 3);
    bad_owner = 1; keymap_read(bar); assert(!bar->keymap.available); bad_owner = 0;
    missing = 1; keymap_read(bar); assert(!bar->keymap.available); missing = 0;
    assert(keymap_parse(map, (const unsigned char *)fixture, strlen(fixture)));
    style(ui); cui_set_reduced_motion(ui, true); cui_input_focus(ui, true);
    for (width = 300; width <= 820; width += 520) {
        cui_set_viewport(ui, width, 700, 1);
        for (i = 0; i < 3; i++) frame(ui, map, width);
        input = cui_get_rect(ui, cui_make_id(ui, "shortcut-search"));
        assert(input.w > 0 && input.x >= 0 && input.x + input.w <= width);
        if (width >= 620) {
            cui_rect keyboard = cui_get_rect(ui, cui_make_id(ui, "keyboard-diagram"));
            assert(keyboard.w > 0 && keyboard.x >= 0 && keyboard.x + keyboard.w <= width);
        }
    }
    input = cui_get_rect(ui, cui_make_id(ui, "shortcut-search"));
    cui_input_mouse_move(ui, input.x + input.w / 2, input.y + input.h / 2); frame(ui, map, width - 520);
    cui_input_mouse_button(ui, CUI_MOUSE_LEFT, true); frame(ui, map, width - 520);
    cui_input_mouse_button(ui, CUI_MOUSE_LEFT, false); frame(ui, map, width - 520);
    cui_input_text(ui, "wallpaper"); frame(ui, map, width - 520);
    assert(!strcmp(map->query, "wallpaper"));
    cui_destroy(ui); cui_sw_destroy(r); free(bar); free(map);
    puts("keymap parsing, live-property checks, diagram and search passed"); return 0;
}
