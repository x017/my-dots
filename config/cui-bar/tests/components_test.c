/* Real CUI widgets driven headlessly; no X server, player or Dunst needed. */
#define main cui_bar_program_main
#include "../bar.c"
#undef main
#include <assert.h>

static void music_frame(cui_ctx *ui, Bar *b) {
    cui_begin_frame(ui, 1.0f / 60); music_card(ui, b); cui_end_frame(ui);
}
static void calendar_frame(cui_ctx *ui, Bar *b) {
    cui_begin_frame(ui, 1.0f / 60); calendar_page(ui, b); cui_end_frame(ui);
}
static void mouse(cui_ctx *ui, Bar *b, float x, float y, int down) {
    cui_input_mouse_move(ui, x, y); cui_input_mouse_button(ui, CUI_MOUSE_LEFT, down);
    music_frame(ui, b);
}
int main(void) {
    int pair[2]; IslandRequest req; Bar b = {0};
    cui_sw_renderer *r = cui_sw_create();
    cui_ctx *ui = cui_create(&(cui_ctx_desc){.renderer = cui_sw_iface(r), .theme = CUI_THEME_DARK});
    assert(r && ui && !socketpair(AF_UNIX, SOCK_SEQPACKET, 0, pair));
    b.island_fd = pair[0]; b.island.player_available = b.island.position_available = 1;
    b.island.duration = 180; b.island.position = 40;
    strcpy(b.island.player, "player"); strcpy(b.island.track_id, "track1");
    strcpy(b.island.title, "Song"); strcpy(b.island.artist, "Artist");
    cui_set_reduced_motion(ui, true); cui_set_viewport(ui, 400, 700, 1);
    memset(b.island.title, 'W', sizeof b.island.title - 1); b.island.title[sizeof b.island.title - 1] = 0;
    music_frame(ui, &b); music_frame(ui, &b);
    { cui_rect r = cui_get_rect(ui, cui_make_id(ui, "now-playing") ^ 0x91A7u);
      assert(r.w > 0 && r.x + r.w <= 400); }
    strcpy(b.island.title, "Song"); music_frame(ui, &b); music_frame(ui, &b);
    { cui_id id = cui_make_id(ui, "now-playing"); cui_rect scrub = cui_get_rect(ui, id ^ 0x5C8Bu);
      cui_rect play = cui_get_rect(ui, id ^ 0x91A7u);
      assert(scrub.w > 0 && play.w > 0);
      mouse(ui, &b, scrub.x + scrub.w * .5f, scrub.y + scrub.h / 2, 1);
      mouse(ui, &b, scrub.x + scrub.w * .5f, scrub.y + scrub.h / 2, 0);
      assert(recv(pair[1], &req, sizeof req, MSG_DONTWAIT) == sizeof req);
      assert(req.action == ISLAND_SEEK && req.id >= 85 && req.id <= 95 && !strcmp(req.track_id, "track1"));
      mouse(ui, &b, scrub.x + scrub.w * .7f, scrub.y + scrub.h / 2, 1);
      strcpy(b.island.track_id, "track2");
      mouse(ui, &b, scrub.x + scrub.w * .7f, scrub.y + scrub.h / 2, 0);
      assert(recv(pair[1], &req, sizeof req, MSG_DONTWAIT) < 0 && (errno == EAGAIN || errno == EWOULDBLOCK));
      cui_input_mouse_move(ui, play.x + play.w / 2, play.y + play.h / 2); music_frame(ui, &b);
      mouse(ui, &b, play.x + play.w / 2, play.y + play.h / 2, 1);
      mouse(ui, &b, play.x + play.w / 2, play.y + play.h / 2, 0);
      assert(recv(pair[1], &req, sizeof req, MSG_DONTWAIT) == sizeof req && req.action == ISLAND_TOGGLE);
      b.island.position_available = 0;
      mouse(ui, &b, scrub.x + scrub.w * .5f, scrub.y + scrub.h / 2, 1);
      mouse(ui, &b, scrub.x + scrub.w * .5f, scrub.y + scrub.h / 2, 0);
      assert(recv(pair[1], &req, sizeof req, MSG_DONTWAIT) < 0 && (errno == EAGAIN || errno == EWOULDBLOCK));
    }
    b.calendar_selected = (cui_date){2020, 1, 1};
    calendar_frame(ui, &b); calendar_frame(ui, &b);
    { cui_rect cal = cui_get_rect(ui, cui_make_id(ui, "calendar-picker")), next;
      assert(cal.w > 0 && cal.x >= 0 && cal.x + cal.w <= 400 && cal.h > 0);
      cui_push_id(ui, "calendar-picker"); next = cui_get_rect(ui, cui_make_id(ui, "#next")); cui_pop_id(ui);
      assert(next.w > 0);
      cui_input_mouse_move(ui, next.x + next.w/2, next.y + next.h/2); calendar_frame(ui, &b);
      cui_input_mouse_button(ui,CUI_MOUSE_LEFT,true); calendar_frame(ui,&b);
      cui_input_mouse_button(ui,CUI_MOUSE_LEFT,false); calendar_frame(ui,&b);
      /* Select a middle cell after moving from January to February. */
      cui_input_mouse_move(ui,cal.x+cal.w*.5f,cal.y+cal.h*.55f); calendar_frame(ui,&b);
      cui_input_mouse_button(ui,CUI_MOUSE_LEFT,true); calendar_frame(ui,&b);
      cui_input_mouse_button(ui,CUI_MOUSE_LEFT,false); calendar_frame(ui,&b);
      assert(b.calendar_selected.year==2020 && b.calendar_selected.month==2);
    }
    b.tooltip_width = 390; b.tooltip_height = 160; b.tooltip_kind = TIP_CPU; b.cpu = 25; b.core_count = b.core_seen = 1;
    b.core_load[0] = 25; b.core_id[0] = 0;
    cui_set_viewport(ui, 390, 160, 1);
    cui_begin_frame(ui, 1.0f / 60); metrics_tooltip(ui, &b); cui_end_frame(ui);
    cui_begin_frame(ui, 1.0f / 60); metrics_tooltip(ui, &b); cui_end_frame(ui);
    { cui_rect gauge = cui_get_rect(ui, cui_make_id(ui, "usage"));
      assert(gauge.w > 0 && gauge.x >= 0 && gauge.x + gauge.w <= 390 && gauge.y + gauge.h <= 160); }
    close(pair[0]); close(pair[1]); cui_destroy(ui); cui_sw_destroy(r);
    puts("CUI now-playing, calendar and metric gauge interactions passed"); return 0;
}
