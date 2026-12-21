/* Headless board backed by synthetic xrandr geometry; no monitor is changed. */
#define main dashboard_app_main
#include "../dashboard/dashboard.c"
#undef main
#include <assert.h>
#include <cui/cui_render.h>
static void frame(cui_ctx *ui, UIState *s, DesktopState *d) {
    cui_begin_frame(ui, 1.0f / 60);
    display_board(ui, s, d, 0, false);
    cui_end_frame(ui);
}
static void page_frame(cui_ctx *ui, UIState *s, DesktopState *d) {
    cui_begin_frame(ui, 1.0f / 60); display_page(ui, s, d, false); cui_end_frame(ui);
}
int main(void) {
    cui_sw_renderer *renderer = cui_sw_create();
    cui_ctx *ui = cui_create(&(cui_ctx_desc){.renderer = cui_sw_iface(renderer), .theme = CUI_THEME_DARK});
    DesktopState d = {0}; UIState s = {0};
    cui_rect board, left, right; int i, width;
    assert(ui && renderer); style(ui); cui_set_reduced_motion(ui, true);
    d.output_count = 3;
    strcpy(d.outputs[0].name, "HDMI-1"); d.outputs[0].active = 1; d.outputs[0].primary = 1;
    d.outputs[0].x = -1920; d.outputs[0].w = 1920; d.outputs[0].h = 1080;
    strcpy(d.outputs[1].name, "DP-1"); d.outputs[1].active = 1;
    d.outputs[1].w = 2560; d.outputs[1].h = 1440;
    strcpy(d.outputs[2].name, "VGA-1");
    assert(display_board_id("HDMI-1") != display_board_id("DP-1"));
    for (width = 300; width <= 600; width += 300) {
        cui_set_viewport(ui, width, 240, 1);
        for (i = 0; i < 4; i++) frame(ui, &s, &d);
        board = cui_get_rect(ui, cui_make_id(ui, "display-board"));
        assert(board.w == width && board.h == 184);
        left = display_map_rect(&d, (cui_rect){0, 0, board.w, 184}, 0);
        right = display_map_rect(&d, (cui_rect){0, 0, board.w, 184}, 1);
        assert(left.w > 0 && right.w > 0 && left.x + left.w <= right.x + 0.01f);
        assert(display_map_rect(&d, (cui_rect){0, 0, board.w, 184}, 2).w == 0);
        assert(right.x + right.w <= board.w && right.y + right.h <= board.h);
    }
    /* Activate DP-1 by double-clicking its board item, then allow queued event. */
    cui_input_mouse_move(ui, board.x + right.x + right.w / 2, board.y + right.y + right.h / 2); frame(ui, &s, &d);
    for (i = 0; i < 2; i++) {
        cui_input_mouse_button(ui, CUI_MOUSE_LEFT, true); frame(ui, &s, &d);
        cui_input_mouse_button(ui, CUI_MOUSE_LEFT, false); frame(ui, &s, &d);
    }
    frame(ui, &s, &d); assert(!strcmp(s.display_output, "DP-1"));
    assert(!backend.pending && d.outputs[0].x == -1920 && d.outputs[1].x == 0);
    /* Drag DP-1 with a real CUI gesture. It stages a snap but must not run
     * xrandr until the user explicitly applies it. */
    display_draft_reset(&s);
    for (i = 0; i < 3; i++) frame(ui, &s, &d);
    board = cui_get_rect(ui, cui_make_id(ui, "display-board"));
    right = s.display_rects[1];
    cui_input_mouse_move(ui, board.x + right.x + right.w / 2, board.y + right.y + right.h / 2); frame(ui, &s, &d);
    cui_input_mouse_button(ui, CUI_MOUSE_LEFT, true); frame(ui, &s, &d);
    cui_input_mouse_move(ui, board.x + right.x + right.w / 2 - 100, board.y + right.y + right.h / 2 + 25); frame(ui, &s, &d);
    cui_input_mouse_move(ui, board.x + right.x + right.w / 2 - 140, board.y + right.y + right.h / 2 + 30); frame(ui, &s, &d);
    cui_input_mouse_button(ui, CUI_MOUSE_LEFT, false); frame(ui, &s, &d); frame(ui, &s, &d);
    assert(s.display_dirty && !s.display_dragging && s.display_source == 1 && s.display_dest == 0);
    assert(!backend.pending && d.outputs[1].x == 0);
    /* Hotplug invalidates the pending action rather than applying it to a
     * different output with a reused index. */
    strcpy(d.outputs[0].name, "NEW-HDMI"); frame(ui, &s, &d);
    assert(!s.display_dirty && strstr(s.display_notice, "changed"));
    strcpy(d.outputs[0].name, "HDMI-1"); frame(ui, &s, &d);
    /* Exercise deterministic edge snapping, including above/below. */
    s.display_rects[1] = s.display_original[1];
    s.display_rects[1].x = s.display_original[0].x;
    s.display_rects[1].y = s.display_original[0].y - s.display_rects[1].h;
    assert(display_snap(&s, &d, 1) && s.display_dest == 0 && s.display_side == 2);
    assert(s.display_rects[1].y + s.display_rects[1].h == s.display_original[0].y);
    /* The apply button queues one validated relation for the existing worker. */
    display_draft_reset(&s); cui_set_viewport(ui, 600, 900, 1); d.xrandr_available = 1;
    for (i = 0; i < 3; i++) page_frame(ui, &s, &d);
    s.display_dirty = 1; s.display_source = 1; s.display_dest = 0; s.display_side = 3;
    page_frame(ui, &s, &d); page_frame(ui, &s, &d);
    { cui_rect apply = cui_get_rect(ui, cui_make_id(ui, "Apply placement"));
      assert(apply.w > 0 && apply.y + apply.h <= 900);
      cui_input_mouse_move(ui, apply.x + apply.w/2, apply.y + apply.h/2); page_frame(ui, &s, &d);
      cui_input_mouse_button(ui, CUI_MOUSE_LEFT, true); page_frame(ui, &s, &d);
      cui_input_mouse_button(ui, CUI_MOUSE_LEFT, false); page_frame(ui, &s, &d);
      assert(backend.pending && backend.request.type == ACT_DISPLAY_ARRANGE);
      assert(!strcmp(backend.request.arg, "DP-1") && !strcmp(backend.request.password, "below HDMI-1"));
      assert(!s.display_dirty && d.outputs[1].x == 0); }
    /* A disconnect to one active monitor also invalidates the staged draft. */
    backend.pending = 0; s.display_dirty = 1; s.display_source = 1; s.display_dest = 0;
    d.outputs[1].active = 0; page_frame(ui, &s, &d);
    assert(!s.display_dirty && !s.display_signature);
    d.outputs[1].active = 1; page_frame(ui, &s, &d);
    assert(!s.display_dirty && s.display_signature);
    cui_destroy(ui); cui_sw_destroy(renderer);
    puts("display board geometry and selection passed"); return 0;
}
