/* Exercise session menu intents only: no locker or power command is launched. */
#define main cui_bar_program_main
#include "../bar.c"
#undef main
#include <assert.h>
static int reserve = 1, enabled = 1;
static int frame(cui_ctx *ui) {
    int result; cui_begin_frame(ui, 1.0f / 60); result = session_menu(ui, reserve, enabled); cui_end_frame(ui); return result;
}
static void click(cui_ctx *ui, const char *label, int expected, int width) {
    cui_rect r = cui_get_rect(ui, cui_make_id(ui, label));
    assert(r.w > 0 && r.x >= 0 && r.x + r.w <= width && r.y >= 0 && r.y + r.h <= 540);
    cui_input_mouse_move(ui, r.x + r.w / 2, r.y + r.h / 2); assert(frame(ui) == SESSION_NONE);
    cui_input_mouse_button(ui, CUI_MOUSE_LEFT, true); assert(frame(ui) == SESSION_NONE);
    cui_input_mouse_button(ui, CUI_MOUSE_LEFT, false); assert(frame(ui) == expected);
}
int main(void) {
    int w; cui_sw_renderer *r = cui_sw_create();
    cui_ctx *ui = cui_create(&(cui_ctx_desc){.renderer = cui_sw_iface(r)});
    assert(r && ui); style(ui); cui_set_reduced_motion(ui, true);
    assert(!setenv("USER", "a-very-long-session-user-name-without-any-word-breaks-0123456789", 1));
    for (w = 300; w <= 400; w += 100) {
        cui_set_viewport(ui, w, 540, 1); frame(ui); frame(ui);
        click(ui, "Desktop settings", SESSION_SETTINGS, w); frame(ui);
        click(ui, "Open windows", SESSION_WINDOWS, w); frame(ui);
        click(ui, "Keyboard shortcuts", SESSION_SHORTCUTS, w); frame(ui);
        click(ui, "Hide desktop dock", SESSION_DOCK_VISIBILITY, w); frame(ui);
        click(ui, "Stop reserving dock space", SESSION_DOCK_RESERVE, w); frame(ui);
        click(ui, "Lock screen", SESSION_LOCK, w); frame(ui);
        click(ui, "Power menu", SESSION_POWER, w); frame(ui);
        click(ui, "Close", SESSION_CLOSE, w); frame(ui);
        reserve = enabled = 0; frame(ui); frame(ui);
        click(ui, "Show desktop dock", SESSION_DOCK_VISIBILITY, w); frame(ui);
        click(ui, "Reserve dock space", SESSION_DOCK_RESERVE, w); frame(ui);
        reserve = enabled = 1;
    }
    cui_destroy(ui); cui_sw_destroy(r); puts("session menu intents and narrow layout passed"); return 0;
}
