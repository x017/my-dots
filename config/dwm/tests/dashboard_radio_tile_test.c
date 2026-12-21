/* Headless interaction test of the actual CUI control tiles, without running
 * NetworkManager, BlueZ, X11, or changing a real radio. */
#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <cui/cui.h>
#include <cui/cui_render.h>
#include <cui/cui_icons.h>

typedef enum { ACT_WIFI_ON, ACT_WIFI_OFF, ACT_BT_ON, ACT_BT_OFF } Action;
static Action last_action;
static int requests;
static bool request_action(Action a, const char *arg, const char *pw, int value) {
    assert(!arg && !pw && !value); last_action = a; requests++; return true;
}
#include "../dashboard/radio_tile.h"

typedef struct { bool wifi, bt, disabled; cui_id wifi_id, bt_id; } State;
static void frame(cui_ctx *ui, State *s) {
    cui_begin_frame(ui, 1.0f / 60);
    cui_box(ui, .dir = CUI_GRID, .columns = 2, .width = CUI_PX(400), .gap = 10) {
        s->wifi_id = cui_make_id(ui, "Wi-Fi");
        dashboard_radio_tile(ui, "Wi-Fi", CUI_ICON_WIFI, s->wifi ? "Connected" : "Off", s->wifi,
                             s->disabled, false, ACT_WIFI_ON, ACT_WIFI_OFF);
        s->bt_id = cui_make_id(ui, "Bluetooth");
        dashboard_radio_tile(ui, "Bluetooth", CUI_ICON_LINK, s->bt ? "On" : "Off", s->bt,
                             s->disabled, false, ACT_BT_ON, ACT_BT_OFF);
    }
    cui_end_frame(ui);
}
static void click(cui_ctx *ui, State *s, cui_id id) {
    cui_rect r = cui_get_rect(ui, id);
    assert(r.w > 80 && r.h >= 64);
    cui_input_mouse_move(ui, r.x + r.w / 2, r.y + r.h / 2); frame(ui, s);
    cui_input_mouse_button(ui, CUI_MOUSE_LEFT, true); frame(ui, s);
    cui_input_mouse_button(ui, CUI_MOUSE_LEFT, false); frame(ui, s);
}
int main(void) {
    cui_sw_renderer *renderer = cui_sw_create();
    cui_ctx *ui = cui_create(&(cui_ctx_desc){ .renderer = cui_sw_iface(renderer) });
    State s = {0};
    assert(renderer && ui);
    cui_set_viewport(ui, 400, 300, 1); cui_set_reduced_motion(ui, true);
    frame(ui, &s); frame(ui, &s);
    { cui_rect a = cui_get_rect(ui, s.wifi_id), b = cui_get_rect(ui, s.bt_id);
      assert(a.w > 0 && b.x >= a.x + a.w && b.x + b.w <= 400.1f); }
    click(ui, &s, s.wifi_id); assert(requests == 1 && last_action == ACT_WIFI_ON);
    /* Snapshot has not changed; a failed request must not invent an on state. */
    click(ui, &s, s.wifi_id); assert(requests == 2 && last_action == ACT_WIFI_ON);
    s.wifi = true; frame(ui, &s);
    click(ui, &s, s.wifi_id); assert(requests == 3 && last_action == ACT_WIFI_OFF);
    click(ui, &s, s.bt_id); assert(requests == 4 && last_action == ACT_BT_ON);
    s.bt = true; frame(ui, &s);
    click(ui, &s, s.bt_id); assert(requests == 5 && last_action == ACT_BT_OFF);
    s.disabled = true; frame(ui, &s);
    click(ui, &s, s.wifi_id); click(ui, &s, s.bt_id); assert(requests == 5);
    cui_destroy(ui); cui_sw_destroy(renderer);
    puts("dashboard radio tiles: clicks, snapshot state and disabled controls passed");
    return 0;
}
