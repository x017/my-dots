/* Desktop appearance controls. Changes are staged until explicitly applied. */
#ifndef DWM_APPEARANCE_PAGE_H
#define DWM_APPEARANCE_PAGE_H
static void appearance_draft_load(UIState *state) {
    appearance_load(&state->appearance_draft);
    state->appearance_accent = CUI_RGB(state->appearance_draft.accent);
    state->appearance_loaded = true;
}
static void appearance_preview(cui_ctx *ui, const Appearance *a, cui_color accent) {
    const AppearancePreset *p = &appearance_presets[a->preset];
    cui_column(ui, .width = CUI_FILL, .pad = 14, .gap = 9, .radius = 12, .bg = CUI_RGB(p->background)) {
        cui_row(ui, .width = CUI_FILL, .height = CUI_PX(27), .pad_x = 8, .gap = 7,
                .align = CUI_ALIGN_CENTER, .radius = 6, .bg = CUI_RGB(p->raised)) {
            cui_text(ui, "1  2  3", .font = CUI_FONT_MONO, .size = 10, .color = CUI_RGB(p->foreground));
            cui_spacer(ui);
            cui_icon(ui, CUI_ICON_MUSIC, 11, accent);
            cui_text(ui, "Now playing", .size = 10, .color = CUI_RGB(p->secondary));
            cui_spacer(ui);
            cui_text(ui, "12:34", .font = CUI_FONT_MONO, .size = 10, .color = CUI_RGB(p->foreground));
        }
        cui_row(ui, .width = CUI_FILL, .gap = 8) {
            cui_column(ui, .width = CUI_GROW(1), .height = CUI_PX(58), .pad = 10, .gap = 3,
                       .radius = 7, .bg = CUI_RGB(p->surface)) {
                cui_text(ui, "Your workspace", .size = 11, .font = CUI_FONT_MEDIUM, .color = CUI_RGB(p->foreground));
                cui_text(ui, "A little more you", .size = 10, .color = CUI_RGB(p->secondary));
            }
            cui_box(ui, .width = CUI_PX(5), .height = CUI_PX(58), .radius = 3, .bg = accent) { }
        }
    }
}
static void appearance_page(cui_ctx *ui, UIState *state) {
    int i;
    if (!state->appearance_loaded) appearance_draft_load(state);
    cui_column(ui, .width = CUI_FILL, .gap = 4) {
        cui_text(ui, "Appearance", .font = CUI_FONT_MEDIUM, .size = 22);
        cui_secondary(ui, "Make the desktop feel like yours.");
    }
    cui_text(ui, "PREVIEW", .size = 10, .color = CUI_COLOR_TEXT_MUTED);
    appearance_preview(ui, &state->appearance_draft, state->appearance_accent);
    cui_column(ui, .width = CUI_FILL, .gap = 3) {
        cui_text(ui, "Color palette", .font = CUI_FONT_MEDIUM, .size = 15);
        cui_secondary(ui, "Choose a foundation, then make the accent your own.");
    }
    cui_box(ui, .dir = CUI_GRID, .columns = 2, .width = CUI_FILL, .gap = 8) {
        for (i = 0; i < DWM_APPEARANCE_COUNT; i++) {
            cui_id_scope(ui, appearance_presets[i].name) {
                if (cui_button(ui, appearance_presets[i].name, .width = CUI_FILL,
                               .selected = state->appearance_draft.preset == i)) {
                    state->appearance_draft = appearance_preset(i);
                    state->appearance_accent = CUI_RGB(state->appearance_draft.accent);
                    state->appearance_message[0] = 0;
                }
            }
        }
    }
    cui_text(ui, appearance_presets[state->appearance_draft.preset].detail, .size = 11, .color = CUI_COLOR_TEXT_SECONDARY);
    cui_row(ui, .width = CUI_FILL, .gap = 14, .align = CUI_ALIGN_CENTER, .wrap = true) {
        cui_column(ui, .width = CUI_GROW(1), .gap = 3) {
            cui_text(ui, "Accent color", .font = CUI_FONT_MEDIUM, .size = 14);
            cui_secondary(ui, "Controls, highlights and focused window borders.");
        }
        cui_color_picker(ui, "desktop-accent", &state->appearance_accent);
    }
    if (state->zen_active)
        cui_secondary(ui, "Zen keeps its quiet monochrome palette until you exit it.");
    cui_row(ui, .width = CUI_FILL, .gap = 8, .wrap = true) {
        if (cui_button(ui, "Apply colors", .variant = CUI_BUTTON_PRIMARY)) {
            Appearance a = state->appearance_draft;
            a.accent = (unsigned)state->appearance_accent.r << 16 | (unsigned)state->appearance_accent.g << 8 | state->appearance_accent.b;
            if (appearance_save(a)) {
                state->appearance_draft = a;
                if (!state->zen_active) style(ui);
                if (appearance_notify()) copystr(state->appearance_message, sizeof state->appearance_message, "Colors applied and saved.");
                else copystr(state->appearance_message, sizeof state->appearance_message, "Saved; restart the desktop to apply.");
            } else copystr(state->appearance_message, sizeof state->appearance_message, "Could not save colors. Check your configuration directory.");
        }
        if (cui_button(ui, "Revert", .variant = CUI_BUTTON_GHOST)) {
            appearance_draft_load(state); state->appearance_message[0] = 0;
        }
    }
    if (state->appearance_message[0]) cui_text(ui, state->appearance_message, .size = 11, .color = CUI_COLOR_TEXT_SECONDARY);
    cui_text(ui, "Affects dwm borders and CUI surfaces. Other apps and wallpaper keep their own settings.",
             .width = CUI_FILL, .size = 11, .color = CUI_COLOR_TEXT_MUTED);
}
#endif
