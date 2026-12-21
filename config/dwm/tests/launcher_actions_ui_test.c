/* Search and select a real fixed desktop action through CUI's palette. */
#include <assert.h>
#include <stdio.h>
#include <cui/cui.h>
#include <cui/cui_render.h>
#include "../dashboard/launcher_theme.h"
#include "../dashboard/launcher_actions.h"
static int frame(cui_ctx *ui, bool *open, cui_command *commands, int n) {
    int choice;
    cui_begin_frame(ui, 1.0f / 60);
    cui_column(ui, .width = CUI_FILL, .height = CUI_FILL) { cui_spacer(ui); }
    choice = cui_command_palette(ui, open, commands, n);
    cui_end_frame(ui); return choice;
}
int main(void) {
    cui_sw_renderer *r = cui_sw_create();
    cui_ctx *ui = cui_create(&(cui_ctx_desc){.renderer = cui_sw_iface(r), .theme = CUI_THEME_DARK});
    LauncherAction actions[LAUNCHER_MAX_ACTIONS]; LauncherCapabilities caps = {1, 1, 9};
    cui_command commands[LAUNCHER_MAX_ACTIONS + 1] = {{"Firefox", NULL, "Apps", NULL}};
    bool open = true; int count = launcher_actions(caps, actions), i, chosen;
    assert(r && ui); launcher_theme(ui); cui_set_reduced_motion(ui, true);
    cui_set_viewport(ui, 660, 520, 1); cui_input_focus(ui, true);
    for (i = 0; i < count; i++) commands[i + 1] = (cui_command){actions[i].title, NULL, "Desktop actions", NULL};
    for (i = 0; i < 3; i++) frame(ui, &open, commands, count + 1);
    cui_input_text(ui, "Choose wallpaper");
    for (i = 0; i < 3; i++) frame(ui, &open, commands, count + 1);
    cui_input_key(ui, CUI_KEY_ENTER, true, 0); chosen = frame(ui, &open, commands, count + 1);
    assert(chosen > 0 && chosen <= count && actions[chosen - 1].action == PALETTE_WALLPAPER && !open);
    cui_destroy(ui); cui_sw_destroy(r); puts("palette searches and selects desktop actions"); return 0;
}
