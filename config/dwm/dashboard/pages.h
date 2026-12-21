#include "../appearance.h"
#include "appearance_notify.h"
/* CUI control-center widgets shared in behavior with dwm dashboard. */
typedef struct {
    char selected_wifi[32], selected_bt[32], password[256];
    char display_output[128], display_target[128];
    float volume, brightness;
    char brightness_device[128];
    cui_node_view display_board_view;
    cui_rect display_rects[DESKTOP_OUTPUTS], display_original[DESKTOP_OUTPUTS];
    unsigned long long display_signature;
    int display_dirty, display_dragging, display_source, display_dest, display_side;
    char display_notice[128];
    int page, initialized_volume, volume_pending, display_layout, display_scale;
    int initialized_brightness, brightness_pending;
    bool wifi_scanning, bluetooth_scanning;
    Appearance appearance_draft;
    cui_color appearance_accent, bar_accent;
    int appearance_tab;
    bool appearance_loaded, zen_active, bar_context, wallpaper_requested;
    char appearance_message[160];
} UIState;

#include "theme.h"
#include "radio_tile.h"

/* A fixed sidebar on roomy windows, compact icon navigation on small screens. */
static void dashboard_nav(cui_ctx *ui, UIState *state, bool compact) {
    static const char *names[] = {"Overview", "Wi-Fi", "Bluetooth", "Sound", "Display", "Appearance", "Wallpaper"};
    static const char *icons[] = {CUI_ICON_LAYOUT_DASHBOARD, CUI_ICON_WIFI, CUI_ICON_LINK, CUI_ICON_VOLUME_2, CUI_ICON_MONITOR, CUI_ICON_PALETTE, CUI_ICON_IMAGE};
    static const int page[] = {4, 0, 1, 2, 3, 5, 6};
    int i;
    cui_box(ui, .dir = compact ? CUI_ROW : CUI_COLUMN, .width = CUI_FILL, .gap = compact ? 3 : 6) {
        for (i = 0; i < 7; i++) {
            cui_id_scope(ui, names[i]) {
                if (cui_button(ui, compact ? "" : names[i], .icon = icons[i], .size = CUI_SIZE_SM,
                               .tooltip = names[i], .width = compact ? CUI_GROW(1) : CUI_FILL, .selected = state->page == page[i])) state->page = page[i];
            }
        }
    }
}

static void volume_flush(cui_ctx *ui, UIState *state, bool busy) {
    if (state->volume_pending && !busy && !cui_mouse_down(ui, CUI_MOUSE_LEFT) &&
        request_action(ACT_AUDIO_VOLUME, NULL, NULL, (int)state->volume))
        state->volume_pending = 0;
}
static void volume_control(cui_ctx *ui, UIState *state, const Snapshot *s, bool busy) {
    if ((!busy && !state->volume_pending && !cui_mouse_down(ui, CUI_MOUSE_LEFT)) || !state->initialized_volume) {
        state->volume = (float)s->volume;
        if (state->volume > 100) state->volume = 100;
        state->initialized_volume = 1;
    }
    if (cui_slider(ui, "Volume", &state->volume, 0, 100, .step = 1, .show_value = true,
                   .format = "%.0f%%", .width = CUI_FILL, .disabled = !s->audio_available))
        state->volume_pending = 1;
    volume_flush(ui, state, busy);
}

/* Queue the last adjustment after dragging, without writing to a different
 * backlight if the device vanished or changed while the worker was busy. */
