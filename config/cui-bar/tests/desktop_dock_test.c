#define main cui_bar_program_main
#include "../bar.c"
#undef main
#include <assert.h>
static Window frame(cui_ctx *ui, DesktopDock *d) {
    Window w; int i; cui_begin_frame(ui,1.0f/60); w=desktop_dock_component(ui,d); cui_end_frame(ui);
    for (i=0; i<d->hit_count; i++) d->hit[i]=cui_get_rect(ui,d->hit_id[i]);
    d->surface = d->hit_count ? cui_get_rect(ui,cui_make_id(ui,"desktop-dock")) : (cui_rect){0};
    return w;
}
static Window click(cui_ctx *ui, DesktopDock *d, cui_rect r) {
    cui_input_mouse_move(ui,r.x+r.w/2,r.y+r.h/2); frame(ui,d);
    cui_input_mouse_button(ui,CUI_MOUSE_LEFT,true); frame(ui,d);
    cui_input_mouse_button(ui,CUI_MOUSE_LEFT,false); return frame(ui,d);
}
int main(void) {
    DesktopDock *d=calloc(1,sizeof *d); cui_sw_renderer *r=cui_sw_create();
    cui_ctx *ui=cui_create(&(cui_ctx_desc){.renderer=cui_sw_iface(r),.theme=CUI_THEME_DARK});
    int i,w;
    assert(d && ui && r); d->data.available=1; d->data.count=14;
    for(i=0;i<14;i++) {d->data.items[i].win=i+10; strcpy(d->data.items[i].title,"Window"); strcpy(d->data.items[i].class_name,"Firefox");}
    style(ui); cui_set_reduced_motion(ui,true);
    for(w=300;w<=760;w+=460) {
        d->width=w; d->page=0; cui_set_viewport(ui,w,DESKTOP_DOCK_HEIGHT,1);
        for(i=0;i<4;i++) frame(ui,d);
        assert(d->hit_count==desktop_dock_capacity(w));
        assert(d->hit[0].x >= 0 && d->hit[d->hit_count-1].x + d->hit[d->hit_count-1].w <= w);
        assert(d->hit[0].w>0 && d->hit[1].w>0);
        assert(click(ui,d,d->hit[0])==10);
        assert(click(ui,d,d->hit[1])==11);
        d->page=1; for(i=0;i<3;i++) frame(ui,d);
        assert(click(ui,d,d->hit[0])==10+(Window)desktop_dock_capacity(w));
    }
    { float original;
      d->width=560; d->page=0; cui_set_viewport(ui,560,DESKTOP_DOCK_HEIGHT,1); cui_set_reduced_motion(ui,false);
      cui_input_mouse_leave(ui); for(i=0;i<80;i++) frame(ui,d); original=d->hit[0].w;
      cui_input_mouse_move(ui,d->hit[0].x+d->hit[0].w/2,d->hit[0].y+d->hit[0].h/2);
      for(i=0;i<80;i++) frame(ui,d);
      assert(d->hit[0].w > original + 5); cui_set_reduced_motion(ui,true);
    }
    d->width=120; d->page=0; cui_set_viewport(ui,120,DESKTOP_DOCK_HEIGHT,1);
    for(i=0;i<4;i++) frame(ui,d);
    assert(d->hit_count == desktop_dock_capacity(120));
    assert(d->hit[0].x >= 0 && d->hit[d->hit_count-1].x + d->hit[d->hit_count-1].w <= 120);
    /* The CUI tooltip has room above an item, and survives
     * conversion to a shaped-window mask without a surrounding rectangle. */
    { int bytes = (560 + 7)/8, y, x, top = 0, outside = 0;
      unsigned char *pixels=calloc(560 * DESKTOP_DOCK_HEIGHT, 4), *mask=calloc(bytes * DESKTOP_DOCK_HEIGHT, 1);
      unsigned char *white=calloc(560 * DESKTOP_DOCK_HEIGHT,4); cui_draw_data dd; assert(pixels && mask && white);
      d->width=560; d->page=0; cui_set_viewport(ui,560,DESKTOP_DOCK_HEIGHT,1);
      for(i=0;i<5;i++) frame(ui,d);
      cui_input_mouse_move(ui,d->hit[1].x+d->hit[1].w/2,d->hit[1].y+d->hit[1].h/2);
      for(i=0;i<100;i++) frame(ui,d);
      dd=*cui_get_draw_data(ui); dd.clear_color=CUI_RGB(0);
      cui_sw_render(r,&dd,pixels,560,DESKTOP_DOCK_HEIGHT,560*4,CUI_SW_BGRA);
      dd.clear_color=CUI_RGB(0xffffff); cui_sw_render(r,&dd,white,560,DESKTOP_DOCK_HEIGHT,560*4,CUI_SW_BGRA);
      desktop_dock_alpha(pixels,white,560,DESKTOP_DOCK_HEIGHT,560*4,1);
      assert(desktop_dock_mask(mask,560,DESKTOP_DOCK_HEIGHT,pixels,560*4,8));
      for(y=0;y<82;y++) for(x=0;x<560;x++) if(mask[y*bytes+x/8] & (1u<<(x%8))) top++;
      for(y=0;y<DESKTOP_DOCK_HEIGHT;y++) if(!(mask[y*bytes]&1)) outside++;
      assert(top>30 && outside>DESKTOP_DOCK_HEIGHT/2);
      /* The real CUI dock surface remains visible and interactive between icons. */
      { int gap = (int)(d->hit[1].x + d->hit[1].w + 4);
        int mid = (int)(d->hit[1].y + d->hit[1].h / 2);
        unsigned char *input=calloc(bytes * DESKTOP_DOCK_HEIGHT,1); assert(input);
        assert(mask[mid*bytes+gap/8] & (1u<<(gap%8)));
        desktop_dock_input_mask(input,560,DESKTOP_DOCK_HEIGHT,d->hit,d->hit_count);
        desktop_dock_input_surface(input,560,DESKTOP_DOCK_HEIGHT,pixels,560*4,d->surface,8);
        assert(input[mid*bytes+gap/8] & (1u<<(gap%8)));
        assert(!(input[0]&1)); free(input); }
      free(white); free(mask); free(pixels); }
    { unsigned char bits[8]={0}; cui_rect hit={2,1,3,2};
      desktop_dock_input_mask(bits,8,8,&hit,1);
      assert((bits[1]&0x1c)==0x1c && !(bits[1]&0x02) && !bits[0] && !bits[3]); }
    { unsigned char black[12]={0,0,0,255, 0,0,0,255, 50,25,0,255};
      unsigned char white[12]={255,255,255,255, 0,0,0,255, 177,152,127,255};
      unsigned char mask[1];
      desktop_dock_alpha(black,white,3,1,12,1);
      assert(black[3]==0 && black[7]==255 && black[11]==128);
      assert(desktop_dock_mask(mask,3,1,black,12,8));
      assert(!(mask[0]&1) && (mask[0]&2) && (mask[0]&4));
      black[8]=50; black[9]=25; black[10]=0;
      desktop_dock_alpha(black+8,white+8,1,1,4,0);
      assert(black[8]==100 && black[9]==50 && black[11]==128); }
    { /* Real texture pixels are rendered unchanged, without a colored tile. */
      unsigned char red[4*4*4], *px=calloc(560*DESKTOP_DOCK_HEIGHT,4); int x,y; assert(px);
      for(i=0;i<16;i++) { red[4*i]=230; red[4*i+1]=20; red[4*i+2]=30; red[4*i+3]=255; }
      d->data.count=1; d->icon_count=1; d->icons[0].win=d->data.items[0].win;
      d->icons[0].width=d->icons[0].height=4; d->icons[0].texture=cui_image_create(ui,4,4,red); assert(d->icons[0].texture);
      d->width=560; d->page=0; cui_set_viewport(ui,560,DESKTOP_DOCK_HEIGHT,1); cui_input_mouse_leave(ui);
      for(i=0;i<4;i++) frame(ui,d);
      cui_sw_render(r,cui_get_draw_data(ui),px,560,DESKTOP_DOCK_HEIGHT,560*4,CUI_SW_RGBA);
      x=(int)(d->hit[0].x+d->hit[0].w/2); y=(int)(d->hit[0].y+d->hit[0].h/2);
      assert(px[(y*560+x)*4]==230 && px[(y*560+x)*4+1]==20 && px[(y*560+x)*4+2]==30);
      cui_image_destroy(ui,d->icons[0].texture); d->icon_count=0; free(px); }
    { /* A pinned, closed app yields a launch intent. Once a matching window
       * is open the same CUI item focuses it rather than spawning a duplicate. */
      d->data.count=0; d->pin_count=1; d->page=0;
      strcpy(d->pins[0].app.name,"Example"); strcpy(d->pins[0].app.binary,"example");
      strcpy(d->pins[0].app.desktop,"/tmp/example.desktop");
      for(i=0;i<5;i++) frame(ui,d);
      assert(d->hit_count==1 && click(ui,d,d->hit[0])==None && d->launch_index==0);
      d->data.count=1; d->data.items[0].win=777; strcpy(d->data.items[0].class_name,"example");
      for(i=0;i<5;i++) frame(ui,d);
      assert(d->hit_count==1 && click(ui,d,d->hit[0])==777 && d->launch_index==-1);
      d->pin_count=0;
    }
    d->pressed=1; d->generation=d->press_generation=7; d->press_page=d->page;
    assert(desktop_dock_click_valid(d)); d->generation++; assert(!desktop_dock_click_valid(d));
    d->press_generation=d->generation; d->page++; assert(!desktop_dock_click_valid(d)); d->pressed=0;
    d->data.count=0; d->page=3; for(i=0;i<3;i++) frame(ui,d);
    assert(d->page==0 && d->hit_count==0);
    cui_destroy(ui); cui_sw_destroy(r); free(d); puts("desktop dock geometry, window clicks, pages and empty state passed"); return 0;
}
