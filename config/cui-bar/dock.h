/* Workspace window dock: bounded dwm snapshot, no shell, no guessed windows. */
#ifndef CUI_BAR_DOCK_H
#define CUI_BAR_DOCK_H
#include "../dwm/dock_protocol.h"
static int dock_decode(DockData *out, const unsigned long *data, unsigned long n, Window owner, int monitor) {
    DockData next = {0}; unsigned long i, count;
    if (!data || n < 4 || data[0] != DWM_DOCK_VERSION || !owner || data[1] != owner ||
        data[3] > DWM_DOCK_MAX_WINDOWS || data[2] < data[3] || n != 4 + data[3] * 3) return 0;
    count = data[3];
    for (i = 0; i < count; i++) {
        unsigned long win = data[4 + 3*i], mon = data[5 + 3*i], flags = data[6 + 3*i]; unsigned long j;
        if (!win || win > UINT32_MAX || mon > INT_MAX || flags > (DWM_DOCK_SELECTED | DWM_DOCK_URGENT)) return 0;
        for (j = 0; j < i; j++) if (data[4 + 3*j] == win) return 0;
        if ((int)mon == monitor) {
            DockItem *e = &next.items[next.count++];
            e->win = (Window)win; e->selected = !!(flags & DWM_DOCK_SELECTED); e->urgent = !!(flags & DWM_DOCK_URGENT);
        }
    }
    next.available = 1; next.truncated = data[2] > count; *out = next; return 1;
}
static void dock_copy_title(char *dst, size_t cap, const unsigned char *src, size_t length) {
    size_t take = length < cap - 1 ? length : cap - 1;
    if (take < length) while (take && (src[take] & 0xc0) == 0x80) take--;
    memcpy(dst, src, take); dst[take] = 0;
}
static void dock_window_info(Bar *b, DockItem *item) {
    Atom type; int format; unsigned long n, left; unsigned char *data = NULL;
    XClassHint hint = {0}; char *legacy = NULL;
    if (XGetWindowProperty(b->dpy, item->win, b->dock_title_atom, 0, 128, False, b->dock_utf8_atom,
                           &type, &format, &n, &left, &data) == Success && data &&
        type == b->dock_utf8_atom && format == 8 && n > 0) {
        dock_copy_title(item->title, sizeof item->title, data, n);
    }
    if (data) XFree(data);
    if (!item->title[0] && XFetchName(b->dpy, item->win, &legacy) && legacy)
        dock_copy_title(item->title, sizeof item->title, (const unsigned char *)legacy, strlen(legacy));
    if (legacy) XFree(legacy);
    if (XGetClassHint(b->dpy, item->win, &hint)) {
        copystr(item->class_name, sizeof item->class_name, hint.res_class ? hint.res_class : hint.res_name);
    }
    if (hint.res_class) XFree(hint.res_class);
    if (hint.res_name) XFree(hint.res_name);
    if (!item->title[0]) copystr(item->title, sizeof item->title, item->class_name[0] ? item->class_name : "Window");
}
static void dock_load(Bar *b, int monitor, DockData *result) {
    Atom type; int format, i; unsigned long n, left; unsigned char *data = NULL;
    Window owner = bar_wm_owner(b); DockData next = {0};
    if (owner && XGetWindowProperty(b->dpy, b->root, b->dock_atom, 0, 4 + DWM_DOCK_MAX_WINDOWS * 3,
                                    False, XA_CARDINAL, &type, &format, &n, &left, &data) == Success &&
        data && type == XA_CARDINAL && format == 32 && !left &&
        dock_decode(&next, (unsigned long *)data, n, owner, monitor)) {
        for (i = 0; i < next.count; i++) dock_window_info(b, &next.items[i]);
    }
    if (data) XFree(data);
    *result = next;
}
static void dock_read(Bar *b) {
    dock_load(b, b->popup_monitor, &b->dock_data); b->dock_generation++;
}
static const char *dock_icon(const char *name) {
    if (keymap_match(name, "firefox") || keymap_match(name, "chrome") || keymap_match(name, "browser")) return CUI_ICON_GLOBE;
    if (keymap_match(name, "terminal") || keymap_match(name, "ghostty") || keymap_match(name, "alacritty")) return CUI_ICON_TERMINAL;
    if (keymap_match(name, "code") || keymap_match(name, "editor")) return CUI_ICON_CODE;
    if (keymap_match(name, "file") || keymap_match(name, "nemo") || keymap_match(name, "thunar")) return CUI_ICON_FOLDER;
    if (keymap_match(name, "music") || keymap_match(name, "spotify")) return CUI_ICON_MUSIC;
    if (keymap_match(name, "vlc") || keymap_match(name, "video")) return CUI_ICON_VIDEO;
    return CUI_ICON_GRID_3X3;
}
static int dock_page_size(int width) {
    int n = (width - 72) / 52;
    if (n < 1) n = 1;
    if (n > 10) n = 10;
    return n;
}
static int dock_click_valid(const Bar *b, Window target) {
    return target != None && (!b->dock_mouse_in_progress ||
        (b->dock_generation == b->dock_press_generation && b->dock_page == b->dock_press_page));
}
/* Only returns an intent. The caller dismisses the popup before sending it. */
static Window dock_page(cui_ctx *ui, Bar *b, int *close) {
    DockData *d = &b->dock_data; int page_size = dock_page_size(b->popup_width);
    int pages = (d->count + page_size - 1) / page_size, first, last, i;
    Window chosen = None; char status[96];
    if (pages < 1) pages = 1;
    if (b->dock_page >= pages) b->dock_page = pages - 1;
    if (b->dock_page < 0) b->dock_page = 0;
    first = b->dock_page * page_size; last = first + page_size;
    if (last > d->count) last = d->count;
    cui_scroll(ui, .id = "open-windows", .width = CUI_FILL, .height = CUI_FILL, .pad = 18, .gap = 14) {
        cui_row(ui, .width = CUI_FILL, .align = CUI_ALIGN_CENTER, .gap = 8) {
            cui_column(ui, .width = CUI_GROW(1), .gap = 3) {
                cui_text(ui, "Open windows", .font = CUI_FONT_MEDIUM, .size = 19);
                cui_text(ui, "Current workspace", .size = 12, .color = CUI_COLOR_TEXT_SECONDARY);
            }
            if (cui_button(ui, "Close", .size = CUI_SIZE_SM, .variant = CUI_BUTTON_GHOST)) *close = 1;
        }
        if (!d->available) {
            cui_secondary(ui, "Window data unavailable. Rebuild and restart dwm, then reopen the dock.");
        } else if (!d->count) {
            cui_secondary(ui, "No open windows on this workspace.");
        } else {
            if (d->truncated) cui_secondary(ui, "Many windows are open; some may not be listed.");
            if (pages > 1) {
                snprintf(status, sizeof status, "Page %d / %d", b->dock_page + 1, pages);
                cui_row(ui, .width = CUI_FILL, .align = CUI_ALIGN_CENTER, .gap = 8) {
                    if (cui_button(ui, "Previous", .size = CUI_SIZE_SM, .disabled = b->dock_page == 0)) b->dock_page--;
                    cui_text(ui, status, .size = 12, .color = CUI_COLOR_TEXT_SECONDARY);
                    if (cui_button(ui, "Next", .size = CUI_SIZE_SM, .disabled = b->dock_page + 1 >= pages)) b->dock_page++;
                }
            }
            /* Dock owns a floating surface; room above it allows magnification. */
            cui_box(ui, .width = CUI_FILL, .height = CUI_PX(18)) { }
            cui_dock(ui, "workspace-dock", .size = 40, .magnify = 1.25f) {
                for (i = first; i < last; i++) {
                    DockItem *e = &d->items[i];
                    if (cui_dock_item(ui, dock_icon(e->class_name), e->title, .running = true,
                                      .color = e->urgent ? CUI_RGB(0x784b50) : e->selected ? CUI_RGB(0x426984) : CUI_RGB(0x303b46)))
                        chosen = e->win;
                }
            }
            cui_text(ui, "Select a window to focus it", .size = 12, .color = CUI_COLOR_TEXT_SECONDARY);
            for (i = first; i < last; i++) {
                DockItem *e = &d->items[i];
                cui_push_id_int(ui, i);
                cui_row(ui, .width = CUI_FILL, .align = CUI_ALIGN_CENTER, .gap = 8) {
                    cui_text(ui, e->title, .width = CUI_GROW(1), .size = 13, .nowrap = true);
                    if (e->selected) cui_text(ui, "Active", .size = 11, .color = CUI_COLOR_INFO);
                    if (cui_button(ui, "Focus", .size = CUI_SIZE_SM, .variant = CUI_BUTTON_GHOST)) chosen = e->win;
                }
                cui_pop_id(ui);
            }
        }
    }
    return chosen;
}
#endif