static bool brightness_flush(cui_ctx *ui, UIState *state, const Snapshot *s, bool busy) {
    if (state->brightness_pending && (!s->brightness_available || strcmp(state->brightness_device, s->brightness_device))) {
        state->brightness_pending = state->initialized_brightness = 0;
    }
    if (state->brightness_pending && !busy && !cui_mouse_down(ui, CUI_MOUSE_LEFT) &&
        request_action(ACT_BRIGHTNESS, state->brightness_device, NULL, (int)state->brightness))
        { state->brightness_pending = 0; return true; }
    return false;
}
static void brightness_control(cui_ctx *ui, UIState *state, const Snapshot *s, bool busy) {
    bool sent = brightness_flush(ui, state, s, busy);
    if ((!sent && !busy && !state->brightness_pending && !cui_mouse_down(ui, CUI_MOUSE_LEFT)) || !state->initialized_brightness) {
        state->brightness = (float)(s->brightness < 1 ? 1 : s->brightness > 100 ? 100 : s->brightness);
        copystr(state->brightness_device, sizeof state->brightness_device, s->brightness_device);
        state->initialized_brightness = 1;
    }
    cui_card(ui, .width = CUI_FILL, .pad = 15, .gap = 8) {
        cui_row(ui, .width = CUI_FILL, .align = CUI_ALIGN_CENTER, .gap = 8) {
            cui_text(ui, CUI_ICON_SUN, .font = CUI_FONT_ICONS, .size = 18, .color = CUI_COLOR_INFO);
            cui_column(ui, .width = CUI_GROW(1), .gap = 2) {
                cui_text(ui, "Brightness", .font = CUI_FONT_MEDIUM, .size = 15);
                cui_text(ui, s->brightness_available ? s->brightness_device : "Backlight unavailable · install brightnessctl", .size = 11, .nowrap = true, .color = CUI_COLOR_TEXT_SECONDARY);
            }
        }
        if (s->brightness_available && cui_slider(ui, "Screen brightness", &state->brightness, 1, 100, .step = 1,
                                                 .show_value = true, .format = "%.0f%%", .width = CUI_FILL))
            state->brightness_pending = 1;
        if (s->brightness_available && s->brightness == 0) cui_secondary(ui, "Backlight is currently off; adjustment starts at 1%.");
        brightness_flush(ui, state, s, busy);
    }
}

/* Overview provides quick actions without making individual settings pages
 * inaccessible; its controls use exactly the same asynchronous backend. */
