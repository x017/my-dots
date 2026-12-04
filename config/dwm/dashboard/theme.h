/* CUI's components and interaction model, with colors from this desktop's
 * dwm/Waybar "Editor Dark" palette. Shared by the dashboard and bar. */
#ifndef DWM_DASHBOARD_THEME_H
#define DWM_DASHBOARD_THEME_H
static void style(cui_ctx *ui) {
    cui_theme *t;
    if (cui_get_theme_mode(ui) != CUI_THEME_DARK) cui_set_theme(ui, CUI_THEME_DARK);
    t = cui_theme_get(ui);
    t->colors[CUI_TOKEN_BACKGROUND] = CUI_RGB(0x090b0d);
    t->colors[CUI_TOKEN_SURFACE] = CUI_RGB(0x12141a);
    t->colors[CUI_TOKEN_SURFACE_RAISED] = CUI_RGB(0x181a1e);
    t->colors[CUI_TOKEN_SURFACE_MUTED] = CUI_RGB(0x1e2228);
    t->colors[CUI_TOKEN_FOREGROUND] = CUI_RGB(0xe9eff6);
    t->colors[CUI_TOKEN_TEXT_SECONDARY] = CUI_RGB(0xadbac7);
    t->colors[CUI_TOKEN_TEXT_MUTED] = CUI_RGB(0x8a949e);
    t->colors[CUI_TOKEN_BORDER] = CUI_RGB(0x2d3035);
    t->colors[CUI_TOKEN_BORDER_SUBTLE] = CUI_RGB(0x1e2025);
    t->colors[CUI_TOKEN_BORDER_STRONG] = CUI_RGB(0x64778d);
    t->colors[CUI_TOKEN_ACCENT] = CUI_RGB(0x7fa8c9);
    t->colors[CUI_TOKEN_ACCENT_STRONG] = CUI_RGB(0xa8c8e0);
    t->colors[CUI_TOKEN_ACCENT_SUBTLE] = CUI_RGBA(0x7fa8c92c);
    t->colors[CUI_TOKEN_ACCENT_FOREGROUND] = CUI_RGB(0x090b0d);
    t->colors[CUI_TOKEN_INFO] = CUI_RGB(0x7fa8c9);
    t->colors[CUI_TOKEN_DANGER] = CUI_RGB(0xb86a6a);
    t->colors[CUI_TOKEN_CONTROL_ON] = CUI_RGB(0x7fa8c9);
    t->colors[CUI_TOKEN_CONTROL_GLYPH] = CUI_RGB(0x090b0d);
    t->colors[CUI_TOKEN_CONTROL_TRACK] = CUI_RGB(0x353d47);
    t->colors[CUI_TOKEN_CONTROL_TRACK_HOVER] = CUI_RGB(0x465361);
    t->colors[CUI_TOKEN_CONTROL_THUMB] = CUI_RGB(0xe9eff6);
    t->colors[CUI_TOKEN_CONTROL_THUMB_ON] = CUI_RGB(0xe9eff6);
    t->colors[CUI_TOKEN_HOVER] = CUI_RGBA(0xe9eff610);
    t->colors[CUI_TOKEN_ACTIVE] = CUI_RGBA(0xe9eff61b);
    t->colors[CUI_TOKEN_FOCUS_RING] = CUI_RGB(0x7fa8c9);
    t->tone_sky = CUI_RGB(0x7fa8c9);
    /* Keep CUI's control geometry and behavior; temper the larger panels to
     * sit comfortably alongside dwm's 10px gaps and the compact bar. */
    t->radius_panel = 12;
    t->radius_surface = 14;
}
#endif
