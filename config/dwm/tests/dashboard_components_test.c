/* The shared dashboard controls, exercised without radio/audio services. */
#define main dashboard_app_main
#include "../dashboard/dashboard.c"
#undef main
#include <assert.h>
#include <cui/cui_render.h>

static void frame(cui_ctx *ui, UIState *st, Snapshot *s, bool busy) {
    cui_begin_frame(ui, 1.0f / 60);
    cui_scroll(ui, .id = "component-test", .width = CUI_FILL, .height = CUI_FILL, .gap = 12) {
        if (st->page == 0) wifi_page(ui, st, s, busy);
        else if (st->page == 1) bluetooth_page(ui, st, s, busy);
        else audio_page(ui, st, s, busy);
    }
    cui_end_frame(ui);
}
static void click(cui_ctx *ui, UIState *st, Snapshot *s, bool busy, cui_id id) {
    cui_rect r = cui_get_rect(ui, id); assert(r.w > 0 && r.h > 0);
    cui_input_mouse_move(ui, r.x + r.w / 2, r.y + r.h / 2); frame(ui, st, s, busy);
    cui_input_mouse_button(ui, CUI_MOUSE_LEFT, true); frame(ui, st, s, busy);
    cui_input_mouse_button(ui, CUI_MOUSE_LEFT, false); frame(ui, st, s, busy);
}
static void reset_queue(void) { backend.pending = backend.busy = 0; memset(&backend.request, 0, sizeof backend.request); }
int main(void) {
    cui_sw_renderer *r = cui_sw_create();
    cui_ctx *ui = cui_create(&(cui_ctx_desc){.renderer = cui_sw_iface(r)});
    UIState st = {0}; Snapshot s = {.wifi_available = 1, .wifi_enabled = 1,
        .bluetooth_available = 1, .bluetooth_enabled = 1, .audio_available = 1, .volume = 50};
    assert(r && ui); cui_set_viewport(ui, 400, 900, 1); style(ui); cui_set_reduced_motion(ui, true);
    frame(ui, &st, &s, false); frame(ui, &st, &s, false);
    click(ui, &st, &s, false, cui_make_id(ui, "Scan"));
    assert(backend.pending && backend.request.type == ACT_WIFI_SCAN && st.wifi_scanning);
    frame(ui, &st, &s, true); reset_queue(); st.wifi_scanning = false;
    st.page = 1; frame(ui, &st, &s, false); frame(ui, &st, &s, false);
    click(ui, &st, &s, false, cui_make_id(ui, "Scan for devices"));
    assert(backend.pending && backend.request.type == ACT_BT_SCAN && st.bluetooth_scanning);
    frame(ui, &st, &s, true); reset_queue(); st.bluetooth_scanning = false;
    st.page = 2; frame(ui, &st, &s, false); frame(ui, &st, &s, false);
    { cui_id knob = cui_make_id(ui, "Output volume") ^ 0x4B0Bu; cui_rect q = cui_get_rect(ui, knob);
      assert(q.w > 0 && q.x + q.w <= 400);
      cui_input_mouse_move(ui, q.x + q.w / 2, q.y + q.h / 2); frame(ui, &st, &s, true);
      cui_input_mouse_button(ui, CUI_MOUSE_LEFT, true); frame(ui, &st, &s, true);
      cui_input_mouse_move(ui, q.x + q.w / 2, q.y + q.h / 2 - 30); frame(ui, &st, &s, true);
      cui_input_mouse_button(ui, CUI_MOUSE_LEFT, false); frame(ui, &st, &s, true);
      assert(st.volume_pending && st.volume > 50 && !backend.pending);
      frame(ui, &st, &s, false);
      assert(backend.pending && backend.request.type == ACT_AUDIO_VOLUME && backend.request.value > 50 && !st.volume_pending);
    }
    cui_destroy(ui); cui_sw_destroy(r); puts("dashboard knob and orbit scan interactions passed"); return 0;
}