static void dashboard_home(cui_ctx *ui, UIState *state, const Snapshot *s, const DesktopState *d, bool busy) {
    const char *ssid = NULL, *wifi_detail, *bt_detail; char bt_count[32];
    int i, connected = 0; bool wifi = s->wifi_enabled, bt = s->bluetooth_enabled;
    for (i = 0; i < s->networks_count; i++) if (s->networks[i].active) { ssid = s->networks[i].ssid; break; }
    for (i = 0; i < s->devices_count; i++) if (s->devices[i].connected) connected++;
    wifi_detail = !s->wifi_available ? "Unavailable" : !wifi ? "Off" : ssid ? "Connected" : "Not connected";
    snprintf(bt_count, sizeof bt_count, "%d connected", connected);
    bt_detail = !s->bluetooth_available ? "Unavailable" : !bt ? "Off" : s->connected_known ? bt_count : "Status unavailable";
    cui_column(ui, .width = CUI_FILL, .gap = 5) {
        cui_text(ui, "Overview", .font = CUI_FONT_MEDIUM, .size = 22);
        cui_secondary(ui, "Quick controls for this session.");
    }
    /* One prominent, always-visible audio control instead of a grid of tiles. */
    cui_card(ui, .width = CUI_FILL, .pad = 15, .gap = 9) {
        cui_row(ui, .width = CUI_FILL, .align = CUI_ALIGN_CENTER, .gap = 8) {
            cui_text(ui, CUI_ICON_VOLUME_2, .font = CUI_FONT_ICONS, .size = 18, .color = CUI_COLOR_INFO);
            cui_column(ui, .width = CUI_FILL, .gap = 2) {
                cui_text(ui, "Sound output", .font = CUI_FONT_MEDIUM, .size = 15);
                cui_secondary(ui, s->audio_available ? (s->muted ? "Muted" : "Default output") : "Audio unavailable");
            }
            if (cui_button(ui, s->muted ? "Unmute" : "Mute", .size = CUI_SIZE_SM, .disabled = busy || !s->audio_available))
                request_action(ACT_AUDIO_MUTE, NULL, NULL, 0);
        }
        volume_control(ui, state, s, busy);
        if (cui_button(ui, "Sound settings", .icon_right = CUI_ICON_ARROW_RIGHT, .size = CUI_SIZE_SM, .variant = CUI_BUTTON_GHOST)) state->page = 2;
    }
    cui_column(ui, .width = CUI_FILL, .gap = 4) {
        cui_text(ui, "CONNECTIONS", .size = 10, .color = CUI_COLOR_TEXT_SECONDARY);
    }
    cui_box(ui, .dir = CUI_GRID, .columns = 2, .width = CUI_FILL, .gap = 10) {
        dashboard_radio_tile(ui, "Wi-Fi", CUI_ICON_WIFI, wifi_detail, wifi,
                             busy || !s->wifi_available, false, ACT_WIFI_ON, ACT_WIFI_OFF);
        dashboard_radio_tile(ui, "Bluetooth", CUI_ICON_LINK, bt_detail, bt,
                             busy || !s->bluetooth_available, false, ACT_BT_ON, ACT_BT_OFF);
    }
    if (s->wifi_available && wifi && ssid) cui_textf(ui, "Connected to %s", ssid);
    cui_row(ui, .width = CUI_FILL, .gap = 8, .wrap = true) {
        if (cui_button(ui, "Wi-Fi settings", .size = CUI_SIZE_SM, .variant = CUI_BUTTON_GHOST,
                       .icon_right = CUI_ICON_ARROW_RIGHT)) state->page = 0;
        if (cui_button(ui, "Bluetooth settings", .size = CUI_SIZE_SM, .variant = CUI_BUTTON_GHOST,
                       .icon_right = CUI_ICON_ARROW_RIGHT)) state->page = 1;
    }
    brightness_control(ui, state, s, busy);
    cui_card(ui, .width = CUI_FILL, .pad = 14, .gap = 8) {
        cui_row(ui, .width = CUI_FILL, .align = CUI_ALIGN_CENTER, .gap = 8) {
            cui_text(ui, CUI_ICON_MONITOR, .font = CUI_FONT_ICONS, .size = 18, .color = CUI_COLOR_INFO);
            cui_column(ui, .width = CUI_FILL, .gap = 2) {
                cui_text(ui, "Displays", .font = CUI_FONT_MEDIUM, .size = 14);
                if (d->xrandr_available) cui_textf(ui, "%d connected", d->output_count);
                else cui_secondary(ui, "Display service unavailable");
            }
            if (cui_button(ui, "Manage", .size = CUI_SIZE_SM, .icon_right = CUI_ICON_ARROW_RIGHT)) state->page = 3;
        }
    }
}

/* Flat, borderless device rows keep the lists compact and make state legible
 * without relying on colour alone. Each row's Details button remains a normal
 * keyboard-focusable CUI control, with connection actions on the row. */
