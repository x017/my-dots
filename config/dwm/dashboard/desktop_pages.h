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

/* A topology signature prevents a pending drag from targeting a different
 * output after hotplug, reordering, resolution changes or a resized board. */
static unsigned long long display_signature(const DesktopState *d, int width) {
    unsigned long long h = 1469598103934665603ULL; int i; const unsigned char *p;
#define DISPLAY_HASH(v) do { h ^= (unsigned int)(v); h *= 1099511628211ULL; } while (0)
    DISPLAY_HASH(width); DISPLAY_HASH(d->output_count);
    for (i = 0; i < d->output_count; i++) {
        const DisplayOutput *o = &d->outputs[i];
        for (p = (const unsigned char *)o->name; *p; p++) DISPLAY_HASH(*p);
        DISPLAY_HASH(0); DISPLAY_HASH(o->active); DISPLAY_HASH(o->x); DISPLAY_HASH(o->y);
        DISPLAY_HASH(o->w); DISPLAY_HASH(o->h);
    }
#undef DISPLAY_HASH
    return h ? h : 1;
}
static void display_draft_reset(UIState *state) {
    memcpy(state->display_rects, state->display_original, sizeof state->display_rects);
    state->display_dirty = state->display_dragging = 0;
    state->display_source = state->display_dest = -1;
}
/* Snap to the closest edge of a different active output. This deliberately
 * matches xrandr's left/right/above/below alignment, not arbitrary offsets. */
