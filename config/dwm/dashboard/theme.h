/* Use CUI's own dark theme and component defaults, as in the CUI gallery.
 * Native dwm chrome is styled separately. */
#ifndef DWM_DASHBOARD_THEME_H
#define DWM_DASHBOARD_THEME_H
static void style(cui_ctx *ui) {
    if (cui_get_theme_mode(ui) != CUI_THEME_DARK) cui_set_theme(ui, CUI_THEME_DARK);
}
#endif
