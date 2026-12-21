/* Drive the actual bar and popup controls through the worker to playerctl. */
#define main cui_bar_program_main
#include "../bar.c"
#undef main
#include <assert.h>

static void page(cui_ctx *ui, Bar *b) {
    cui_begin_frame(ui, .016f); notifications_page(ui, b); cui_end_frame(ui);
}
static void receive_frame(int fd, IslandFrame *f) {
    struct pollfd p = {.fd = fd, .events = POLLIN};
    assert(poll(&p, 1, 5000) == 1);
    assert(recv(fd, f, sizeof *f, 0) == sizeof *f);
}
int main(void) {
    char dir[] = "/tmp/cui-music-controls-XXXXXX", script_path[512], log_path[512], path[1024];
    char line[256]; FILE *script, *log; int sockets[2], i; pid_t child;
    Bar b = {0}; Layout l; int action;
    cui_sw_renderer *r; cui_ctx *ui; cui_rect play;
    assert(mkdtemp(dir));
    snprintf(script_path, sizeof script_path, "%s/playerctl", dir);
    snprintf(log_path, sizeof log_path, "%s/actions", dir);
    script = fopen(script_path, "w"); assert(script);
    fprintf(script, "#!/bin/sh\ncase \"$1\" in\n"
        "--all-players) printf 'Paused\\tbrowser\\nPlaying\\tspotify.instance\\n';;\n"
        "--player) if [ \"$3\" = metadata ]; then printf 'Artist\\tSong\\t\\t180000000\\t40000000\\tspotify.instance\\t/track/1\\tNone\\tfalse\\n'; "
        "else printf '%%s %%s\\n' \"$2\" \"$3\" >> '%s'; fi;;\nesac\n", log_path);
    fclose(script); assert(!chmod(script_path, 0700));
    snprintf(path, sizeof path, "%s:/bin:/usr/bin", dir); assert(!setenv("PATH", path, 1));
    assert(!socketpair(AF_UNIX, SOCK_SEQPACKET, 0, sockets));
    child = fork(); assert(child >= 0);
    if (!child) { close(sockets[0]); island_worker(sockets[1]); }
    close(sockets[1]); b.island_fd = sockets[0];
    receive_frame(sockets[0], &b.island);
    assert(b.island.playing && !strcmp(b.island.player, "spotify.instance"));
    b.width = 1920; b.tag_count = 9; b.tray_width = 68; l = layout(&b);
    assert(l.island_width >= 100);
    r = cui_sw_create(); assert(r);
    ui = cui_create(&(cui_ctx_desc){.renderer = cui_sw_iface(r), .theme = CUI_THEME_DARK}); assert(ui);
    style(ui); cui_theme_get(ui)->control_sm = 22; cui_theme_get(ui)->text_sm = 11;
    cui_theme_get(ui)->radius_control = 6; cui_set_reduced_motion(ui, true);
    cui_set_viewport(ui, b.width, HEIGHT, 1);
    for (i = 0; i < 2; i++) { cui_begin_frame(ui, .016f); (void)bar_frame(ui, &b); cui_end_frame(ui); }
    for (i = 0; i < 3; i++) {
        float x = l.island + l.island_width - 66 + i * 22 + 11;
        cui_input_mouse_move(ui, x, 14);
        cui_begin_frame(ui, .016f); (void)bar_frame(ui, &b); cui_end_frame(ui);
        cui_input_mouse_button(ui, CUI_MOUSE_LEFT, true);
        cui_begin_frame(ui, .016f); (void)bar_frame(ui, &b); cui_end_frame(ui);
        cui_input_mouse_button(ui, CUI_MOUSE_LEFT, false);
        cui_begin_frame(ui, .016f); action = bar_frame(ui, &b); cui_end_frame(ui);
        assert(action == BAR_PREVIOUS + i); bar_activate(&b, action);
        receive_frame(sockets[0], &b.island);
    }
    cui_destroy(ui);
    ui = cui_create(&(cui_ctx_desc){.renderer = cui_sw_iface(r), .theme = CUI_THEME_DARK}); assert(ui);
    style(ui); cui_set_reduced_motion(ui, true); cui_set_viewport(ui, 400, 480, 1);
    page(ui, &b); page(ui, &b);
    play = cui_get_rect(ui, cui_make_id(ui, "now-playing") ^ 0x91A7u);
    assert(play.w > 0 && play.y + play.h <= 480);
    cui_input_mouse_move(ui, play.x + play.w / 2, play.y + play.h / 2); page(ui, &b);
    cui_input_mouse_button(ui, CUI_MOUSE_LEFT, true); page(ui, &b);
    cui_input_mouse_button(ui, CUI_MOUSE_LEFT, false); page(ui, &b);
    receive_frame(sockets[0], &b.island);
    log = fopen(log_path, "r"); assert(log);
    assert(fgets(line, sizeof line, log) && !strcmp(line, "spotify.instance previous\n"));
    assert(fgets(line, sizeof line, log) && !strcmp(line, "spotify.instance play-pause\n"));
    assert(fgets(line, sizeof line, log) && !strcmp(line, "spotify.instance next\n"));
    assert(fgets(line, sizeof line, log) && !strcmp(line, "spotify.instance play-pause\n"));
    assert(!fgets(line, sizeof line, log)); fclose(log);
    cui_destroy(ui); cui_sw_destroy(r); close(sockets[0]); assert(waitpid(child, NULL, 0) == child);
    unlink(log_path); unlink(script_path); rmdir(dir);
    puts("island and popup controls target the displayed player"); return 0;
}
