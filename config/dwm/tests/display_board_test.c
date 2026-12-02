/* Headless board backed by synthetic xrandr geometry; no monitor is changed. */
#define main dashboard_app_main
#include "../dashboard/dashboard.c"
#undef main
#include <assert.h>
#include <cui/cui_render.h>
static void frame(cui_ctx *ui, UIState *s, DesktopState *d) {
    cui_begin_frame(ui, 1.0f / 60);
    display_board(ui, s, d, 0);
    cui_end_frame(ui);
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
    cui_destroy(ui); cui_sw_destroy(renderer);
    puts("read-only display board geometry and selection passed"); return 0;
}
