#define main cui_bar_program_main
#include "../bar.c"
#undef main
#include <assert.h>
static Window frame(cui_ctx *ui, DesktopDock *d, int *list) {
    Window w; *list=0; cui_begin_frame(ui,1.0f/60); w=desktop_dock_component(ui,d,list); cui_end_frame(ui); return w;
}
static Window click(cui_ctx *ui, DesktopDock *d, cui_rect r, int *list) {
    cui_input_mouse_move(ui,r.x+r.w/2,r.y+r.h/2); frame(ui,d,list);
    cui_input_mouse_button(ui,CUI_MOUSE_LEFT,true); frame(ui,d,list);
    cui_input_mouse_button(ui,CUI_MOUSE_LEFT,false); return frame(ui,d,list);
}
int main(void) {
    DesktopDock *d=calloc(1,sizeof *d); cui_sw_renderer *r=cui_sw_create();
    cui_ctx *ui=cui_create(&(cui_ctx_desc){.renderer=cui_sw_iface(r),.theme=CUI_THEME_DARK});
    int i,list,w; cui_rect surface;
    assert(d && ui && r); d->data.available=1; d->data.count=14;
    for(i=0;i<14;i++) {d->data.items[i].win=i+10; strcpy(d->data.items[i].title,"Window"); strcpy(d->data.items[i].class_name,"Firefox");}
    style(ui); cui_set_reduced_motion(ui,true);
    for(w=300;w<=760;w+=460) {
        d->width=w; d->page=0; cui_set_viewport(ui,w,DESKTOP_DOCK_HEIGHT,1);
        for(i=0;i<4;i++) frame(ui,d,&list);
        surface=cui_get_rect(ui,cui_make_id(ui,"desktop-dock"));
        assert(surface.w>0 && surface.x>=0 && surface.x+surface.w<=w && surface.y>=0 && surface.y+surface.h<=DESKTOP_DOCK_HEIGHT);
        assert(d->hit_count==1+desktop_dock_capacity(w));
        assert(d->hit[0].w>0 && d->hit[1].w>0);
        assert(click(ui,d,d->hit[1],&list)==10 && !list);
        assert(click(ui,d,d->hit[0],&list)==None && list);
        d->page=1; for(i=0;i<3;i++) frame(ui,d,&list);
        assert(click(ui,d,d->hit[1],&list)==10+(Window)desktop_dock_capacity(w));
    }
    d->width=120; d->page=0; cui_set_viewport(ui,120,DESKTOP_DOCK_HEIGHT,1);
    for(i=0;i<4;i++) frame(ui,d,&list);
    surface=cui_get_rect(ui,cui_make_id(ui,"desktop-dock"));
    assert(surface.x>=0 && surface.x+surface.w<=120 && surface.y>=0 && surface.y+surface.h<=DESKTOP_DOCK_HEIGHT);
    /* The default CUI tooltip has room above a magnified item, and survives
     * conversion to a shaped-window mask without a surrounding rectangle. */
    { int bytes = (560 + 7)/8, y, x, top = 0, outside = 0;
      unsigned char *pixels=calloc(560 * DESKTOP_DOCK_HEIGHT, 4), *mask=calloc(bytes * DESKTOP_DOCK_HEIGHT, 1);
      cui_color bg; assert(pixels && mask);
      d->width=560; d->page=0; cui_set_viewport(ui,560,DESKTOP_DOCK_HEIGHT,1);
      for(i=0;i<5;i++) frame(ui,d,&list);
      cui_input_mouse_move(ui,d->hit[1].x+d->hit[1].w/2,d->hit[1].y+d->hit[1].h/2);
      for(i=0;i<100;i++) frame(ui,d,&list);
      bg=cui_get_draw_data(ui)->clear_color;
      cui_sw_render(r,cui_get_draw_data(ui),pixels,560,DESKTOP_DOCK_HEIGHT,560*4,CUI_SW_BGRA);
      assert(desktop_dock_mask(mask,560,DESKTOP_DOCK_HEIGHT,pixels,560*4,bg));
      for(y=0;y<48;y++) for(x=0;x<560;x++) if(mask[y*bytes+x/8] & (1u<<(x%8))) top++;
      for(y=0;y<DESKTOP_DOCK_HEIGHT;y++) if(!(mask[y*bytes]&1)) outside++;
      assert(top>30 && outside>DESKTOP_DOCK_HEIGHT/2); free(mask); free(pixels); }
    { unsigned char image[5*5*4] = {0}, mask[5]; int x, y;
      for(y=1;y<4;y++) for(x=1;x<4;x++) image[(y*5+x)*4]=255;
      image[(2*5+2)*4]=0; /* background-coloured text enclosed by a surface */
      assert(desktop_dock_mask(mask,5,5,image,20,CUI_RGB(0)));
      assert(!(mask[0]&1) && (mask[2] & (1u<<2)) && !(mask[2]&1)); }
    d->pressed=1; d->generation=d->press_generation=7; d->press_page=d->page;
    assert(desktop_dock_click_valid(d)); d->generation++; assert(!desktop_dock_click_valid(d));
    d->press_generation=d->generation; d->page++; assert(!desktop_dock_click_valid(d)); d->pressed=0;
    d->data.count=0; d->page=3; for(i=0;i<3;i++) frame(ui,d,&list);
    assert(d->page==0 && d->hit_count==1 && click(ui,d,d->hit[0],&list)==None && list);
    cui_destroy(ui); cui_sw_destroy(r); free(d); puts("desktop dock geometry, window clicks, pages and empty state passed"); return 0;
}
