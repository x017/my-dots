/* Headless real CUI dock interactions and bounded workspace snapshot parsing. */
#define main cui_bar_program_main
#include "../bar.c"
#undef main
#include <assert.h>
static Window frame(cui_ctx *ui, Bar *b) {
    Window chosen; int close = 0;
    cui_begin_frame(ui, 1.0f/60); chosen = dock_page(ui, b, &close); cui_end_frame(ui);
    assert(!close); return chosen;
}
static Window click_at(cui_ctx *ui, Bar *b, cui_rect rect) {
    cui_input_mouse_move(ui, rect.x + rect.w/2, rect.y + rect.h/2); frame(ui,b);
    cui_input_mouse_button(ui, CUI_MOUSE_LEFT, true); frame(ui,b);
    cui_input_mouse_button(ui, CUI_MOUSE_LEFT, false); return frame(ui,b);
}
int main(void) {
    unsigned long payload[] = {DWM_DOCK_VERSION, 42, 4, 4,
        11, 0, DWM_DOCK_SELECTED, 12, 0, 0, 13, 1, DWM_DOCK_URGENT, 14, 0, 0};
    DockData d; Bar *b = calloc(1, sizeof *b); int i, close = 0;
    cui_sw_renderer *r = cui_sw_create(); cui_ctx *ui = cui_create(&(cui_ctx_desc){.renderer = cui_sw_iface(r), .theme = CUI_THEME_DARK});
    cui_rect dock, rect; Window result;
    assert(b && r && ui);
    assert(dock_decode(&d, payload, 16, 42, 0) && d.available && d.count == 3 && d.items[0].win == 11 && d.items[0].selected);
    assert(dock_decode(&d, payload, 16, 42, 1) && d.count == 1 && d.items[0].win == 13 && d.items[0].urgent);
    assert(!dock_decode(&d, payload, 16, 99, 0) && !dock_decode(&d, payload, 15, 42, 0));
    payload[7] = 11; assert(!dock_decode(&d, payload, 16, 42, 0)); payload[7] = 12;
    payload[6] = 4; assert(!dock_decode(&d, payload, 16, 42, 0)); payload[6] = 1;
    payload[2] = 8; assert(dock_decode(&d, payload, 16, 42, 0) && d.truncated); payload[2] = 4;
    assert(dock_focus_allowed(1, 1, 0, 0)); assert(!dock_focus_allowed(0, 1, 0, 0));
    assert(!dock_focus_allowed(1, 0, 0, 0)); assert(!dock_focus_allowed(1, 1, 1, 0)); assert(dock_focus_allowed(1, 1, 1, 1));
    { char out[5]; const unsigned char text[] = "abc\xc3\xa9"; dock_copy_title(out, sizeof out, text, sizeof text - 1); assert(!strcmp(out, "abc")); }
    assert(dock_decode(&b->dock_data, payload, 16, 42, 0)); b->popup_width = 560;
    for (i = 0; i < b->dock_data.count; i++) {
        snprintf(b->dock_data.items[i].title, sizeof b->dock_data.items[i].title, "Window %d", i + 1);
        strcpy(b->dock_data.items[i].class_name, i == 0 ? "Firefox" : "unknown");
    }
    assert(!strcmp(dock_icon("Firefox"), CUI_ICON_GLOBE)); assert(!strcmp(dock_icon("unknown"), CUI_ICON_GRID_3X3));
    style(ui); cui_set_reduced_motion(ui, true); cui_set_viewport(ui, 560, 520, 1);
    for (i=0; i<4; i++) frame(ui,b);
    dock = cui_get_rect(ui, cui_make_id(ui, "workspace-dock")); assert(dock.w > 0 && dock.x >= 0 && dock.x + dock.w <= 560);
    rect = (cui_rect){dock.x + 8, dock.y + 8, 40, 40};
    result = click_at(ui,b,rect); assert(result == 11);
    frame(ui,b); cui_push_id_int(ui, 1); rect = cui_get_rect(ui, cui_make_id(ui, "Focus")); cui_pop_id(ui);
    assert(rect.w > 0); result = click_at(ui,b,rect); assert(result == 12);
    b->dock_mouse_in_progress = 1; b->dock_press_generation = b->dock_generation = 3; b->dock_press_page = b->dock_page;
    assert(dock_click_valid(b, 12)); b->dock_generation++; assert(!dock_click_valid(b, 12));
    b->dock_press_generation = b->dock_generation; b->dock_page++; assert(!dock_click_valid(b, 12));
    b->dock_mouse_in_progress = 0; assert(dock_click_valid(b, 12) && !dock_click_valid(b, None));
    b->dock_page = 0; b->popup_width = 300; b->dock_data.count = 10;
    for (i=3; i<10; i++) { b->dock_data.items[i].win = i+20; strcpy(b->dock_data.items[i].title, "Other window"); }
    cui_set_viewport(ui, 300, 520, 1); for(i=0;i<4;i++) frame(ui,b);
    dock = cui_get_rect(ui, cui_make_id(ui, "workspace-dock")); assert(dock.w > 0 && dock.x >= 0 && dock.x + dock.w <= 300);
    rect = cui_get_rect(ui, cui_make_id(ui, "Next")); assert(rect.w > 0); click_at(ui,b,rect); frame(ui,b); assert(b->dock_page == 1);
    cui_begin_frame(ui, 1.0f/60); dock_page(ui,b,&close); cui_end_frame(ui); assert(!close);
    cui_destroy(ui); cui_sw_destroy(r); free(b); puts("workspace dock parsing, focus intent, pagination and stale-click guard passed"); return 0;
}
