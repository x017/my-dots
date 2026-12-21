#define main bar_main
#include "../bar.c"
#undef main
#include <assert.h>
static Snapshot snapshot;
static DesktopState desktop;
static void frame(cui_ctx *ui, UIState *st) {
    cui_begin_frame(ui, .016f); dashboard_shell(ui, st, &snapshot, &desktop, false); cui_end_frame(ui);
}
static void nav(cui_ctx *ui, UIState *st, const char *name, int compact, int expected, int width) {
    cui_rect r; cui_push_id(ui, name); r = cui_get_rect(ui, cui_make_id(ui, compact ? "" : name)); cui_pop_id(ui);
    assert(r.w > 0 && r.x >= 0 && r.x + r.w <= width && r.y >= 0 && r.y + r.h <= 650);
    cui_input_mouse_move(ui, r.x + r.w/2, r.y + r.h/2); frame(ui,st);
    cui_input_mouse_button(ui,CUI_MOUSE_LEFT,true); frame(ui,st);
    cui_input_mouse_button(ui,CUI_MOUSE_LEFT,false); frame(ui,st); frame(ui,st); assert(st->page == expected);
}
int main(void) {
    const int widths[] = {360,490,760}; int i;
    cui_sw_renderer *r=cui_sw_create(); cui_ctx *ui=cui_create(&(cui_ctx_desc){.renderer=cui_sw_iface(r),.theme=CUI_THEME_DARK});
    UIState st={.page=4}; assert(r && ui); style(ui); cui_set_reduced_motion(ui,true);
    for(i=0;i<3;i++) {
        int w=widths[i], compact=w<620; cui_set_viewport(ui,w,650,1); st.page=4; frame(ui,&st); frame(ui,&st);
        nav(ui,&st,"Wi-Fi",compact,0,w); nav(ui,&st,"Display",compact,3,w);
        nav(ui,&st,"Appearance",compact,5,w); nav(ui,&st,"Wallpaper",compact,6,w);
        { cui_rect r = cui_get_rect(ui, cui_make_id(ui, "Browse wallpapers"));
          assert(r.w > 0 && r.y + r.h <= 650);
          cui_input_mouse_move(ui,r.x+r.w/2,r.y+r.h/2); frame(ui,&st);
          cui_input_mouse_button(ui,CUI_MOUSE_LEFT,true); frame(ui,&st);
          cui_input_mouse_button(ui,CUI_MOUSE_LEFT,false); frame(ui,&st);
          assert(st.wallpaper_requested); st.wallpaper_requested = false; }
        nav(ui,&st,"Overview",compact,4,w); nav(ui,&st,"Bluetooth",compact,1,w);
    }
    cui_destroy(ui); cui_sw_destroy(r); puts("responsive dashboard navigation passed"); return 0;
}
