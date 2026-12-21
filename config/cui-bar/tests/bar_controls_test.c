/* Exercise the real, compact CUI bar widgets at the layout's hit positions. */
#define main cui_bar_program_main
#include "../bar.c"
#undef main
#include <assert.h>
static int frame(cui_ctx *ui, Bar *b) {
    int a; cui_begin_frame(ui, .016f); a = bar_frame(ui, b); cui_end_frame(ui); return a;
}
static int click(cui_ctx *ui, Bar *b, float x) {
    cui_input_mouse_move(ui, x, 14); frame(ui, b);
    cui_input_mouse_button(ui, CUI_MOUSE_LEFT, true); assert(frame(ui, b) == BAR_NONE);
    cui_input_mouse_button(ui, CUI_MOUSE_LEFT, false); return frame(ui, b);
}
int main(void) {
    int widths[] = {800, 850, 1280, 1920}, i; Bar b = {0};
    cui_sw_renderer *renderer = cui_sw_create();
    cui_ctx *ui = cui_create(&(cui_ctx_desc){.renderer = cui_sw_iface(renderer), .theme = CUI_THEME_DARK});
    assert(ui && renderer); style(ui); cui_theme_get(ui)->control_sm = 22;
    cui_theme_get(ui)->text_sm = 11; cui_theme_get(ui)->radius_control = 6; cui_set_reduced_motion(ui, true);
    b.tag_count = 9; b.active = 1; b.occupied = 3; b.tray_width = 68;
    b.island.player_available = 1; b.snapshot.audio_available = 1; b.snapshot.volume = 65;
    b.snapshot.bluetooth_available = 1; b.snapshot.bluetooth_enabled = 1; b.network_available = 1; b.ethernet = 1;
    strcpy(b.language, "EN"); strcpy(b.clock, "12:34"); strcpy(b.island.title, "Song");
    for (i = 0; i < 4; i++) {
        Layout l; b.width = widths[i]; l = layout(&b); cui_set_viewport(ui, b.width, HEIGHT, 1);
        frame(ui, &b); frame(ui, &b);
        assert(click(ui, &b, l.tags + 14) == BAR_TAG_BASE);
        assert(click(ui, &b, l.tags + 28 * 4 + 14) == BAR_TAG_BASE + 4);
        assert(click(ui, &b, l.dashboard + 16) == BAR_DASHBOARD);
        assert(click(ui, &b, l.audio + 31) == BAR_AUDIO);
        assert(click(ui, &b, l.network + l.network_width / 2) == BAR_NETWORK);
        assert(click(ui, &b, l.bluetooth + 27) == BAR_BLUETOOTH);
        assert(click(ui, &b, l.language + 17) == BAR_LANGUAGE);
        assert(click(ui, &b, l.clock + CLOCK_CELL_WIDTH / 2) == BAR_CLOCK);
        assert(click(ui, &b, l.lock + 14) == BAR_LOCK);
        if (l.island_width >= 100) {
            assert(click(ui, &b, l.island + 12) == BAR_ISLAND);
            assert(click(ui, &b, l.island + l.island_width - 55) == BAR_PREVIOUS);
            assert(click(ui, &b, l.island + l.island_width - 33) == BAR_TOGGLE);
            assert(click(ui, &b, l.island + l.island_width - 11) == BAR_NEXT);
            b.island.player_available = 0; frame(ui, &b);
            assert(click(ui, &b, l.island + l.island_width - 33) == BAR_NONE);
            b.island.player_available = 1;
        }
    }
    /* Alternate runtime layouts retain music and system-control hit targets. */
    for (i = 1; i <= 2; i++) {
        Layout l; b.bar_layout = i; b.width = 1280; l = layout(&b);
        cui_set_viewport(ui, b.width, HEIGHT, 1); frame(ui, &b); frame(ui, &b);
        assert(click(ui, &b, l.dashboard + 16) == BAR_DASHBOARD);
        assert(click(ui, &b, l.audio + 31) == BAR_AUDIO);
        assert(click(ui, &b, l.clock + CLOCK_CELL_WIDTH/2) == BAR_CLOCK);
        assert(l.island_width >= 100);
        assert(click(ui, &b, l.island + l.island_width - 33) == BAR_TOGGLE);
        if (i == 2) assert(!l.stats);
    }
    b.bar_layout = 0;
    /* Track and SSID text cannot change button identities or break UTF-8. */
    {
        Layout l = layout(&b); const char *s = "سلام song"; int pos;
        strcpy(b.snapshot.wifi_device, "wlan0"); b.snapshot.networks_count = 1;
        b.snapshot.networks[0].active = 1; strcpy(b.snapshot.networks[0].ssid, "Studio ### network");
        frame(ui, &b); frame(ui, &b);
        assert(click(ui, &b, l.network + l.network_width / 2) == BAR_NETWORK);
        for (pos = 0; pos < 24; pos++) {
            const char *visible = bar_scroll_text(ui, s, 1, pos * .5, 1);
            assert(visible >= s && visible <= s + strlen(s));
            assert(!*visible || ((unsigned char)*visible & 0xc0) != 0x80);
        }
    }
    /* Different monitor contexts must not inherit each other's active press. */
    {
        cui_ctx *other = cui_create(&(cui_ctx_desc){.renderer = cui_sw_iface(renderer), .theme = CUI_THEME_DARK});
        Layout l = layout(&b); assert(other); style(other); cui_theme_get(other)->control_sm = 22;
        cui_theme_get(other)->text_sm = 11; cui_set_viewport(other, b.width, HEIGHT, 1);
        frame(other, &b); frame(other, &b);
        cui_input_mouse_move(ui, l.audio + 31, 14); frame(ui, &b);
        cui_input_mouse_button(ui, CUI_MOUSE_LEFT, true); frame(ui, &b);
        assert(click(other, &b, l.network + l.network_width/2) == BAR_NETWORK);
        cui_input_mouse_button(ui, CUI_MOUSE_LEFT, false); assert(frame(ui, &b) == BAR_AUDIO);
        cui_destroy(other);
    }
    cui_destroy(ui); cui_sw_destroy(renderer); puts("CUI bar controls and per-monitor input passed"); return 0;
}