static void device_icon(cui_ctx *ui, const char *icon, bool active) {
    cui_box(ui, .width = CUI_PX(38), .height = CUI_PX(38), .dir = CUI_STACK,
            .align = CUI_ALIGN_CENTER, .justify = CUI_JUSTIFY_CENTER,
            .radius = 12, .bg = active ? CUI_COLOR_ACCENT_SUBTLE : CUI_COLOR_SURFACE_MUTED) {
        cui_text(ui, icon, .font = CUI_FONT_ICONS, .size = 17,
                 .color = active ? CUI_COLOR_INFO : CUI_COLOR_TEXT_MUTED);
    }
}
enum { DEVICE_DETAILS = 1, DEVICE_CONNECTION = 2 };
static int device_header(cui_ctx *ui, const char *icon, const char *name,
                         const char *detail, bool active, bool selected, bool busy,
                         bool connected, bool connection_disabled) {
    int clicked = 0; bool compact = cui_viewport_size(ui).x < 620;
    char tooltip[256];
    snprintf(tooltip, sizeof tooltip, "%s: %s", selected ? "Close" : "Details", name && name[0] ? name : "Unnamed device");
    cui_row(ui, .width = CUI_FILL, .align = CUI_ALIGN_CENTER, .gap = 10) {
        device_icon(ui, icon, active);
        cui_column(ui, .width = CUI_GROW(1), .gap = 2) {
            cui_text(ui, name && name[0] ? name : "Unnamed device", .font = CUI_FONT_MEDIUM,
                     .size = 14, .color = CUI_COLOR_FOREGROUND, .nowrap = true);
            cui_text(ui, detail, .size = 11, .nowrap = true,
                     .color = active ? CUI_COLOR_INFO : CUI_COLOR_TEXT_SECONDARY);
        }
        if (cui_button(ui, connected ? "Disconnect" : "Connect", .size = CUI_SIZE_SM,
                       .variant = connected ? CUI_BUTTON_GHOST : CUI_BUTTON_PRIMARY, .disabled = connection_disabled))
            clicked |= DEVICE_CONNECTION;
        if (compact)
            clicked |= cui_button(ui, selected ? "##close" : "##details", .size = CUI_SIZE_SM,
                                 .variant = CUI_BUTTON_GHOST, .icon = selected ? CUI_ICON_CHEVRON_UP : CUI_ICON_CHEVRON_DOWN,
                                 .tooltip = tooltip, .disabled = busy) ? DEVICE_DETAILS : 0;
        else
            clicked |= cui_button(ui, selected ? "Close" : "Details", .size = CUI_SIZE_SM,
                                 .variant = CUI_BUTTON_GHOST, .icon_right = selected ? CUI_ICON_CHEVRON_UP : CUI_ICON_CHEVRON_DOWN,
                                 .tooltip = tooltip, .disabled = busy) ? DEVICE_DETAILS : 0;
    }
    return clicked;
}

/* Connection actions are always visible; details retain less common controls. */
static void wifi_page(cui_ctx *ui, UIState *state, const Snapshot *s, bool busy) {
    int i; bool enabled = s->wifi_enabled;
    cui_card(ui, .width = CUI_FILL, .pad = 16, .gap = 12) {
        dashboard_radio_tile(ui, "Wi-Fi", CUI_ICON_WIFI,
                             s->wifi_available ? (enabled ? "On" : "Off") : "NetworkManager unavailable",
                             enabled, busy || !s->wifi_available, true, ACT_WIFI_ON, ACT_WIFI_OFF);
        cui_row(ui, .gap = 8, .wrap = true) {
            if (cui_button(ui, "Scan", .icon = CUI_ICON_REFRESH_CW, .size = CUI_SIZE_SM, .disabled = busy || !s->wifi_available || !s->wifi_enabled))
                state->wifi_scanning = request_action(ACT_WIFI_SCAN, NULL, NULL, 0);
            if (busy && state->wifi_scanning) {
                cui_loader(ui, .style = CUI_LOADER_ORBIT, .size = 22, .color = CUI_COLOR_INFO);
                cui_secondary(ui, "Scanning networks...");
            }
            if (cui_button(ui, "Disconnect", .size = CUI_SIZE_SM, .disabled = busy || !s->wifi_available || !s->wifi_enabled || !s->wifi_device[0]))
                request_action(ACT_WIFI_DISCONNECT, s->wifi_device, NULL, 0);
            if (cui_button(ui, "Advanced", .size = CUI_SIZE_SM, .variant = CUI_BUTTON_GHOST)) open_settings("nm-connection-editor");
        }
    }
    cui_row(ui, .width = CUI_FILL, .align = CUI_ALIGN_CENTER) {
        cui_column(ui, .width = CUI_FILL, .gap = 3) {
            cui_text(ui, "Available networks", .font = CUI_FONT_MEDIUM, .size = 15);
            cui_secondary(ui, "Use Details to enter a Wi-Fi password.");
        }
        cui_textf(ui, "%d found", s->networks_count);
    }
    if (!s->networks_count) cui_card(ui, .width = CUI_FILL, .pad = 16) {
        cui_secondary(ui, s->wifi_enabled ? "No networks found. Try scanning again." : "Turn on Wi-Fi to find nearby networks.");
    }
    for (i = 0; i < s->networks_count; i++) {
        const Network *n = &s->networks[i]; bool selected = !strcmp(state->selected_wifi, n->mac);
        bool secure = n->security[0] && strcmp(n->security, "--");
        char detail[64];
        snprintf(detail, sizeof detail, "%s  ·  %d%% signal  ·  %s", n->active ? "Connected" : "Available",
                 n->signal, secure ? "Secured" : "Open");
        cui_id_scope(ui, n->mac) {
            cui_box(ui, .width = CUI_FILL, .pad_x = 12, .pad_y = 11, .gap = 10,
                    .radius = 10, .bg = selected ? CUI_COLOR_SURFACE_RAISED : CUI_COLOR_SURFACE) {
                int action = device_header(ui, CUI_ICON_WIFI, n->ssid, detail, n->active, selected, busy,
                                           n->active, busy || !s->wifi_available || !enabled || (n->active && !s->wifi_device[0]));
                if (action & DEVICE_DETAILS) {
                    if (selected) state->selected_wifi[0] = 0;
                    else copystr(state->selected_wifi, sizeof state->selected_wifi, n->mac);
                    wipe(state->password, sizeof state->password);
                }
                if (action & DEVICE_CONNECTION) {
                    if (n->active) request_action(ACT_WIFI_DISCONNECT, s->wifi_device, NULL, 0);
                    else {
                        const char *password = secure && selected ? state->password : NULL;
                        if ((!password || (!strchr(password, '\n') && !strchr(password, '\r'))) &&
                            request_action(ACT_WIFI_CONNECT, n->mac, password, 0))
                            wipe(state->password, sizeof state->password);
                    }
                }
                if (selected) {
                    cui_separator(ui);
                    cui_text(ui, detail, .size = 11, .color = CUI_COLOR_TEXT_SECONDARY);
                    if (secure) cui_text(ui, n->security, .size = 11, .color = CUI_COLOR_TEXT_SECONDARY, .nowrap = true);
                    if (secure && !n->active) {
                        cui_input(ui, "wifi-password", state->password, sizeof state->password,
                                  .label = "Password", .password = true, .placeholder = "Optional for saved networks", .disabled = busy);
                        cui_secondary(ui, "WPA personal · For enterprise networks, use Advanced.");
                    } else if (!secure) cui_secondary(ui, "Open network · no password required.");
                    if (n->active) cui_secondary(ui, "You are connected to this network.");
                }
            }
        }
    }
}

