/* Confirm that the pinned CUI exposes and can draw the newer building blocks. */
#include <assert.h>
#include <stdio.h>
#include <cui/cui.h>
#include <cui/cui_render.h>
int main(void) {
    cui_sw_renderer *r = cui_sw_create();
    cui_ctx *ui = cui_create(&(cui_ctx_desc){.renderer = cui_sw_iface(r)});
    cui_node_view view = {0}; cui_rect box = {10, 10, 100, 60};
    cui_keymap_binding binding = {.combo = {.mods = CUI_MOD_CTRL, .key = CUI_KEY_A}, .action = "Example"};
    int i; assert(r && ui); cui_set_viewport(ui, 900, 1200, 1);
    for (i = 0; i < 2; i++) {
        cui_begin_frame(ui, 1.0f / 60);
        cui_column(ui, .width = CUI_FILL, .gap = 6) {
            cui_dot_display(ui, "12:34", .pitch = 2);
            (void)cui_keymap(ui, "keys", &binding, 1, .width = CUI_FILL);
            (void)cui_result_card(ui, "wallpaper", 0, "Wallpaper", .width = CUI_PX(120));
            if (cui_board_begin(ui, "board", &view, .height = CUI_PX(180))) {
                cui_board_item(ui, 1, &box) { cui_text(ui, "Display"); }
                cui_board_end(ui);
            }
        }
        cui_end_frame(ui);
    }
    assert(cui_get_rect(ui, cui_make_id(ui, "board")).w > 0);
    assert(cui_get_draw_data(ui)->vertex_count > 0);
    cui_destroy(ui); cui_sw_destroy(r); puts("upgraded CUI dot display, keymap, result card and board available"); return 0;
}
