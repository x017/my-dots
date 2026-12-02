/* Font setup shared by the dashboard and the application launcher. */
#ifndef DWM_DASHBOARD_UI_FONTS_H
#define DWM_DASHBOARD_UI_FONTS_H

/* CUI's bundled proportional fonts are the gallery defaults. The optional
 * override remains available; Persian fallback is independent of this choice. */
static void ui_fonts_setup(cui_ctx *ui) {
    const char *override = getenv("DWM_DASHBOARD_FONT");
    if (override && *override) {
        cui_font font = cui_font_load_file(ui, override);
        if (font >= 0) {
            cui_font_set_role(ui, CUI_FONT_BODY, font);
            cui_font_set_role(ui, CUI_FONT_MEDIUM, font);
            cui_font_set_role(ui, CUI_FONT_DISPLAY, font);
        }
    }
    cui_persian_fallback(ui);
}

#endif