static int display_snap(UIState *state, const DesktopState *d, int source) {
    float best = 0; int i, side, target = -1, direction = 0;
    cui_rect m = state->display_rects[source];
    for (i = 0; i < d->output_count; i++) {
        cui_rect t; float dx, dy, score, x[4], y[4];
        if (i == source || !d->outputs[i].active) continue;
        t = state->display_original[i];
        x[0] = t.x - m.w; y[0] = t.y;
        x[1] = t.x + t.w; y[1] = t.y;
        x[2] = t.x; y[2] = t.y - m.h;
        x[3] = t.x; y[3] = t.y + t.h;
        for (side = 0; side < 4; side++) {
            dx = m.x - x[side]; dy = m.y - y[side]; score = dx*dx + dy*dy;
            if (target < 0 || score < best) { best = score; target = i; direction = side; }
        }
    }
    if (target < 0) return 0;
    state->display_dest = target; state->display_side = direction;
    { cui_rect t = state->display_original[target];
      if (direction == 0) { m.x = t.x - m.w; m.y = t.y; }
      if (direction == 1) { m.x = t.x + t.w; m.y = t.y; }
      if (direction == 2) { m.x = t.x; m.y = t.y - m.h; }
      if (direction == 3) { m.x = t.x; m.y = t.y + t.h; }
    }
    state->display_rects[source] = m; return 1;
}
static void display_board(cui_ctx *ui, UIState *state, const DesktopState *d, int selected, bool busy) {
    cui_rect viewport = cui_get_rect(ui, cui_make_id(ui, "display-board"));
    float width = viewport.w > 40 ? viewport.w : 240;
    cui_rect area = { 0, 0, width, 184 };
    unsigned long long signature = display_signature(d, (int)width);
    int i, activated, moved = -1, multiple = 0;
    if (signature != state->display_signature) {
        if (state->display_dirty) copystr(state->display_notice, sizeof state->display_notice, "Displays changed; drag again.");
        state->display_signature = signature;
        for (i = 0; i < DESKTOP_OUTPUTS; i++)
            state->display_original[i] = i < d->output_count ? display_map_rect(d, area, i) : (cui_rect){0};
        display_draft_reset(state);
    }
    if (cui_board_begin(ui, "display-board", &state->display_board_view,
                        .width = CUI_FILL, .height = CUI_PX(184),
                        .read_only = busy || (state->display_dirty && !state->display_dragging), .no_connect = true)) {
        while (cui_board_activated(ui, &activated, NULL, NULL)) {
            int found = -1;
            for (i = 0; i < d->output_count; i++) {
                if (d->outputs[i].active && display_board_id(d->outputs[i].name) == activated) {
                    if (found >= 0) { found = -1; break; }
                    found = i;
                }
            }
            if (found >= 0) copystr(state->display_output, sizeof state->display_output, d->outputs[found].name);
        }
        for (i = 0; i < d->output_count; i++) {
            cui_rect before = state->display_rects[i]; int j, collision = 0;
            const DisplayOutput *o = &d->outputs[i];
            if (before.w <= 0 || before.h <= 0) continue;
            for (j = 0; j < d->output_count; j++)
                if (j != i && d->outputs[j].active && display_board_id(o->name) == display_board_id(d->outputs[j].name)) collision = 1;
            cui_board_item(ui, display_board_id(o->name), &state->display_rects[i], .fixed_size = true, .locked = collision,
                           .border = i == selected ? CUI_COLOR_INFO : CUI_COLOR_BORDER,
                           .border_width = i == selected ? 2 : 1, .pad = 5) {
                cui_text(ui, o->name, .width = CUI_FILL, .size = 10, .nowrap = true);
                if (o->primary) cui_text(ui, "Primary", .size = 9, .color = CUI_COLOR_TEXT_SECONDARY);
            }
            if (state->display_rects[i].x != before.x || state->display_rects[i].y != before.y) {
                if (moved >= 0) multiple = 1; else moved = i;
            }
        }
        cui_board_end(ui);
    }
    if (multiple || (moved >= 0 && state->display_dirty && state->display_source != moved)) {
        display_draft_reset(state);
        copystr(state->display_notice, sizeof state->display_notice, "Move one monitor at a time.");
    } else if (moved >= 0) {
        state->display_source = moved; state->display_dirty = state->display_dragging = 1;
        state->display_notice[0] = 0;
        copystr(state->display_output, sizeof state->display_output, d->outputs[moved].name);
    }
    if (state->display_dragging && !cui_mouse_down(ui, CUI_MOUSE_LEFT)) {
        state->display_dragging = 0;
        if (!display_snap(state, d, state->display_source)) display_draft_reset(state);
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
    int i, selected = 0, shown = 0, others_count = 0, target = 0, rotate = 0, mapped = 0, active_count = 0;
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
    for (i = 0; i < d->output_count; i++) if (d->outputs[i].active) active_count++;
    mapped = active_count > 1 && display_map_bounds(d, &minx, &miny, &maxx, &maxy);
    if (!mapped && state->display_signature) {
        if (state->display_dirty)
            copystr(state->display_notice, sizeof state->display_notice, "Displays changed; drag again.");
        display_draft_reset(state);
        state->display_signature = 0;
    }

    cui_card(ui, .width = CUI_FILL, .pad = 16, .gap = 12) {
        cui_text(ui, "Displays", .font = CUI_FONT_MEDIUM, .size = 16);
        cui_secondary(ui, d->xrandr_available ? "The map shows how the monitors are arranged." : "xrandr is unavailable.");
        if (mapped) {
            cui_secondary(ui, "Drag one monitor next to another, then apply. It snaps to the nearest edge; drag empty space to pan.");
            display_board(ui, state, d, selected, busy);
            if (state->display_dirty && !state->display_dragging && state->display_source >= 0 && state->display_dest >= 0) {
                char placement[280];
                snprintf(placement, sizeof placement, "%s %s %s", d->outputs[state->display_source].name,
                         relations[state->display_side], d->outputs[state->display_dest].name);
                cui_text(ui, placement, .size = 11, .color = CUI_COLOR_TEXT_SECONDARY);
                cui_row(ui, .width = CUI_FILL, .gap = 8, .wrap = true) {
                    if (cui_button(ui, "Apply placement", .size = CUI_SIZE_SM, .variant = CUI_BUTTON_PRIMARY, .disabled = busy)) {
                        snprintf(params, sizeof params, "%s %s", relations[state->display_side], d->outputs[state->display_dest].name);
                        if (request_action(ACT_DISPLAY_ARRANGE, d->outputs[state->display_source].name, params, 0)) {
                            display_draft_reset(state);
                            copystr(state->display_notice, sizeof state->display_notice, "Applying monitor placement...");
                        }
                    }
                    if (cui_button(ui, "Discard placement", .size = CUI_SIZE_SM, .variant = CUI_BUTTON_GHOST)) {
                        display_draft_reset(state); state->display_notice[0] = 0;
                    }
                }
            }
            if (state->display_notice[0]) cui_text(ui, state->display_notice, .size = 11, .color = CUI_COLOR_TEXT_SECONDARY);
        } else if (cur) {
            cui_secondary(ui, "Enable a second monitor to arrange displays by dragging.");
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