static void bluetooth_page(cui_ctx *ui, UIState *state, const Snapshot *s, bool busy) {
    int i; bool enabled = s->bluetooth_enabled;
    cui_card(ui, .width = CUI_FILL, .pad = 16, .gap = 12) {
        dashboard_radio_tile(ui, "Bluetooth", CUI_ICON_LINK,
                             s->bluetooth_available ? (enabled ? "On" : "Off") : "BlueZ unavailable",
                             enabled, busy || !s->bluetooth_available, true, ACT_BT_ON, ACT_BT_OFF);
        cui_row(ui, .gap = 8, .wrap = true) {
            if (cui_button(ui, "Scan for devices", .icon = CUI_ICON_REFRESH_CW, .size = CUI_SIZE_SM, .disabled = busy || !s->bluetooth_available || !enabled))
                state->bluetooth_scanning = request_action(ACT_BT_SCAN, NULL, NULL, 0);
            if (busy && state->bluetooth_scanning) {
                cui_loader(ui, .style = CUI_LOADER_ORBIT, .size = 22, .color = CUI_COLOR_INFO);
                cui_secondary(ui, "Scanning devices...");
            }
            if (cui_button(ui, "Advanced", .size = CUI_SIZE_SM, .variant = CUI_BUTTON_GHOST)) open_settings("blueman-manager");
        }
    }
    cui_row(ui, .width = CUI_FILL, .align = CUI_ALIGN_CENTER) {
        cui_column(ui, .width = CUI_FILL, .gap = 3) {
            cui_text(ui, "Your devices", .font = CUI_FONT_MEDIUM, .size = 15);
            cui_secondary(ui, "Select a device to manage it.");
        }
        cui_textf(ui, "%d found", s->devices_count);
    }
    if (!s->devices_count) cui_card(ui, .width = CUI_FILL, .pad = 16) {
        cui_secondary(ui, enabled ? "No devices found. Make your device discoverable and scan." : "Turn on Bluetooth to browse devices.");
    }
    for (i = 0; i < s->devices_count; i++) {
        const Device *d = &s->devices[i]; bool selected = !strcmp(state->selected_bt, d->mac);
        const char *detail = !s->connected_known ? "Status unknown" : d->connected ? "Connected" :
                             !s->paired_known ? "Not connected" : d->paired ? "Paired" : "Not paired";
        cui_id_scope(ui, d->mac) {
            cui_box(ui, .width = CUI_FILL, .pad_x = 12, .pad_y = 11, .gap = 10,
                    .radius = 10, .bg = selected ? CUI_COLOR_SURFACE_RAISED : CUI_COLOR_SURFACE) {
                bool connected = s->connected_known && d->connected;
                int action = device_header(ui, CUI_ICON_LINK, d->name, detail, connected, selected, busy,
                                           connected, busy || !s->bluetooth_available || !enabled);
                if (action & DEVICE_DETAILS) {
                    if (selected) state->selected_bt[0] = 0;
                    else copystr(state->selected_bt, sizeof state->selected_bt, d->mac);
                }
                if (action & DEVICE_CONNECTION)
                    request_action(connected ? ACT_BT_DISCONNECT : ACT_BT_CONNECT, d->mac, NULL, 0);
                if (selected) {
                    cui_separator(ui);
                    cui_text(ui, d->mac, .font = CUI_FONT_MONO, .size = 11, .color = CUI_COLOR_TEXT_SECONDARY);
                    cui_row(ui, .gap = 8, .wrap = true) {
                        if (cui_button(ui, "Pair", .size = CUI_SIZE_SM, .disabled = busy || !s->bluetooth_available || !enabled || (s->paired_known && d->paired)))
                            request_action(ACT_BT_PAIR, d->mac, NULL, 0);
                        if (!s->connected_known && cui_button(ui, "Disconnect", .size = CUI_SIZE_SM, .disabled = busy || !s->bluetooth_available || !enabled))
                            request_action(ACT_BT_DISCONNECT, d->mac, NULL, 0);
                    }
                    cui_secondary(ui, "Pairing may require a Bluetooth agent and confirmation.");
                }
            }
        }
    }
}

