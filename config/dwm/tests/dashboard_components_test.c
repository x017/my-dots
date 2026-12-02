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
static void brightness_frame(cui_ctx *ui, UIState *st, Snapshot *s, bool busy) {
    cui_begin_frame(ui, 1.0f / 60); brightness_control(ui, st, s, busy); cui_end_frame(ui);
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
    reset_queue(); memset(&st, 0, sizeof st); s.brightness_available = 1; s.brightness = 50; strcpy(s.brightness_device, "panel0");
    brightness_frame(ui, &st, &s, false); brightness_frame(ui, &st, &s, false);
    { cui_rect slider = cui_get_rect(ui, cui_make_id(ui, "Screen brightness") ^ 0x51u);
      assert(slider.w > 0 && slider.x + slider.w <= 400);
      cui_input_mouse_move(ui, slider.x + slider.w * .75f, slider.y + slider.h / 2); brightness_frame(ui, &st, &s, true);
      cui_input_mouse_button(ui, CUI_MOUSE_LEFT, true); brightness_frame(ui, &st, &s, true);
      cui_input_mouse_button(ui, CUI_MOUSE_LEFT, false); brightness_frame(ui, &st, &s, true);
      assert(st.brightness_pending && !backend.pending);
      brightness_frame(ui, &st, &s, false);
      assert(backend.pending && backend.request.type == ACT_BRIGHTNESS && !strcmp(backend.request.arg, "panel0"));
      assert(backend.request.value >= 1 && backend.request.value <= 100);
      assert((int)st.brightness == backend.request.value); reset_queue();
      st.brightness_pending = 1; strcpy(st.brightness_device, "panel0");
      strcpy(s.brightness_device, "panel1"); brightness_frame(ui, &st, &s, false);
      assert(!backend.pending && !st.brightness_pending);
      s.brightness_available = 0; brightness_frame(ui, &st, &s, false);
      cui_input_mouse_move(ui, slider.x + slider.w * .5f, slider.y + slider.h / 2); brightness_frame(ui, &st, &s, false);
      cui_input_mouse_button(ui, CUI_MOUSE_LEFT, true); brightness_frame(ui, &st, &s, false);
      cui_input_mouse_button(ui, CUI_MOUSE_LEFT, false); brightness_frame(ui, &st, &s, false);
      assert(!backend.pending && !st.brightness_pending);
    }
    cui_destroy(ui); cui_sw_destroy(r); puts("dashboard knob, orbit and brightness interactions passed"); return 0;
}
