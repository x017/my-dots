#define main cui_bar_program_main
#include "../bar.c"
#undef main
#include <assert.h>
int main(void) {
    char dir[]="/tmp/dock-apps-XXXXXX", path[512], appdir[512], marker[512];
    FILE *f; int n,status; DockPin pins[DOCK_MAX_PINS]={0};
    cui_sw_renderer *r=cui_sw_create(); cui_ctx *ui=cui_create(&(cui_ctx_desc){.renderer=cui_sw_iface(r)});
    assert(ui && r && mkdtemp(dir));
    snprintf(appdir,sizeof appdir,"%s/applications",dir); assert(!mkdir(appdir,0700));
    snprintf(marker,sizeof marker,"%s/ran",dir);
    snprintf(path,sizeof path,"%s/run-app",dir); f=fopen(path,"w"); assert(f); fprintf(f,"#!/bin/sh\nprintf '%%s' \"$1\" > '%s'\n",marker); fclose(f); assert(!chmod(path,0700));
    { char desktop[512]; snprintf(desktop,sizeof desktop,"%s/applications/test.desktop",dir);
      f=fopen(desktop,"w"); assert(f); fprintf(f,"[Desktop Entry]\nType=Application\nName=Example\nExec=%s \"safe argument\"\nStartupWMClass=ExampleClass\n",path); fclose(f); }
    setenv("XDG_DATA_HOME",dir,1); setenv("XDG_DATA_DIRS",dir,1); setenv("CUI_DOCK_APPS","test.desktop:missing.desktop:test.desktop",1);
    n=dock_pins_load(ui,pins); assert(n==1 && !strcmp(pins[0].app.name,"Example"));
    assert(dock_pin_matches(&pins[0].app,"exampleclass") && !dock_pin_matches(&pins[0].app,"other"));
    dock_pin_launch(&pins[0].app); assert(wait(&status)>0 && WIFEXITED(status) && WEXITSTATUS(status)==0);
    f=fopen(marker,"r"); assert(f); assert(fgets(path,sizeof path,f) && !strcmp(path,"safe argument")); fclose(f);
    snprintf(path,sizeof path,"%s/applications/test.desktop",dir); unlink(path); snprintf(path,sizeof path,"%s/run-app",dir); unlink(path); unlink(marker); rmdir(appdir); rmdir(dir);
    cui_destroy(ui); cui_sw_destroy(r); puts("pinned desktop entries, class matching and argv launching passed"); return 0;
}