static void audio_page(cui_ctx *ui, UIState *state, const Snapshot *s, bool busy) {
    cui_column(ui, .width = CUI_FILL, .gap = 4) {
        cui_text(ui, "Sound", .font = CUI_FONT_MEDIUM, .size = 20);
        cui_secondary(ui, "Manage your default output");
    }
    cui_card(ui, .width = CUI_FILL, .pad = 18, .gap = 14) {
        cui_text(ui, "Output volume", .font = CUI_FONT_MEDIUM, .size = 16);
        cui_secondary(ui, s->audio_available ? (s->muted ? "Default output is muted" : "Default output is active") : "PulseAudio-compatible server / pactl unavailable");
        if ((!busy && !state->volume_pending && !cui_mouse_down(ui, CUI_MOUSE_LEFT)) || !state->initialized_volume) {
            state->volume = (float)s->volume;
            if (state->volume < 0) state->volume = 0;
            if (state->volume > 100) state->volume = 100;
            state->initialized_volume = 1;
        }
        if (cui_knob(ui, "Output volume", &state->volume, 0, 100, .size = 72, .step = 1,
                     .unit = "%", .reset = 50, .disabled = !s->audio_available))
            state->volume_pending = 1;
        volume_flush(ui, state, busy);
        cui_separator(ui);
        cui_row(ui, .gap = 8, .wrap = true) {
            if (cui_button(ui, s->muted ? "Unmute" : "Mute", .icon = s->muted ? CUI_ICON_VOLUME_X : CUI_ICON_VOLUME_2, .disabled = busy || !s->audio_available))
                request_action(ACT_AUDIO_MUTE, NULL, NULL, 0);
            if (cui_button(ui, "Sound settings", .variant = CUI_BUTTON_GHOST)) open_settings("pavucontrol");
        }
    }
}

#include "desktop_pages.h"
#include "appearance_page.h"

