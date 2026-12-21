#define main cui_bar_program_main
#include "../bar.c"
#undef main
#include <assert.h>
static int frame(cui_ctx *ui, Bar *b) {
    int action; cui_begin_frame(ui, .016f); action = bar_frame(ui, b); cui_end_frame(ui); return action;
}
static int click(cui_ctx *ui, Bar *b, float x) {
    cui_input_mouse_move(ui, x, 14); frame(ui, b);
    cui_input_mouse_button(ui, CUI_MOUSE_LEFT, true); frame(ui, b);
    cui_input_mouse_button(ui, CUI_MOUSE_LEFT, false); return frame(ui, b);
}
int main(void) {
    Bar b = {0}; Layout l; int widths[] = {800,1280,1920}, i;
    cui_sw_renderer *r = cui_sw_create();
    cui_ctx *ui = cui_create(&(cui_ctx_desc){.renderer = cui_sw_iface(r), .theme = CUI_THEME_DARK});
    cui_theme *theme; assert(r && ui);
    zen_style(ui, 1); theme = cui_theme_get(ui);
    assert(theme->colors[CUI_TOKEN_BACKGROUND].r == 0x0e && theme->colors[CUI_TOKEN_BACKGROUND].g == 0x0e && theme->colors[CUI_TOKEN_BACKGROUND].b == 0x0e);
    assert(theme->colors[CUI_TOKEN_FOREGROUND].r == 0xe0 && theme->colors[CUI_TOKEN_FOREGROUND].g == 0xe0 && theme->colors[CUI_TOKEN_FOREGROUND].b == 0xe0);
    zen_style(ui, 0); assert(theme->colors[CUI_TOKEN_BACKGROUND].r == 0x09);
    theme->control_sm = 22; theme->text_sm = 11; cui_set_reduced_motion(ui, true);
    b.zen_supported = 1; b.tag_count = 9; b.active = 1; b.tray_width = 68;
    strcpy(b.clock,"10:30"); strcpy(b.language,"EN");
    for (i = 0; i < 3; i++) {
        b.width = widths[i]; b.zen_mode = 0; b.tag_count = 9; l = layout(&b);
        cui_set_viewport(ui, b.width, HEIGHT, 1); frame(ui,&b); frame(ui,&b);
        assert(click(ui, &b, l.tags + b.tag_count*28 + 11) == BAR_ZEN);
        assert(hover_kind(&b, l.tags + b.tag_count*28 + 11) == TIP_ZEN);
        b.zen_mode = 1; b.tag_count = 3; zen_style(ui,1); l = layout(&b);
        assert(!l.stats && !l.weather && l.island_width >= 100 && l.island_width <= 360);
        assert(l.island >= l.tags + b.tag_count * 28 + 22 && l.island + l.island_width <= l.tray - 6);
        frame(ui,&b); frame(ui,&b);
        assert(click(ui, &b, l.tags + b.tag_count*28 + 11) == BAR_ZEN);
        assert(click(ui, &b, l.tags + 28*2 + 14) == BAR_TAG_BASE + 2);
        b.island.player_available = 1;
        assert(click(ui, &b, l.island + 12) == BAR_ISLAND);
        assert(click(ui, &b, l.island + l.island_width - 55) == BAR_PREVIOUS);
        assert(click(ui, &b, l.island + l.island_width - 33) == BAR_TOGGLE);
        assert(click(ui, &b, l.island + l.island_width - 11) == BAR_NEXT);
        assert(click(ui, &b, l.clock + CLOCK_CELL_WIDTH/2) == BAR_CLOCK);
    }
    { unsigned int a[2] = {0x80, 2}, btags[2] = {4, 0x100}, sa = 0, sb = 1;
      ZenSaved first = {0}, second = {0};
      zen_enter(&first, a, sa); zen_enter(&second, btags, sb);
      assert(a[0] == 1 && a[1] == 2 && btags[0] == 4 && btags[1] == 1);
      a[0] = 4; sa = 1; btags[1] = 2; sb = 0;
      zen_leave(&first, a, &sa); zen_leave(&second, btags, &sb);
      assert(a[0] == 0x80 && a[1] == 2 && sa == 0);
      assert(btags[0] == 4 && btags[1] == 0x100 && sb == 1); }
    assert(zen_view_mask(1u<<7) == 1 && zen_view_mask(0x12) == 2 && zen_view_mask(7) == 7);
    assert(zen_tags_allowed(7) && !zen_tags_allowed(8) && !zen_tags_allowed(9));
    cui_destroy(ui); cui_sw_destroy(r); puts("zen palette, toggle and three-workspace layout passed"); return 0;
}
