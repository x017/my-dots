#define main cui_bar_program_main
#include "../bar.c"
#undef main
#include <assert.h>
static void verify(cui_ctx *ui) {
    float a=cui_measure_text(ui,CUI_FONT_BODY,14,"iiii",-1).width;
    float b=cui_measure_text(ui,CUI_FONT_BODY,14,"WWWW",-1).width;
    assert(a>0 && fabsf(a-b)<0.01f);
    a=cui_measure_text(ui,CUI_FONT_MONO,14,"iiii",-1).width;
    b=cui_measure_text(ui,CUI_FONT_MONO,14,"WWWW",-1).width;
    assert(a>0 && fabsf(a-b)<0.01f);
}
int main(void) {
    const char *font="/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf";
    char dir[]="/tmp/cui-font-test-XXXXXX", script[512]; FILE *f;
    cui_sw_renderer *r; cui_ctx *u;
    if(access(font,R_OK)) { puts("font fixture unavailable; font test skipped"); return 0; }
    assert(mkdtemp(dir)); snprintf(script,sizeof script,"%s/fc-match",dir);
    f=fopen(script,"w"); assert(f); fprintf(f,"#!/bin/sh\nprintf '%%s\\n' '%s'\n",font); fclose(f); assert(!chmod(script,0700));
    setenv("PATH",dir,1); unsetenv("CUI_PERSIAN_FONT"); signal(SIGCHLD,SIG_DFL);
    r=cui_sw_create(); u=cui_create(&(cui_ctx_desc){.renderer=cui_sw_iface(r)}); assert(u && r);
    ui_fonts_setup_override(u,NULL); verify(u); cui_destroy(u);
    /* Cached font discovery must still work after the bar starts auto-reaping. */
    signal(SIGCHLD,SIG_IGN); unlink(script);
    u=cui_create(&(cui_ctx_desc){.renderer=cui_sw_iface(r)}); assert(u);
    ui_fonts_setup_override(u,NULL); verify(u); cui_destroy(u); cui_sw_destroy(r); rmdir(dir);
    puts("fontconfig monospace face is shared by CUI roles and cached"); return 0;
}
