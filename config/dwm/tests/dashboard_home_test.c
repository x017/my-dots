/* Exercise real dashboard pages against CUI's software renderer and the
 * actual action queue. No worker is started, so radios cannot be changed. */
#define main dashboard_app_main
#include "../dashboard/dashboard.c"
#undef main
#include <assert.h>
#include <cui/cui_render.h>

static void frame(cui_ctx *ui, UIState *state, Snapshot *s, DesktopState *d, bool busy) {
    cui_begin_frame(ui, 1.0f / 60);
    cui_scroll(ui, .id = "test-scroll", .width = CUI_FILL, .height = CUI_FILL, .gap = 12) {
        if (state->page == 0) wifi_page(ui, state, s, busy);
        else if (state->page == 1) bluetooth_page(ui, state, s, busy);
        else dashboard_home(ui, state, s, d, busy);
    }
    cui_end_frame(ui);
}
static void click(cui_ctx *ui, UIState *state, Snapshot *s, DesktopState *d, bool busy, const char *label) {
    cui_rect a = cui_get_rect(ui, cui_make_id(ui, label));
    assert(a.w > 0 && a.h > 0 && a.y + a.h <= 700);
    cui_input_mouse_move(ui, a.x + a.w / 2, a.y + a.h / 2); frame(ui, state, s, d, busy);
    cui_input_mouse_button(ui, CUI_MOUSE_LEFT, true); frame(ui, state, s, d, busy);
    cui_input_mouse_button(ui, CUI_MOUSE_LEFT, false); frame(ui, state, s, d, busy);
}
static void reset_queue(void) { backend.busy = backend.pending = 0; memset(&backend.request, 0, sizeof backend.request); }
int main(void) {
    cui_sw_renderer *r = cui_sw_create();
    cui_ctx *ui = cui_create(&(cui_ctx_desc){ .renderer = cui_sw_iface(r) });
    UIState state = {.page = 4};
    Snapshot s = {.wifi_available = 1, .bluetooth_available = 1, .audio_available = 1};
    DesktopState d = {0};
    assert(r && ui);
    /* 300px content area represents the narrow bar popup / sidebar case. */
    cui_set_viewport(ui, 300, 700, 1); style(ui); cui_set_reduced_motion(ui, true);
    frame(ui, &state, &s, &d, false); frame(ui, &state, &s, &d, false);
    { cui_rect a = cui_get_rect(ui, cui_make_id(ui, "Wi-Fi"));
      cui_rect b = cui_get_rect(ui, cui_make_id(ui, "Bluetooth"));
      assert(a.w > 0 && b.w > 0 && a.x + a.w <= b.x && b.x + b.w <= 300); }
    click(ui, &state, &s, &d, false, "Wi-Fi");
    assert(backend.pending && backend.request.type == ACT_WIFI_ON); reset_queue();
    s.bluetooth_enabled = 1; frame(ui, &state, &s, &d, false);
    click(ui, &state, &s, &d, false, "Bluetooth");
    assert(backend.pending && backend.request.type == ACT_BT_OFF); reset_queue();
    s.wifi_available = 0; frame(ui, &state, &s, &d, false);
    click(ui, &state, &s, &d, false, "Wi-Fi"); assert(!backend.pending);
    s.wifi_available = 1; frame(ui, &state, &s, &d, true);
    click(ui, &state, &s, &d, true, "Wi-Fi"); assert(!backend.pending);
    frame(ui, &state, &s, &d, false);
    click(ui, &state, &s, &d, false, "Wi-Fi settings"); assert(state.page == 0);
    frame(ui, &state, &s, &d, false);
    click(ui, &state, &s, &d, false, "Wi-Fi"); assert(backend.pending && backend.request.type == ACT_WIFI_ON); reset_queue();
    state.page = 1; frame(ui, &state, &s, &d, false); frame(ui, &state, &s, &d, false);
    click(ui, &state, &s, &d, false, "Bluetooth"); assert(backend.pending && backend.request.type == ACT_BT_OFF);
    cui_destroy(ui); cui_sw_destroy(r); puts("dashboard overview and radio pages passed");
    return 0;
}
