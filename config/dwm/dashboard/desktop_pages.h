/* Shared CUI display page: a to-scale layout map plus full per-monitor
 * settings. Shared by the optional CUI dashboard and the bar's popup. */
#include <limits.h>

/* One rectangle per connected output, scaled to fit, positioned exactly as
 * xrandr reports them. An output that is switched off has no geometry. */
static int display_map_bounds(const DesktopState *d, int *minx, int *miny, int *maxx, int *maxy) {
    int i, found = 0;
    *minx = *miny = INT_MAX; *maxx = *maxy = INT_MIN;
    for (i = 0; i < d->output_count; i++) {
        const DisplayOutput *o = &d->outputs[i];
        if (!o->active || o->w <= 0 || o->h <= 0) continue;
        found = 1;
        if (o->x < *minx) *minx = o->x;
        if (o->y < *miny) *miny = o->y;
        if (o->x + o->w > *maxx) *maxx = o->x + o->w;
        if (o->y + o->h > *maxy) *maxy = o->y + o->h;
    }
    return found;
}

/* Shared by the painter and by click testing, so both agree. Rectangles are in
 * the same coordinate space as the canvas rectangle that was passed in. */
static cui_rect display_map_rect(const DesktopState *d, cui_rect area, int i) {
    cui_rect r = {0, 0, 0, 0};
    int minx, miny, maxx, maxy;
    float scale, spanx, spany, ox, oy;
    const DisplayOutput *o;
    if (i < 0 || i >= d->output_count) return r;
    o = &d->outputs[i];
    if (!o->active || o->w <= 0 || o->h <= 0) return r;
    if (!display_map_bounds(d, &minx, &miny, &maxx, &maxy)) return r;
    spanx = (float)(maxx - minx); spany = (float)(maxy - miny);
    if (spanx <= 0 || spany <= 0 || area.w < 20 || area.h < 34) return r;
    scale = (area.w - 16) / spanx;
    if ((area.h - 34) / spany < scale) scale = (area.h - 34) / spany;
    if (scale <= 0) return r;
    ox = area.x + 8 + ((area.w - 16) - spanx * scale) / 2;
    oy = area.y + 8 + ((area.h - 34) - spany * scale) / 2;
    r.x = ox + (o->x - minx) * scale; r.y = oy + (o->y - miny) * scale;
    r.w = o->w * scale; r.h = o->h * scale;
    return r;
}

/* Stable IDs prevent a queued board activation from targeting a different
 * monitor if xrandr changes the order of outputs between frames. */
static int display_board_id(const char *name) {
    unsigned int hash = 2166136261u;
    const unsigned char *p = (const unsigned char *)name;
    while (*p) { hash ^= *p++; hash *= 16777619u; }
    return (int)(hash & 0x7fffffffu) + ((hash & 0x7fffffffu) == 0);
}

/* Read-only CUI board mirrors xrandr geometry. The actual arrange controls
 * below are explicit; dragging this board only pans the view. */
static void display_board(cui_ctx *ui, UIState *state, const DesktopState *d, int selected) {
    cui_rect viewport = cui_get_rect(ui, cui_make_id(ui, "display-board"));
    float width = viewport.w > 40 ? viewport.w : 240;
    cui_rect area = { 0, 0, width, 184 };
    int i, activated;
    if (cui_board_begin(ui, "display-board", &state->display_board_view,
                        .width = CUI_FILL, .height = CUI_PX(184), .read_only = true, .no_connect = true)) {
        while (cui_board_activated(ui, &activated, NULL, NULL)) {
            int found = -1;
            for (i = 0; i < d->output_count; i++) {
                if (d->outputs[i].active && display_board_id(d->outputs[i].name) == activated) {
                    if (found >= 0) { found = -1; break; } /* ambiguous hash: ignore */
                    found = i;
                }
            }
            if (found >= 0) copystr(state->display_output, sizeof state->display_output, d->outputs[found].name);
        }
        for (i = 0; i < d->output_count; i++) {
            const DisplayOutput *o = &d->outputs[i];
            cui_rect rect = display_map_rect(d, area, i);
            if (rect.w <= 0 || rect.h <= 0) continue;
            cui_board_item(ui, display_board_id(o->name), &rect, .locked = true,
                           .border = i == selected ? CUI_COLOR_INFO : CUI_COLOR_BORDER,
                           .border_width = i == selected ? 2 : 1, .pad = 5) {
                cui_text(ui, o->name, .width = CUI_FILL, .size = 10, .nowrap = true);
                if (o->primary) cui_text(ui, "Primary", .size = 9, .color = CUI_COLOR_TEXT_SECONDARY);
            }
        }
        cui_board_end(ui);
    }
}

