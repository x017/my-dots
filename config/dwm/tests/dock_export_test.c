/* Run the real visible-client exporter against synthetic monitor lists. */
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
typedef struct Client Client; typedef struct Monitor Monitor;
struct Client { Window win; unsigned int tags; int isurgent; Monitor *mon; Client *next; };
struct Monitor { int num; unsigned int tagset[2], seltags; Client *clients, *sel; Monitor *next; };
#define ISVISIBLE(c) ((c)->tags & (c)->mon->tagset[(c)->mon->seltags])
static Monitor *mons, *selmon; static Display *dpy = (Display *)1;
static Window wmcheckwin = 42, root = 1; static Atom dockatom = 77;
#include "../dock_export.h"
static unsigned long captured[4 + DWM_DOCK_MAX_WINDOWS * 3]; static int count;
int XChangeProperty(Display *d, Window w, Atom p, Atom type, int format, int mode, const unsigned char *data, int n) {
    assert(d == dpy && w == root && p == dockatom && type == XA_CARDINAL && format == 32 && mode == PropModeReplace);
    assert(n <= (int)(sizeof captured / sizeof captured[0])); memcpy(captured, data, (size_t)n * sizeof(long)); count = n; return 0;
}
int main(void) {
    Monitor a = {.num=0,.tagset={1,0}}, b = {.num=1,.tagset={2,0}};
    Client c1 = {.win=11,.tags=1,.mon=&a}, c2 = {.win=12,.tags=2,.mon=&a}, c3 = {.win=13,.tags=2,.mon=&b,.isurgent=1};
    Client lots[130]; int i;
    mons=&a; selmon=&a; a.next=&b; a.clients=&c1; a.sel=&c1; c1.next=&c2; b.clients=b.sel=&c3;
    publishdock(); assert(count==10 && captured[0]==1 && captured[1]==42 && captured[2]==2 && captured[3]==2);
    assert(captured[4]==11 && captured[5]==0 && captured[6]==DWM_DOCK_SELECTED);
    assert(captured[7]==13 && captured[8]==1 && captured[9]==DWM_DOCK_URGENT);
    a.tagset[0]=2; selmon=&b; publishdock(); assert(captured[4]==12 && captured[6]==0);
    assert(captured[9]==(DWM_DOCK_SELECTED|DWM_DOCK_URGENT));
    memset(lots,0,sizeof lots); b.next=NULL; a.next=NULL; a.sel=NULL; a.tagset[0]=1; a.clients=lots;
    for(i=0;i<130;i++){lots[i].win=(Window)(i+20);lots[i].tags=1;lots[i].mon=&a;lots[i].next=i<129?&lots[i+1]:NULL;}
    publishdock(); assert(captured[2]==130 && captured[3]==DWM_DOCK_MAX_WINDOWS && count==4 + DWM_DOCK_MAX_WINDOWS*3);
    assert(dock_unreserve_allowed(22,22) && !dock_unreserve_allowed(0,0) && !dock_unreserve_allowed(22,23));
    assert(dock_focus_allowed(1,1,0,0) && !dock_focus_allowed(0,1,0,0) && !dock_focus_allowed(1,0,0,0) && !dock_focus_allowed(1,1,1,0));
    assert(dock_reserve_geometry(0,0,1920,1080,580,992,760,80,1)==88);
    assert(dock_reserve_geometry(-1920,0,1920,1080,-1350,992,760,80,1)==88);
    assert(!dock_reserve_geometry(0,0,1920,1080,580,992,760,80,0));
    assert(!dock_reserve_geometry(0,0,1920,1080,1900,992,760,80,1));
    assert(!dock_reserve_geometry(0,0,1920,1080,580,100,760,80,1));
    assert(dock_reserve_geometry(0,0,1920,1080,580,928,760,144,1)==88);
    assert(!dock_reserve_geometry(0,0,1920,1080,580,1050,760,80,1));
    puts("visible workspace windows, selected monitor and bounded export passed"); return 0;
}
