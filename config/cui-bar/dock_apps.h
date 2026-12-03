/* Launchable dock entries come from installed Desktop Entry files, never shell
 * command strings. Set CUI_DOCK_APPS to colon-separated desktop file IDs. */
#ifndef CUI_BAR_DOCK_APPS_H
#define CUI_BAR_DOCK_APPS_H
#include "../dwm/dashboard/launcher_apps.h"
#include "../dwm/dashboard/launcher_exec.h"
#define DOCK_MAX_PINS 8
typedef struct { LauncherApp app; cui_texture texture; int width, height; } DockPin;
static const char *dock_basename(const char *path) { const char *p = strrchr(path, '/'); return p ? p + 1 : path; }
static int dock_pin_matches(const LauncherApp *app, const char *class_name) {
    char id[512]; size_t n;
    if (!class_name || !*class_name) return 0;
    if ((app->wmclass[0] && !strcasecmp(app->wmclass, class_name)) ||
        (app->binary[0] && !strcasecmp(app->binary, class_name))) return 1;
    snprintf(id, sizeof id, "%s", dock_basename(app->desktop)); n = strlen(id);
    if (n > 8 && !strcasecmp(id+n-8, ".desktop")) id[n-8] = 0;
    return !strcasecmp(id, class_name);
}
/* Freedesktop icon fallbacks: use available PNG assets (SVG is not decoded by
 * CUI's software renderer); live windows replace these with _NET_WM_ICON. */
static cui_texture dock_pin_icon(cui_ctx *ui, const char *icon, int *w, int *h) {
    static const char *const sizes[] = {"64x64", "128x128", "48x48", "256x256", "32x32"};
    const char *home = getenv("HOME"), *data = getenv("XDG_DATA_HOME"), *dirs = getenv("XDG_DATA_DIRS");
    char roots[2048], path[4096], *p, *save; size_t i;
    if (!icon || !*icon) return 0;
    if (icon[0] == '/') return cui_image_load(ui, icon, w, h);
    if (strchr(icon, '/') || strstr(icon, "..")) return 0;
    if (!dirs || !*dirs) dirs = "/usr/local/share:/usr/share";
    if (data && data[0]=='/') snprintf(roots,sizeof roots,"%s:%s",data,dirs);
    else if (home && *home) snprintf(roots,sizeof roots,"%s/.local/share:%s",home,dirs);
    else snprintf(roots,sizeof roots,"%s",dirs);
    for (p=strtok_r(roots,":",&save); p; p=strtok_r(NULL,":",&save)) {
        if (*p!='/') continue;
        for (i=0;i<sizeof sizes/sizeof *sizes;i++) {
            if (snprintf(path,sizeof path,"%s/icons/hicolor/%s/apps/%s.png",p,sizes[i],icon) >= (int)sizeof path) continue;
            if (access(path,R_OK)==0) { cui_texture t=cui_image_load(ui,path,w,h); if(t) return t; }
        }
        if (snprintf(path,sizeof path,"%s/pixmaps/%s.png",p,icon) < (int)sizeof path && access(path,R_OK)==0) {
            cui_texture t=cui_image_load(ui,path,w,h); if(t) return t;
        }
    }
    return 0;
}
static int dock_pins_load(cui_ctx *ui, DockPin *pins) {
    const char *configured=getenv("CUI_DOCK_APPS"); char ids[2048], *id, *save; int count=0, i;
    LauncherAppList *apps=calloc(1,sizeof *apps);
    if (!apps) return 0;
    if (!configured) configured="firefox.desktop:code-oss.desktop:com.mitchellh.ghostty.desktop:nemo.desktop";
    snprintf(ids,sizeof ids,"%s",configured); launcher_apps_read(apps);
    for(id=strtok_r(ids,":",&save);id && count<DOCK_MAX_PINS;id=strtok_r(NULL,":",&save)) {
        if (strchr(id,'/') || !*id) continue;
        for(i=0;i<apps->count;i++) if (!strcasecmp(dock_basename(apps->items[i].desktop),id)) {
            int j; for(j=0;j<count;j++) if(!strcmp(pins[j].app.desktop,apps->items[i].desktop)) break;
            if(j==count) { pins[count].app=apps->items[i]; pins[count].texture=dock_pin_icon(ui,pins[count].app.icon,&pins[count].width,&pins[count].height); count++; }
            break;
        }
    }
    free(apps); return count;
}
static void dock_pin_launch(const LauncherApp *app) {
    char args[LAUNCHER_ARGV][LAUNCHER_ARG], *argv[LAUNCHER_ARGV+3]; int i,n,k=0; pid_t child;
    n=launcher_exec_argv(app->exec,app->name,app->icon,app->desktop,args,LAUNCHER_ARGV);
    if(n<=0) { fprintf(stderr,"cui-bar: invalid desktop entry for %s\n",app->name); return; }
    if(app->terminal) { const char *terminal=getenv("TERMINAL"); argv[k++]=(char *)(terminal && *terminal ? terminal : "ghostty"); argv[k++]=(char *)"-e"; }
    for(i=0;i<n;i++) argv[k++]=args[i];
    argv[k]=NULL;
    child=fork(); if(child==0) { setsid(); execvp(argv[0],argv); fprintf(stderr,"cui-bar: could not start %s: %s\n",app->name,strerror(errno)); _exit(127); }
    if(child<0) fprintf(stderr,"cui-bar: could not start %s: %s\n",app->name,strerror(errno));
}
#endif
