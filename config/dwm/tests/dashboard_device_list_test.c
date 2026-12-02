/* Headless interaction tests for the real network/device lists. The backend
 * queue is inspected but no worker or real radio service is ever started. */
#define main dashboard_app_main
#include "../dashboard/dashboard.c"
#undef main
#include <assert.h>
#include <cui/cui_render.h>

static void frame(cui_ctx *ui, UIState *state, Snapshot *snapshot, bool busy) {
    cui_begin_frame(ui, 1.0f / 60);
    cui_scroll(ui, .id = "device-test", .width = CUI_FILL, .height = CUI_FILL, .gap = 10) {
        if (state->page == 0) wifi_page(ui, state, snapshot, busy);
        else bluetooth_page(ui, state, snapshot, busy);
    }
    cui_end_frame(ui);
}
static cui_rect scoped_rect(cui_ctx *ui, const char *scope, const char *label) {
    cui_id id;
    if (cui_viewport_size(ui).x < 620) {
        if (!strcmp(label, "Details")) label = "##details";
        else if (!strcmp(label, "Close")) label = "##close";
    }
    cui_push_id(ui, scope); id = cui_make_id(ui, label); cui_pop_id(ui);
    return cui_get_rect(ui, id);
}
static void click(cui_ctx *ui, UIState *state, Snapshot *snapshot, bool busy,
                  const char *scope, const char *label) {
    cui_rect r = scoped_rect(ui, scope, label);
    assert(r.w > 0 && r.h > 0 && r.y >= 0 && r.y + r.h <= 1200);
    cui_input_mouse_move(ui, r.x + r.w / 2, r.y + r.h / 2); frame(ui, state, snapshot, busy);
    cui_input_mouse_button(ui, CUI_MOUSE_LEFT, true); frame(ui, state, snapshot, busy);
    cui_input_mouse_button(ui, CUI_MOUSE_LEFT, false); frame(ui, state, snapshot, busy);
}
static void reset_queue(void) { backend.busy = backend.pending = 0; memset(&backend.request, 0, sizeof backend.request); }
static void setup(Snapshot *s) {
    memset(s, 0, sizeof *s);
    s->wifi_available = s->wifi_enabled = s->bluetooth_available = s->bluetooth_enabled = 1;
    s->paired_known = s->connected_known = 1; strcpy(s->wifi_device, "wlan0");
    s->networks_count = 2;
    strcpy(s->networks[0].ssid, "Active home network"); strcpy(s->networks[0].mac, "AA:00");
    strcpy(s->networks[0].security, "WPA2"); s->networks[0].signal = 81; s->networks[0].active = 1;
    strcpy(s->networks[1].ssid, "شبکه آزمایشی با نام طولانی شبکه آزمایشی"); strcpy(s->networks[1].mac, "AA:01");
    strcpy(s->networks[1].security, "WPA3"); s->networks[1].signal = 35;
    s->devices_count = 2;
    strcpy(s->devices[0].name, "Headphones"); strcpy(s->devices[0].mac, "BB:00"); s->devices[0].paired = s->devices[0].connected = 1;
    strcpy(s->devices[1].name, "Wireless keyboard with a rather long descriptive name"); strcpy(s->devices[1].mac, "BB:01");
}
static void assert_row_within(cui_ctx *ui, const char *scope, float width) {
    cui_rect r = scoped_rect(ui, scope, "Details");
    assert(r.w > 0 && r.x >= 0 && r.x + r.w <= width + .1f);
    { cui_rect c = scoped_rect(ui, scope, (!strcmp(scope, "AA:00") || !strcmp(scope, "BB:00")) ? "Disconnect" : "Connect");
      assert(c.w > 0 && c.x >= 0 && c.x + c.w <= width + .1f && c.x + c.w <= r.x + .1f); }
}
int main(void) {
    cui_sw_renderer *r = cui_sw_create();
    cui_ctx *ui = cui_create(&(cui_ctx_desc){ .renderer = cui_sw_iface(r) });
    UIState state = { .page = 0 }; Snapshot s; setup(&s);
    assert(r && ui); cui_set_viewport(ui, 300, 1200, 1); style(ui); cui_set_reduced_motion(ui, true);
    frame(ui, &state, &s, false); frame(ui, &state, &s, false);
    assert_row_within(ui, "AA:00", 300); assert_row_within(ui, "AA:01", 300);
    memset(s.networks[1].ssid, 'W', sizeof s.networks[1].ssid - 1); s.networks[1].ssid[sizeof s.networks[1].ssid - 1] = 0;
    frame(ui, &state, &s, false); frame(ui, &state, &s, false); assert_row_within(ui, "AA:01", 300);
    strcpy(s.networks[1].ssid, "شبکه آزمایشی با نام طولانی شبکه آزمایشی"); frame(ui, &state, &s, false);
    /* A closed row connects directly, without reusing another network's secret. */
    strcpy(state.selected_wifi, "AA:00"); strcpy(state.password, "other-network-secret"); frame(ui, &state, &s, false);
    click(ui, &state, &s, false, "AA:01", "Connect");
    assert(backend.pending && backend.request.type == ACT_WIFI_CONNECT && !strcmp(backend.request.arg, "AA:01") && !backend.request.password[0]);
    assert(!state.password[0]); reset_queue(); state.selected_wifi[0] = 0; frame(ui, &state, &s, false);
    click(ui, &state, &s, false, "AA:01", "Details"); assert(!strcmp(state.selected_wifi, "AA:01"));
    strcpy(state.password, "private-password"); frame(ui, &state, &s, false);
    s.wifi_available = 0; frame(ui, &state, &s, false);
    click(ui, &state, &s, false, "AA:01", "Connect"); assert(!backend.pending && !strcmp(state.password, "private-password"));
    s.wifi_available = 1; s.wifi_enabled = 0; frame(ui, &state, &s, false);
    click(ui, &state, &s, false, "AA:01", "Connect"); assert(!backend.pending);
    s.wifi_enabled = 1; frame(ui, &state, &s, true);
    click(ui, &state, &s, true, "AA:01", "Connect"); assert(!backend.pending);
    frame(ui, &state, &s, false); click(ui, &state, &s, false, "AA:01", "Connect");
    assert(backend.pending && backend.request.type == ACT_WIFI_CONNECT && !strcmp(backend.request.arg, "AA:01"));
    assert(!strcmp(backend.request.password, "private-password") && !state.password[0]); reset_queue();
    strcpy(state.password, "erase-me"); frame(ui, &state, &s, false);
    click(ui, &state, &s, false, "AA:01", "Close"); assert(!state.selected_wifi[0] && !state.password[0]);
    frame(ui, &state, &s, false);
    click(ui, &state, &s, false, "AA:00", "Details"); frame(ui, &state, &s, false);
    click(ui, &state, &s, false, "AA:00", "Disconnect");
    assert(backend.pending && backend.request.type == ACT_WIFI_DISCONNECT && !strcmp(backend.request.arg, "wlan0")); reset_queue();
    strcpy(s.networks[1].security, "--"); frame(ui, &state, &s, false);
    click(ui, &state, &s, false, "AA:01", "Details"); frame(ui, &state, &s, false);
    click(ui, &state, &s, false, "AA:01", "Connect");
    assert(backend.pending && backend.request.type == ACT_WIFI_CONNECT && !backend.request.password[0]); reset_queue();
    state.page = 1; frame(ui, &state, &s, false); frame(ui, &state, &s, false);
    assert_row_within(ui, "BB:00", 300); assert_row_within(ui, "BB:01", 300);
    click(ui, &state, &s, false, "BB:01", "Connect");
    assert(backend.pending && backend.request.type == ACT_BT_CONNECT && !strcmp(backend.request.arg, "BB:01")); reset_queue();
    frame(ui, &state, &s, false); click(ui, &state, &s, false, "BB:00", "Disconnect");
    assert(backend.pending && backend.request.type == ACT_BT_DISCONNECT && !strcmp(backend.request.arg, "BB:00")); reset_queue();
    frame(ui, &state, &s, false); click(ui, &state, &s, false, "BB:01", "Details"); assert(!strcmp(state.selected_bt, "BB:01"));
    frame(ui, &state, &s, false); click(ui, &state, &s, false, "BB:01", "Pair");
    assert(backend.pending && backend.request.type == ACT_BT_PAIR && !strcmp(backend.request.arg, "BB:01")); reset_queue();
    frame(ui, &state, &s, false); click(ui, &state, &s, false, "BB:01", "Connect");
    assert(backend.pending && backend.request.type == ACT_BT_CONNECT && !strcmp(backend.request.arg, "BB:01")); reset_queue();
    s.bluetooth_available = 0; frame(ui, &state, &s, false); click(ui, &state, &s, false, "BB:01", "Connect"); assert(!backend.pending);
    s.bluetooth_available = 1; frame(ui, &state, &s, true); click(ui, &state, &s, true, "BB:01", "Connect"); assert(!backend.pending);
    frame(ui, &state, &s, false); click(ui, &state, &s, false, "BB:00", "Details");
    frame(ui, &state, &s, false); click(ui, &state, &s, false, "BB:00", "Disconnect");
    assert(backend.pending && backend.request.type == ACT_BT_DISCONNECT && !strcmp(backend.request.arg, "BB:00")); reset_queue();
    cui_set_viewport(ui, 600, 1200, 1); state.selected_bt[0] = 0;
    frame(ui, &state, &s, false); frame(ui, &state, &s, false); assert_row_within(ui, "BB:00", 600);
    state.page = 0; state.selected_wifi[0] = 0; frame(ui, &state, &s, false); frame(ui, &state, &s, false); assert_row_within(ui, "AA:01", 600);
    /* The 490px bar popup includes a sidebar, leaving much less than 490px for rows. */
    { DesktopState desktop = {0};
      cui_set_viewport(ui, 490, 1200, 1); state.page = 0; state.selected_wifi[0] = 0;
      cui_begin_frame(ui, 1.0f / 60); dashboard_shell(ui, &state, &s, &desktop, false); cui_end_frame(ui);
      cui_begin_frame(ui, 1.0f / 60); dashboard_shell(ui, &state, &s, &desktop, false); cui_end_frame(ui);
      assert_row_within(ui, "AA:00", 490); assert_row_within(ui, "AA:01", 490);
      state.page = 1; state.selected_bt[0] = 0;
      cui_begin_frame(ui, 1.0f / 60); dashboard_shell(ui, &state, &s, &desktop, false); cui_end_frame(ui);
      cui_begin_frame(ui, 1.0f / 60); dashboard_shell(ui, &state, &s, &desktop, false); cui_end_frame(ui);
      assert_row_within(ui, "BB:00", 490); assert_row_within(ui, "BB:01", 490); }
    cui_destroy(ui); cui_sw_destroy(r); puts("dashboard network and device list interactions passed");
    return 0;
}