static void wallpaper_page(cui_ctx *ui, UIState *state) {
    cui_column(ui, .width = CUI_FILL, .gap = 4) {
        cui_text(ui, "Wallpaper", .font = CUI_FONT_MEDIUM, .size = 22);
        cui_secondary(ui, "Choose a backdrop for your desktop.");
    }
    cui_card(ui, .width = CUI_FILL, .pad = 16, .gap = 10) {
        cui_row(ui, .width = CUI_FILL, .align = CUI_ALIGN_CENTER, .gap = 12) {
            cui_icon(ui, CUI_ICON_IMAGE, 24, CUI_COLOR_INFO);
            cui_column(ui, .width = CUI_GROW(1), .gap = 4) {
                cui_text(ui, "Your wallpapers", .font = CUI_FONT_MEDIUM, .size = 15);
                cui_secondary(ui, "Browse, preview and choose an image.");
            }
        }
        if (cui_button(ui, "Browse wallpapers", .icon_right = CUI_ICON_ARROW_RIGHT, .variant = CUI_BUTTON_PRIMARY))
            state->wallpaper_requested = true;
        cui_secondary(ui, "The switcher uses ~/Downloads/wallpaper or DWM_WALLPAPERS_DIR. Applying needs feh.");
        if (state->zen_active) cui_secondary(ui, "Zen's clock covers the wallpaper until you exit Zen mode.");
    }
}

/* Shared shell keeps the bar popup and the optional CUI dashboard identical. */
static bool dashboard_shell(cui_ctx *ui, UIState *state, const Snapshot *s, const DesktopState *d, bool busy) {
    static const char *scroll_ids[] = {"controls-wifi", "controls-bluetooth", "controls-sound", "controls-display", "controls-home", "controls-appearance", "controls-wallpaper"};
    bool close = false, compact = cui_viewport_size(ui).x < 620;
    cui_column(ui, .width = CUI_FILL, .height = CUI_FILL, .pad = 14, .gap = 10) {
        cui_row(ui, .width = CUI_FILL, .align = CUI_ALIGN_CENTER, .gap = 10) {
            cui_column(ui, .width = CUI_GROW(1), .gap = 2) {
                cui_text(ui, "Control center", .font = CUI_FONT_MEDIUM, .size = 19);
            }
            if (cui_button(ui, "Close", .size = CUI_SIZE_SM, .variant = CUI_BUTTON_GHOST)) close = true;
        }
        volume_flush(ui, state, busy);
        if (state->page != 3 && state->page != 4) brightness_flush(ui, state, s, busy);
        if (!busy) state->wifi_scanning = state->bluetooth_scanning = false;
        if (compact) dashboard_nav(ui, state, true);
        cui_row(ui, .width = CUI_FILL, .height = CUI_FILL, .gap = 12) {
            if (!compact) {
                cui_column(ui, .width = CUI_PX(136), .height = CUI_FILL, .gap = 10) {
                    dashboard_nav(ui, state, false);
                    cui_spacer(ui);
                    cui_text(ui, "DWM / SESSION", .size = 9, .color = CUI_COLOR_TEXT_SECONDARY);
                }
            }
            cui_scroll(ui, .id = scroll_ids[state->page], .width = CUI_FILL, .height = CUI_FILL, .gap = 12) {
                if (busy) cui_text(ui, "Working...", .color = CUI_COLOR_INFO);
                else if (s->message[0]) cui_text(ui, s->message, .color = CUI_COLOR_TEXT_SECONDARY);
                if (state->page == 0) wifi_page(ui, state, s, busy);
                else if (state->page == 1) bluetooth_page(ui, state, s, busy);
                else if (state->page == 2) audio_page(ui, state, s, busy);
                else if (state->page == 3) { brightness_control(ui, state, s, busy); display_page(ui, state, d, busy); }
                else if (state->page == 5) appearance_page(ui, state);
                else if (state->page == 6) wallpaper_page(ui, state);
                else dashboard_home(ui, state, s, d, busy);
            }
        }
        if (state->page == 5) appearance_actions(ui, state);
    }
    return close;
}
