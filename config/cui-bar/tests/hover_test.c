/* Render every bar hover with real CUI layout and synthetic service data. */
#define main cui_bar_program_main
#include "../bar.c"
#undef main
#include <assert.h>

static void frame(cui_ctx *ui, Bar *b) {
    cui_begin_frame(ui, 1.0f / 60); tooltip_content(ui, b); cui_end_frame(ui);
}
int main(void) {
    const int kinds[] = {TIP_CPU, TIP_MEMORY, TIP_TEMP, TIP_BATTERY, TIP_WEATHER, TIP_SOUND, TIP_NETWORK,
                         TIP_BT, TIP_CLOCK, TIP_LANGUAGE, TIP_LOCK, TIP_DASHBOARD, TIP_ISLAND};
    int widths[] = {280, 340}; int k, z, i; Bar b = {0};
    cui_sw_renderer *r = cui_sw_create();
    cui_ctx *ui = cui_create(&(cui_ctx_desc){.renderer = cui_sw_iface(r), .theme = CUI_THEME_DARK});
    assert(r && ui); style(ui); cui_set_reduced_motion(ui, true);
    b.weather.configured = b.weather.available = 1; b.weather.temperature = 18.5; b.weather.code = 2;
    b.cpu = 53; b.memory = 40; b.battery = 80; b.temperature = 42;
    b.memory_total_kb = 16 * 1048576UL; b.memory_used_kb = 6 * 1048576UL;
    b.core_count = b.core_seen = MAX_CPU_THREADS;
    for (i = 0; i < MAX_CPU_THREADS; i++) { b.core_id[i] = i; b.core_load[i] = i % 100; }
    b.network_available = b.snapshot.bluetooth_available = b.snapshot.bluetooth_enabled = b.snapshot.connected_known = 1;
    b.snapshot.audio_available = 1; b.snapshot.volume = 60;
    strcpy(b.snapshot.wifi_device, "wlan0"); b.snapshot.networks_count = 1; b.snapshot.networks[0].active = 1;
    memset(b.snapshot.networks[0].ssid, 'W', sizeof b.snapshot.networks[0].ssid - 1);
    b.island.player_available = b.island.notifications_available = 1;
    memset(b.island.title, 'T', sizeof b.island.title - 1); strcpy(b.language, "FA");
    for (z = 0; z < 2; z++) for (k = 0; k < (int)(sizeof kinds / sizeof kinds[0]); k++) {
        unsigned char *pixels; int changed = 0, width = widths[z], height;
        b.tooltip_kind = kinds[k]; b.tooltip_width = width;
        height = b.tooltip_kind == TIP_CLOCK ? 410 : b.tooltip_kind == TIP_CPU ? 348 :
                 b.tooltip_kind == TIP_MEMORY ? 145 : b.tooltip_kind == TIP_BATTERY ? 120 : 104;
        b.tooltip_height = height; cui_set_viewport(ui, width, height, 1);
        frame(ui, &b); frame(ui, &b);
        if (b.tooltip_kind == TIP_CPU || b.tooltip_kind == TIP_MEMORY || b.tooltip_kind == TIP_BATTERY) {
            cui_rect gauge = cui_get_rect(ui, cui_make_id(ui, "usage"));
            assert(gauge.w > 0 && gauge.x >= 0 && gauge.x + gauge.w <= width && gauge.y + gauge.h <= height);
        }
        if (b.tooltip_kind == TIP_CLOCK) {
            cui_rect cal = cui_get_rect(ui, cui_make_id(ui, "hover-calendar"));
            assert(cal.w > 0 && cal.x >= 0 && cal.x + cal.w <= width && cal.y + cal.h <= height - 20);
        }
        pixels = calloc((size_t)width * height, 4); assert(pixels);
        cui_sw_render(r, cui_get_draw_data(ui), pixels, width, height, width * 4, CUI_SW_RGBA);
        for (i = 0; i < width * height; i++) if (pixels[i * 4] != 0x12 || pixels[i * 4 + 1] != 0x17 || pixels[i * 4 + 2] != 0x1b) changed++;
        assert(changed > 100); free(pixels);
    }
    b.tooltip_width = 340; b.tooltip_height = 348;
    assert(hover_cpu_cols(340) == 3 && hover_cpu_limit(&b) == 24);
    b.tooltip_height = 180; assert(hover_cpu_limit(&b) <= 3);
    b.tooltip_height = 100; assert(hover_cpu_limit(&b) == 0);
    b.cpu = b.memory = b.battery = -1;
    b.tooltip_kind = TIP_CPU; b.tooltip_height = 180; cui_set_viewport(ui, 340, 180, 1); frame(ui, &b);
    b.tooltip_kind = TIP_MEMORY; frame(ui, &b);
    b.tooltip_kind = TIP_BATTERY; frame(ui, &b);
    cui_destroy(ui); cui_sw_destroy(r);
    puts("all hover panels render at narrow and normal widths; CPU rows are bounded"); return 0;
}
