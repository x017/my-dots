/* Real CUI dot display rendered at the size used by the bar clock. */
#define main bar_main
#include "../bar.c"
#undef main
#include <assert.h>
#define DOT_CLOCK_WIDTH 62
#define DOT_CLOCK_HEIGHT 14
static void clock_dot_frame(cui_ctx *ui, const char *clock) {
    cui_begin_frame(ui, .016f); cui_dot_display(ui, clock, .pitch = 2, .width = CUI_FILL, .color = CUI_RGB(0xe9eff6)); cui_end_frame(ui);
}
int main(void) {
    unsigned char before[DOT_CLOCK_WIDTH*DOT_CLOCK_HEIGHT*4], after[sizeof before]; int i, lit=0;
    cui_sw_renderer *r=cui_sw_create(); cui_ctx *ui=cui_create(&(cui_ctx_desc){.renderer=cui_sw_iface(r),.theme=CUI_THEME_DARK});
    assert(r && ui); cui_theme_get(ui)->colors[CUI_TOKEN_BACKGROUND] = CUI_RGB(0x121417);
    cui_set_viewport(ui,DOT_CLOCK_WIDTH,DOT_CLOCK_HEIGHT,1);
    for(i=0;i<3;i++) clock_dot_frame(ui,"12:34");
    cui_sw_render(r,cui_get_draw_data(ui),before,DOT_CLOCK_WIDTH,DOT_CLOCK_HEIGHT,DOT_CLOCK_WIDTH*4,CUI_SW_BGRA);
    for(i=0;i<DOT_CLOCK_WIDTH*DOT_CLOCK_HEIGHT;i++) if(before[i*4]!=0x17 || before[i*4+1]!=0x14 || before[i*4+2]!=0x12) lit++;
    assert(lit>60 && lit<DOT_CLOCK_WIDTH*DOT_CLOCK_HEIGHT);
    for(i=0;i<3;i++) clock_dot_frame(ui,"12:35");
    cui_sw_render(r,cui_get_draw_data(ui),after,DOT_CLOCK_WIDTH,DOT_CLOCK_HEIGHT,DOT_CLOCK_WIDTH*4,CUI_SW_BGRA);
    assert(memcmp(before,after,sizeof before));
    cui_destroy(ui);cui_sw_destroy(r);puts("CUI bar clock renders the real time as a dot matrix");return 0;
}
