/* Real CUI interaction, responsive layout, persistence and Zen coexistence. */
#define main bar_main
#include "../bar.c"
#undef main
#include "../../dwm/dashboard/launcher_theme.h"
#include <assert.h>
#include <sys/stat.h>
static Snapshot snap;
static DesktopState desktop;
static void frame(cui_ctx *ui, UIState *s) {
    cui_begin_frame(ui, .016f); dashboard_shell(ui, s, &snap, &desktop, false); cui_end_frame(ui);
}
static void click(cui_ctx *ui, UIState *s, const char *label, const char *scope) {
    cui_rect r;
    if (scope) cui_push_id(ui, scope);
    r = cui_get_rect(ui, cui_make_id(ui, label));
    if (scope) cui_pop_id(ui);
    assert(r.w > 0 && r.h > 0 && r.x >= 0 && r.x + r.w <= cui_viewport_size(ui).x);
    assert(r.y >= 0 && r.y + r.h <= cui_viewport_size(ui).y);
    cui_input_mouse_move(ui,r.x+r.w/2,r.y+r.h/2); frame(ui,s);
    cui_input_mouse_button(ui,CUI_MOUSE_LEFT,true); frame(ui,s);
    cui_input_mouse_button(ui,CUI_MOUSE_LEFT,false); frame(ui,s); frame(ui,s);
}
static void click_fraction(cui_ctx *ui, UIState *s, const char *id, float fraction) {
    cui_rect r = cui_get_rect(ui, cui_make_id(ui, id));
    assert(r.w > 0 && r.y >= 0 && r.y + r.h <= cui_viewport_size(ui).y);
    cui_input_mouse_move(ui, r.x + r.w * fraction, r.y + r.h / 2); frame(ui,s);
    cui_input_mouse_button(ui, CUI_MOUSE_LEFT, true); frame(ui,s);
    cui_input_mouse_button(ui, CUI_MOUSE_LEFT, false); frame(ui,s); frame(ui,s);
}
int main(void) {
    char tmp[] = "/tmp/dwm-appearance-XXXXXX", base[PATH_MAX], dir[PATH_MAX], path[PATH_MAX];
    const int widths[] = {360, 490, 760}; int i;
    Appearance a; UIState state = {.page=5}; struct stat info; FILE *f;
    cui_sw_renderer *r = cui_sw_create(); cui_ctx *ui = cui_create(&(cui_ctx_desc){.renderer=cui_sw_iface(r),.theme=CUI_THEME_DARK});
    assert(mkdtemp(tmp)); assert(!setenv("XDG_CONFIG_HOME", tmp, 1)); unsetenv("DISPLAY");
    assert(!appearance_load(&a) && a.preset == 0 && a.accent == 0x7fa8c9);
    assert(r && ui); style(ui); cui_set_reduced_motion(ui,true);
    for (i=0;i<3;i++) {
        cui_rect picker; cui_set_viewport(ui,widths[i],720,1); frame(ui,&state); frame(ui,&state);
        picker=cui_get_rect(ui,cui_make_id(ui,"desktop-accent")); assert(picker.w > 0 && picker.x >= 0 && picker.x+picker.w <= widths[i]);
        click(ui,&state,"Graphite","Graphite"); assert(state.appearance_draft.preset==1);
        click(ui,&state,"Midnight","Midnight"); assert(state.appearance_draft.preset==2);
    }
    /* Save a custom accent, verify applied tokens and atomic saved settings. */
    state.appearance_accent=CUI_RGB(0xc187a3); click(ui,&state,"Apply changes",NULL);
    assert(appearance_load(&a) && a.preset==2 && a.accent==0xc187a3);
    assert(cui_theme_get(ui)->colors[CUI_TOKEN_BACKGROUND].b==0x18);
    assert(cui_theme_get(ui)->colors[CUI_TOKEN_ACCENT].r==0xc1);
    launcher_theme(ui);
    assert(cui_theme_get(ui)->colors[CUI_TOKEN_BACKGROUND].b == 0x35);
    assert(cui_theme_get(ui)->colors[CUI_TOKEN_ACCENT].r == 0xc1);
    style(ui);
    assert(appearance_paths(base,dir,path,sizeof path) && stat(path,&info)==0 && (info.st_mode & 077)==0);
    click(ui,&state,"Ember","Ember"); click(ui,&state,"Revert",NULL);
    assert(state.appearance_draft.preset==2 && state.appearance_accent.r==0xc1);
    /* The real segmented controls update an independent bar palette/layout. */
    click_fraction(ui,&state,"appearance-tab",.8f); assert(state.appearance_tab == 1);
    click(ui,&state,"Graphite","Graphite"); assert(state.appearance_draft.bar_preset == 1);
    state.bar_accent = CUI_RGB(0xe9b48a); frame(ui,&state); frame(ui,&state);
    click_fraction(ui,&state,"bar-layout",.85f); assert(state.appearance_draft.bar_layout == 2);
    click(ui,&state,"Apply changes",NULL);
    assert(appearance_load(&a) && a.preset == 2 && a.bar_preset == 1 && a.bar_accent == 0xe9b48a && a.bar_layout == 2);
    style_bar(ui); assert(cui_theme_get(ui)->colors[CUI_TOKEN_BACKGROUND].r == 0x0e);
    assert(cui_theme_get(ui)->colors[CUI_TOKEN_ACCENT].r == 0xe9);
    style(ui); assert(cui_theme_get(ui)->colors[CUI_TOKEN_BACKGROUND].b == 0x18);
    click(ui,&state,"Match desktop",NULL); click_fraction(ui,&state,"appearance-tab",.2f);
    assert(state.appearance_tab == 0);
    /* Saving while Zen is active never changes the Zen theme until exit. */
    zen_style(ui,1); state.zen_active=true; click(ui,&state,"Editor","Editor"); click(ui,&state,"Apply changes",NULL);
    assert(appearance_load(&a) && a.preset==0); assert(cui_theme_get(ui)->colors[CUI_TOKEN_BACKGROUND].r==0x0e);
    zen_style(ui,0); assert(cui_theme_get(ui)->colors[CUI_TOKEN_BACKGROUND].r==0x09);
    f=fopen(path,"w"); assert(f); fputs("v1 1 aabbcc\n",f); fclose(f);
    assert(appearance_load(&a) && a.preset == 1 && a.accent == 0xaabbcc && a.bar_preset == -1 && a.bar_layout == 0);
    f=fopen(path,"w"); assert(f); fputs("v2 1 123456 3 aabbcc 9\n",f); fclose(f); assert(!appearance_load(&a));
    f=fopen(path,"w"); assert(f); fputs("v1 99 ffffff\n",f); fclose(f);
    assert(!appearance_load(&a) && a.preset==0);
    f=fopen(path,"w"); assert(f); fputs("v1 1 ff0000 extra\n",f); fclose(f); assert(!appearance_load(&a));
    f=fopen(path,"w"); assert(f); fputs("v1 1 123456\nextra\n",f); fclose(f); assert(!appearance_load(&a));
    a=appearance_preset(0); a.accent=0x1000000; assert(!appearance_save(a));
    unlink(path); rmdir(dir); rmdir(tmp); cui_destroy(ui); cui_sw_destroy(r);
    puts("appearance controls, responsive layout, persistence and Zen passed"); return 0;
}
