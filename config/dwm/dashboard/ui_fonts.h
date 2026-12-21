/* Match dwm's fontconfig monospace face across the CUI surfaces. */
#ifndef DWM_DASHBOARD_UI_FONTS_H
#define DWM_DASHBOARD_UI_FONTS_H
static void ui_fonts_setup_override(cui_ctx *ui, const char *override) {
    static int searched;
    static char path[2048];
    cui_font font = -1;
    if (override && *override) font = cui_font_load_file(ui, override);
    if (font < 0) {
        if (!searched) {
            char *end; char *cmd[] = {"fc-match", "-f", "%{file}\n", "monospace:size=10", NULL};
            searched = 1;
            if (run_command(cmd, NULL, path, sizeof path, 2000) == 0 && (end = strchr(path, '\n'))) *end = 0;
            if (!path[0] || access(path, R_OK) != 0) path[0] = 0;
        }
        if (path[0]) font = cui_font_load_file(ui, path);
    }
    if (font >= 0) {
        cui_font_set_role(ui, CUI_FONT_BODY, font);
        cui_font_set_role(ui, CUI_FONT_MEDIUM, font);
        cui_font_set_role(ui, CUI_FONT_DISPLAY, font);
        cui_font_set_role(ui, CUI_FONT_MONO, font);
    }
    cui_persian_fallback(ui);
}
static inline void ui_fonts_setup(cui_ctx *ui) { ui_fonts_setup_override(ui, getenv("DWM_DASHBOARD_FONT")); }
#endif
