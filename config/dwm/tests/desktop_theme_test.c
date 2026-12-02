#include <cui/cui.h>
#include <cui/cui_render.h>
#include <assert.h>
#include <stdio.h>
#include "../dashboard/theme.h"

static void is_rgb(cui_color c, unsigned rgb) {
    assert(c.r == (rgb >> 16 & 255));
    assert(c.g == (rgb >> 8 & 255));
    assert(c.b == (rgb & 255));
    assert(c.a == 255);
}
int main(void) {
    cui_sw_renderer *sw = cui_sw_create();
    cui_ctx *ui = cui_create(&(cui_ctx_desc){ .renderer = cui_sw_iface(sw), .theme = CUI_THEME_DARK });
    cui_theme *t;
    assert(sw && ui);
    style(ui); t = cui_theme_get(ui);
    is_rgb(t->colors[CUI_TOKEN_BACKGROUND], 0x090b0d);
    is_rgb(t->colors[CUI_TOKEN_SURFACE], 0x12141a);
    is_rgb(t->colors[CUI_TOKEN_FOREGROUND], 0xe9eff6);
    is_rgb(t->colors[CUI_TOKEN_ACCENT], 0x7fa8c9);
    is_rgb(t->colors[CUI_TOKEN_CONTROL_ON], 0x7fa8c9);
    is_rgb(t->colors[CUI_TOKEN_DANGER], 0xb86a6a);
    assert(t->radius_panel == 12 && t->radius_surface == 14);
    /* The configured palette must survive a normal first CUI frame. */
    cui_set_viewport(ui, 320, 240, 1);
    cui_begin_frame(ui, 1.0f / 60); cui_end_frame(ui);
    is_rgb(cui_theme_get(ui)->colors[CUI_TOKEN_ACCENT], 0x7fa8c9);
    cui_destroy(ui); cui_sw_destroy(sw);
    puts("desktop palette and geometry applied to CUI theme");
    return 0;
}