static void display_page(cui_ctx *ui, UIState *state, const DesktopState *d, bool busy) {
    static const char *const layout_items[] = { "Extend", "Mirror" };
    static const char *const relations[] = { "left-of", "right-of", "above", "below" };
    static const char *const relation_labels[] = { "Place left", "Place right", "Place above", "Place below" };
    static const char *const rotate_items[] = { "Normal", "Left", "Right", "Inverted" };
    static const char *const rotations[] = { "normal", "left", "right", "inverted" };
    static const char *const scale_items[] = { "100%", "125%", "150%", "175%", "200%" };
    static const char *const scales[] = { "1x1", "0.8x0.8", "0.6667x0.6667", "0.5714x0.5714", "0.5x0.5" };
    const DisplayOutput *cur = NULL;
    const char *others[DESKTOP_OUTPUTS];
    char id[160], params[160], heading[192], status[192];
    int i, selected = 0, shown = 0, others_count = 0, target = 0, rotate = 0, mapped = 0;
    int minx, miny, maxx, maxy;

    if (!state->display_output[0] && d->output_count) copystr(state->display_output, sizeof state->display_output, d->outputs[0].name);
    for (i = 0; i < d->output_count; i++)
        if (!strcmp(d->outputs[i].name, state->display_output)) { selected = i; cur = &d->outputs[i]; break; }
    if (!cur && d->output_count) { selected = 0; cur = &d->outputs[0]; copystr(state->display_output, sizeof state->display_output, cur->name); }
    for (i = 0; i < d->output_count; i++)
        if (cur && strcmp(d->outputs[i].name, cur->name)) others[others_count++] = d->outputs[i].name;
    for (i = 0; i < others_count; i++)
        if (!strcmp(others[i], state->display_target)) { target = i; break; }
    if (!others_count) target = 0;
    mapped = d->output_count > 1 && display_map_bounds(d, &minx, &miny, &maxx, &maxy);

    cui_card(ui, .width = CUI_FILL, .pad = 16, .gap = 12) {
        cui_text(ui, "Displays", .font = CUI_FONT_MEDIUM, .size = 16);
        cui_secondary(ui, d->xrandr_available ? "The map shows how the monitors are arranged." : "xrandr is unavailable.");
        if (mapped) {
            cui_secondary(ui, "Double-click a monitor, or press Enter on it, to select. Drag empty space to pan; scroll to zoom.");
            display_board(ui, state, d, selected);
        } else if (d->output_count == 1 && cur) {
            cui_secondary(ui, "One monitor connected; arrangement needs a second one.");
        }
        cui_row(ui, .width = CUI_FILL, .gap = 8, .wrap = true) {
            for (i = 0; i < d->output_count; i++) {
                cui_id_scope(ui, d->outputs[i].name) {
                    snprintf(id, sizeof id, "%s%s%s", d->outputs[i].name, d->outputs[i].primary ? " · primary" : "",
                             d->outputs[i].active ? "" : " · off");
                    if (cui_button(ui, id, .size = CUI_SIZE_SM, .selected = i == selected))
                        copystr(state->display_output, sizeof state->display_output, d->outputs[i].name);
                }
            }
        }
        if (!d->output_count && d->xrandr_available) cui_secondary(ui, "No connected monitors found.");
    }

    if (cur) {
        snprintf(heading, sizeof heading, "%s · arrangement", cur->name);
        if (cur->active) snprintf(status, sizeof status, "%d × %d at %d,%d  ·  rotated %s", cur->w, cur->h, cur->x, cur->y, cur->rotation);
        else snprintf(status, sizeof status, "Switched off  ·  rotated %s", cur->rotation);
        cui_card(ui, .width = CUI_FILL, .pad = 16, .gap = 12) {
            cui_text(ui, heading, .font = CUI_FONT_MEDIUM, .size = 15);
            cui_text(ui, status, .size = 12, .color = CUI_COLOR_TEXT_SECONDARY);
            cui_secondary(ui, "Arrangement, rotation, scale and power apply immediately and are not restored at login.");
            cui_disabled_scope(ui, busy) {
                if (others_count) {
                    cui_row(ui, .width = CUI_FILL, .align = CUI_ALIGN_CENTER, .gap = 10, .wrap = true) {
                        cui_segmented(ui, "layout-mode", layout_items, 2, &state->display_layout, .size = CUI_SIZE_SM);
                        cui_select(ui, "arrange-target", others, others_count, &target, .width = CUI_PX(150));
                    }
                    if (state->display_layout) {
                        if (cui_button(ui, "Mirror these two monitors", .size = CUI_SIZE_SM)) {
                            snprintf(params, sizeof params, "same-as %s", others[target]);
                            request_action(ACT_DISPLAY_ARRANGE, cur->name, params, 0);
                        }
                        cui_secondary(ui, "Both show the same picture; the second one follows the first.");
                    } else {
                        cui_row(ui, .width = CUI_FILL, .gap = 8, .wrap = true) {
                            for (i = 0; i < 4; i++) {
                                cui_id_scope(ui, relations[i]) {
                                    if (cui_button(ui, relation_labels[i], .size = CUI_SIZE_SM)) {
                                        snprintf(params, sizeof params, "%s %s", relations[i], others[target]);
                                        request_action(ACT_DISPLAY_ARRANGE, cur->name, params, 0);
                                    }
                                }
                            }
                        }
                        cui_secondary(ui, "Extends the desktop: each monitor keeps its own picture.");
                    }
                } else {
                    cui_secondary(ui, "Connect a second monitor to mirror or extend.");
                }
                cui_row(ui, .width = CUI_FILL, .align = CUI_ALIGN_CENTER, .gap = 10, .wrap = true) {
                    for (i = 0; i < 4; i++) if (!strcmp(cur->rotation, rotations[i])) rotate = i;
                    cui_text(ui, "Rotation", .size = 12, .color = CUI_COLOR_TEXT_SECONDARY);
                    if (cui_segmented(ui, "rotation", rotate_items, 4, &rotate, .size = CUI_SIZE_SM))
                        request_action(ACT_DISPLAY_ROTATE, cur->name, rotations[rotate], 0);
                }
                cui_row(ui, .width = CUI_FILL, .align = CUI_ALIGN_CENTER, .gap = 10, .wrap = true) {
                    cui_text(ui, "UI scale", .size = 12, .color = CUI_COLOR_TEXT_SECONDARY);
                    cui_segmented(ui, "scale-preset", scale_items, 5, &state->display_scale, .size = CUI_SIZE_SM);
                    if (cui_button(ui, "Apply scale", .size = CUI_SIZE_SM))
                        request_action(ACT_DISPLAY_SCALE, cur->name, scales[state->display_scale % 5], 0);
                }
                cui_row(ui, .width = CUI_FILL, .align = CUI_ALIGN_CENTER, .gap = 18, .wrap = true) {
                    bool primary = cur->primary != 0, enabled = cur->active != 0;
                    if (cui_switch(ui, "Primary monitor", &primary, .disabled = cur->primary != 0))
                        request_action(ACT_DISPLAY_PRIMARY, cur->name, "", 0);
                    if (cui_switch(ui, "Enabled", &enabled, .description = "Off keeps the monitor connected but blanked."))
                        request_action(ACT_DISPLAY_POWER, cur->name, "", enabled ? 1 : 0);
                }
            }
        }
    }

    cui_column(ui, .width = CUI_FILL, .gap = 3) {
        cui_text(ui, "Resolution & refresh rate", .font = CUI_FONT_MEDIUM, .size = 15);
        cui_secondary(ui, "Successful changes are restored at the next session.");
    }
    for (i = 0; i < d->mode_count; i++) {
        const DisplayMode *m = &d->modes[i];
        if (!cur || strcmp(m->output, cur->name)) continue;
        shown++; snprintf(id, sizeof id, "mode-%d", i);
        cui_id_scope(ui, id) {
            cui_card(ui, .width = CUI_FILL, .pad = 14, .gap = 8) {
                cui_row(ui, .width = CUI_FILL, .align = CUI_ALIGN_CENTER, .gap = 10) {
                    cui_column(ui, .width = CUI_FILL, .gap = 4) {
                        cui_text(ui, m->mode, .font = CUI_FONT_MEDIUM, .size = 14);
                        cui_textf(ui, "%s Hz  ·  %s", m->rate, m->current ? "Currently active" : "Available");
                    }
                    if (cui_button(ui, m->current ? "Active" : "Apply", .size = CUI_SIZE_SM, .disabled = busy || m->current)) {
                        snprintf(params, sizeof params, "%s %s", m->mode, m->rate);
                        request_action(ACT_DISPLAY_APPLY, m->output, params, 0);
                    }
                }
            }
        }
    }
    if (!shown) cui_card(ui, .width = CUI_FILL, .pad = 16) {
        cui_secondary(ui, "No modes available for this monitor.");
    }
}
