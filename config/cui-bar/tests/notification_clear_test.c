/* Exercise the actual notification header without X11 or a running Dunst. */
#define main cui_bar_program_main
#include "../bar.c"
#undef main
#include <assert.h>

static void frame(cui_ctx *ui, Bar *b) {
    cui_begin_frame(ui, 1.0f / 60);
    notifications_page(ui, b);
    cui_end_frame(ui);
}
static void click_clear(cui_ctx *ui, Bar *b, int width) {
    cui_rect r = cui_get_rect(ui, cui_make_id(ui, "Clear all"));
    cui_rect close = cui_get_rect(ui, cui_make_id(ui, "Close"));
    assert(r.w > 0 && r.x >= 0 && r.x + r.w <= width);
    assert(close.w > 0 && close.x + close.w <= width && r.x + r.w <= close.x + .1f);
    cui_input_mouse_move(ui, r.x + r.w / 2, r.y + r.h / 2); frame(ui, b);
    cui_input_mouse_button(ui, CUI_MOUSE_LEFT, true); frame(ui, b);
    cui_input_mouse_button(ui, CUI_MOUSE_LEFT, false); frame(ui, b);
}
int main(void) {
    int pair[2]; IslandRequest request; Bar b = {0};
    cui_sw_renderer *r = cui_sw_create();
    cui_ctx *ui = cui_create(&(cui_ctx_desc){.renderer = cui_sw_iface(r), .theme = CUI_THEME_DARK});
    assert(r && ui && !socketpair(AF_UNIX, SOCK_SEQPACKET, 0, pair));
    b.island_fd = pair[0];
    cui_set_reduced_motion(ui, true);
    cui_set_viewport(ui, 300, 600, 1); frame(ui, &b); frame(ui, &b);
    click_clear(ui, &b, 300);
    assert(recv(pair[1], &request, sizeof request, MSG_DONTWAIT) < 0 && (errno == EAGAIN || errno == EWOULDBLOCK));
    b.island.notifications_available = 1; frame(ui, &b); click_clear(ui, &b, 300);
    assert(recv(pair[1], &request, sizeof request, MSG_DONTWAIT) < 0 && (errno == EAGAIN || errno == EWOULDBLOCK));
    /* A just-arrived live notification can be cleared before the next poll. */
    b.live_seen = 1; b.live_until = b.island_notice_until = island_now() + 30;
    frame(ui, &b); click_clear(ui, &b, 300);
    assert(recv(pair[1], &request, sizeof request, MSG_DONTWAIT) == sizeof request && request.action == ISLAND_CLEAR_ALL);
    assert(!b.live_until && !b.island_notice_until);
    cui_set_viewport(ui, 400, 600, 1); b.island.active_count = 0; b.island.history_count = 20;
    frame(ui, &b); frame(ui, &b); click_clear(ui, &b, 400);
    assert(recv(pair[1], &request, sizeof request, MSG_DONTWAIT) == sizeof request && request.action == ISLAND_CLEAR_ALL);
    close(pair[0]); close(pair[1]); cui_destroy(ui); cui_sw_destroy(r);
    puts("notification clear-all control passed"); return 0;
}
