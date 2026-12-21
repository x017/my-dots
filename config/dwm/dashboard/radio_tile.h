/* CUI quick-setting tile shared by the overview and radio pages. The value is
 * a snapshot, not optimistic state: failed requests remain visibly unchanged. */
#ifndef DWM_DASHBOARD_RADIO_TILE_H
#define DWM_DASHBOARD_RADIO_TILE_H
static void dashboard_radio_tile(cui_ctx *ui, const char *label, const char *icon,
                                 const char *detail, bool enabled, bool disabled,
                                 bool wide, Action turn_on, Action turn_off) {
    bool next = enabled;
    cui_disabled_scope(ui, disabled) {
        if (cui_control_tile(ui, label, &next, .icon = icon, .detail = detail,
                             .wide = wide, .width = CUI_FILL))
            request_action(next ? turn_on : turn_off, NULL, NULL, 0);
    }
}
#endif
