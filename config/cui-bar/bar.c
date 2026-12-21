/* Standalone CUI/Xlib bar, popup and XEmbed tray; small X11 IPC with dwm. */
#include <X11/Xatom.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/XKBlib.h>
#include <X11/keysym.h>
#include <cui/cui_icons.h>
#include <fcntl.h>
#include <glob.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <poll.h>
#include <cui/cui.h>
#include <cui/cui_render.h>
#include <errno.h>
#include <dirent.h>
#include <dlfcn.h>
#include <strings.h>
#include <sys/stat.h>
#include <limits.h>
#include <math.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <time.h>
#include <unistd.h>
#include "../dwm/lock_screen.h"
#include "../dwm/dashboard_backend.h"
#include "../dwm/dashboard/desktop_controls.h"
#include "../dwm/dashboard/persian_font.h"
#include "../dwm/dashboard/ui_fonts.h"
#include "island.h"
#include "notification_live.h"
#include "album_fetch.h"
#include "weather.h"

#define HEIGHT 28
#define TOP_GAP 8
#define SIDE_GAP 10
#define RADIUS 8
#define ICON_SIZE 18
#define ICON_SLOT 30
#define MAX_ICONS 64
#define MAX_CPU_THREADS 128
#define PAD 8
#define BUTTON_WIDTH 92
#define NET_WIDTH(width) ((width) >= 850 ? 166 : 106)
#define RIGHT_MODULES(width) (392 + NET_WIDTH(width) - 62)
#define CLOCK_CELL_WIDTH 84
#define TRAY_PAD 8
#define XEMBED_EMBEDDED_NOTIFY 0
#define XEMBED_WINDOW_ACTIVATE 1
#define XEMBED_MAPPED 1

#include "../dwm/keymap_protocol.h"
#include "../dwm/dock_protocol.h"
#include "../dwm/zen_protocol.h"
#include "../dwm/palette_protocol.h"
typedef struct {
    int mouse, category; unsigned int mods, code;
    char name[96], action[160], combo[192];
} KeymapEntry;
typedef struct {
    KeymapEntry entries[DWM_KEYMAP_MAX_ENTRIES];
    int available, count; unsigned long total_keys, total_mouse;
    int diagram_mods; char query[128];
} KeymapData;
typedef struct { Window win; int selected, urgent; char title[160], class_name[96]; } DockItem;
typedef struct { DockItem items[DWM_DOCK_MAX_WINDOWS]; int available, count, truncated; } DockData;
typedef struct { Window win; int mapped; } TrayIcon;
typedef struct { Window win, zen_bg; int id, x, y, width, height, mapped, fullscreen;
    int bg_x, bg_y, bg_width, bg_height, bg_shape_failed, bg_color_allocated;
    unsigned long bg_pixel; char bg_clock[32], bg_date[16];
    unsigned long active, occupied, urgent; cui_ctx *ui; } Panel;
typedef struct {
    Display *dpy;
    int screen, width;
    Window root, win;
    GC gc;
    Atom selection, manager, opcode, orientation, visual, xembed, xembed_info;
    Atom state_atom, command_atom, wm_atom, xkb_rules, dock_atom, dock_title_atom, dock_utf8_atom, appearance_atom, control_atom;
    unsigned long active, occupied, urgent;
    int zen_mode, zen_supported, zen_background_supported, bar_layout;
    cui_ctx *zen_clock_ui;
    int mx, my, mw, tag_count, worker_fd, worker_busy, worker_completed, worker_waiting;
    Panel panels[16]; int panel_count, current;
    Snapshot snapshot;
    DesktopState desktop;
    int ethernet, network_available, cpu, memory, temperature, battery;
    unsigned long long cpu_total, cpu_idle, core_total[MAX_CPU_THREADS], core_idle[MAX_CPU_THREADS];
    int core_load[MAX_CPU_THREADS], core_id[MAX_CPU_THREADS], core_count, core_seen;
    unsigned long memory_total_kb, memory_used_kb;
    char clock[32], date[16], language[12], battery_status[24];
    TrayIcon icons[MAX_ICONS];
    int count, tray_width;
    cui_sw_renderer *renderer;
    cui_ctx *ui;
    Window popup, popup_previous_focus; int popup_previous_revert;
    int popup_width, popup_height, popup_page, popup_dirty, popup_calendar, popup_notifications, popup_user, popup_keymap, popup_dock, popup_monitor;
    cui_date calendar_month, calendar_selected;
    KeymapData keymap;
    DockData dock_data; unsigned long dock_generation, dock_press_generation;
    int dock_page, dock_press_page, dock_mouse_in_progress;
    Weather weather; int weather_fd;
    int island_fd, island_initialized, island_live; double island_notice_until; IslandFrame island;
    cui_ctx *popup_ui; double popup_frame_at, tooltip_frame_at;
    cui_texture album_texture; char album_url[1024]; int album_fd; unsigned int album_serial;
    float music_seek; int music_seek_pending; char seek_player[128], seek_track[256], seek_title[192], seek_artist[160];
    int card_mouse_down, card_seek_valid;
    char card_player[128], card_track[256], card_title[192], card_artist[160];
    int live_fd, live_seen, live_active_seen, live_generation, live_texture_generation;
    double live_until, live_started; LiveNotice live_notice; cui_texture live_texture;
    struct { char path[512]; cui_texture texture; } notice_images[ISLAND_NOTICES];
    Window tooltip; cui_ctx *tooltip_ui; int tooltip_kind, tooltip_panel, tooltip_width, tooltip_height;
} Bar;
#include "keymap.h"
#include "dock.h"
static volatile sig_atomic_t running = 1;
static void terminate(int sig) { (void)sig; running = 0; }
/* Icons can disappear between receiving their ID and sending X requests. */
static int xerror(Display *display, XErrorEvent *event) {
    if (event->error_code != BadWindow && event->error_code != BadDrawable && event->error_code != BadMatch) {
        char text[128]; XGetErrorText(display, event->error_code, text, sizeof text);
        fprintf(stderr, "cui-bar: X11 error: %s\n", text);
    }
    return 0;
}
static void launch(const char *program) {
    pid_t child = fork();
    if (child == 0) {
        setsid(); execlp(program, program, (char *)NULL);
        fprintf(stderr, "cui-bar: could not start %s: %s\n", program, strerror(errno)); _exit(127);
    }
    if (child < 0) fprintf(stderr, "cui-bar: fork failed: %s\n", strerror(errno));
}
/* Match dwm's existing external power menu; never invoke a shutdown directly. */
static void launch_power_menu(void) {
    pid_t child = fork();
    if (child == 0) {
        setsid(); execlp("mel", "mel", "--power", (char *)NULL);
        fprintf(stderr, "cui-bar: could not start mel power menu: %s\n", strerror(errno)); _exit(127);
    }
    if (child < 0) fprintf(stderr, "cui-bar: could not start power menu: %s\n", strerror(errno));
}
static void xembed(Bar *b, Window icon, long message, long detail, long data1, long data2) {
    XEvent e; memset(&e, 0, sizeof e);
    e.xclient.type = ClientMessage; e.xclient.window = icon;
    e.xclient.message_type = b->xembed; e.xclient.format = 32;
    e.xclient.data.l[0] = CurrentTime; e.xclient.data.l[1] = message;
    e.xclient.data.l[2] = detail; e.xclient.data.l[3] = data1; e.xclient.data.l[4] = data2;
    XSendEvent(b->dpy, icon, False, NoEventMask, &e);
}
static int icon_index(Bar *b, Window w) {
    int i; for (i = 0; i < b->count; i++) if (b->icons[i].win == w) return i;
    return -1;
}
static int icon_mapped(Bar *b, Window w) {
    Atom type; int format; unsigned long count, left; unsigned char *data = NULL;
    int mapped = 1;
    if (XGetWindowProperty(b->dpy, w, b->xembed_info, 0, 2, False, b->xembed_info,
                           &type, &format, &count, &left, &data) == Success &&
        data && type == b->xembed_info && format == 32 && count >= 2)
        mapped = (((unsigned long *)data)[1] & XEMBED_MAPPED) != 0;
    if (data) XFree(data);
    return mapped;
}
static void position_icons(Bar *b) {
    int i, n = 0, x;
    int limit = (b->width - (24 + b->tag_count * 28 + RIGHT_MODULES(b->width) + 120)) / ICON_SLOT;
    if (limit < 0) limit = 0;
    if (limit > 8) limit = 8;
    for (i = 0; i < b->count; i++) if (b->icons[i].mapped && n < limit) n++;
    b->tray_width = n ? n * ICON_SLOT + TRAY_PAD : 0;
    x = b->width - RIGHT_MODULES(b->width) - b->tray_width + TRAY_PAD / 2;
    n = 0;
    for (i = 0; i < b->count; i++) {
        if (b->icons[i].mapped && n++ < limit) {
            XMoveResizeWindow(b->dpy, b->icons[i].win, x + (ICON_SLOT - ICON_SIZE) / 2,
                              (HEIGHT - ICON_SIZE) / 2, ICON_SIZE, ICON_SIZE);
            XMapRaised(b->dpy, b->icons[i].win); x += ICON_SLOT;
        } else if (b->icons[i].mapped) XMoveWindow(b->dpy, b->icons[i].win, -ICON_SIZE, -ICON_SIZE);
        else XUnmapWindow(b->dpy, b->icons[i].win);
    }
}
static void dock(Bar *b, Window icon) {
    XWindowAttributes attr;
    if (!icon || icon == b->win || icon_index(b, icon) >= 0 || b->count >= MAX_ICONS ||
        !XGetWindowAttributes(b->dpy, icon, &attr)) return;
    b->icons[b->count].win = icon;
    b->icons[b->count].mapped = icon_mapped(b, icon);
    b->count++;
    XAddToSaveSet(b->dpy, icon);
    XSelectInput(b->dpy, icon, StructureNotifyMask | PropertyChangeMask | ResizeRedirectMask);
    XReparentWindow(b->dpy, icon, b->win, 0, 0);
    xembed(b, icon, XEMBED_EMBEDDED_NOTIFY, 0, (long)b->win, 0);
    xembed(b, icon, XEMBED_WINDOW_ACTIVATE, 0, 0, 0);
    position_icons(b);
}
static void remove_icon(Bar *b, int i) {
    if (i < 0 || i >= b->count) return;
    memmove(&b->icons[i], &b->icons[i + 1], (size_t)(b->count - i - 1) * sizeof b->icons[0]);
    b->count--; position_icons(b);
}
static int acquire_tray(Bar *b) {
    char selection[64]; XEvent event;
    unsigned long orientation = 0, visual = XVisualIDFromVisual(DefaultVisual(b->dpy, b->screen));
    snprintf(selection, sizeof selection, "_NET_SYSTEM_TRAY_S%d", b->screen);
    b->selection = XInternAtom(b->dpy, selection, False);
    b->manager = XInternAtom(b->dpy, "MANAGER", False);
    b->opcode = XInternAtom(b->dpy, "_NET_SYSTEM_TRAY_OPCODE", False);
    b->orientation = XInternAtom(b->dpy, "_NET_SYSTEM_TRAY_ORIENTATION", False);
    b->visual = XInternAtom(b->dpy, "_NET_SYSTEM_TRAY_VISUAL", False);
    b->xembed = XInternAtom(b->dpy, "_XEMBED", False);
    b->xembed_info = XInternAtom(b->dpy, "_XEMBED_INFO", False);
    XChangeProperty(b->dpy, b->win, b->orientation, XA_CARDINAL, 32, PropModeReplace, (unsigned char *)&orientation, 1);
    XChangeProperty(b->dpy, b->win, b->visual, XA_VISUALID, 32, PropModeReplace, (unsigned char *)&visual, 1);
    XGrabServer(b->dpy);
    if (XGetSelectionOwner(b->dpy, b->selection) != None) {
        XUngrabServer(b->dpy); XSync(b->dpy, False);
        fprintf(stderr, "cui-bar: another system tray is already running; stop it first.\n"); return 0;
    }
    XSetSelectionOwner(b->dpy, b->selection, b->win, CurrentTime);
    if (XGetSelectionOwner(b->dpy, b->selection) != b->win) {
        XUngrabServer(b->dpy); XSync(b->dpy, False);
        fprintf(stderr, "cui-bar: could not claim system tray.\n"); return 0;
    }
    XUngrabServer(b->dpy);
    memset(&event, 0, sizeof event);
    event.xclient.type = ClientMessage; event.xclient.window = b->root;
    event.xclient.message_type = b->manager; event.xclient.format = 32;
    event.xclient.data.l[0] = CurrentTime; event.xclient.data.l[1] = b->selection;
    event.xclient.data.l[2] = b->win;
    XSendEvent(b->dpy, b->root, False, StructureNotifyMask, &event);
    XFlush(b->dpy);
    return 1;
}

typedef struct { Snapshot snapshot; DesktopState desktop; int ethernet, network_available, completed; } WorkerFrame;
static int write_all(int fd, const void *data, size_t length) {
    const char *p = data;
    while (length) {
        ssize_t n = write(fd, p, length);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return 0;
        p += n; length -= (size_t)n;
    }
    return 1;
}
static void worker(int fd) {
    WorkerFrame frame = {0}; Request req; char output[MAX_OUTPUT];
    char *devices[] = {"nmcli", "-t", "-f", "TYPE,STATE", "device", "status", NULL};
    char message[256] = ""; time_t next_desktop = 0;
    struct pollfd p = { .fd = fd, .events = POLLIN };
    signal(SIGCHLD, SIG_DFL); signal(SIGPIPE, SIG_IGN);
    setenv("LC_ALL", "C", 1);
    for (;;) {
        int ready;
        read_snapshot(&frame.snapshot);
        if (time(NULL) >= next_desktop) { desktop_read(&frame.desktop); next_desktop = time(NULL) + 10; }
        copystr(frame.snapshot.message, sizeof frame.snapshot.message, message);
        frame.ethernet = frame.network_available = 0;
        if (run_command(devices, NULL, output, sizeof output, 2500) == 0) {
            frame.network_available = 1;
            frame.ethernet = strstr(output, "ethernet:connected") != NULL;
        }
        if (!write_all(fd, &frame, sizeof frame)) break;
        ready = poll(&p, 1, 2000);
        if (ready < 0 && errno == EINTR) continue;
        if (ready < 0 || (p.revents & (POLLHUP | POLLERR | POLLNVAL))) break;
        if (ready && (p.revents & POLLIN)) {
            size_t used = 0;
            while (used < sizeof req) {
                ssize_t n = read(fd, (char *)&req + used, sizeof req - used);
                if (n < 0 && errno == EINTR) continue;
                if (n <= 0) goto done;
                used += (size_t)n;
            }
            int rc; message[0] = 0; dashboard_action_error[0] = 0;
            if (req.type >= ACT_DISPLAY_APPLY) {
                message[0] = 0; rc = desktop_execute(&req, message, sizeof message); next_desktop = 0;
            } else rc = execute(&req);
            if (rc && !message[0]) {
                if (dashboard_action_error[0]) copystr(message, sizeof message, dashboard_action_error);
                else if (req.type == ACT_WIFI_CONNECT) copystr(message, sizeof message, "Connection failed. Check password or NetworkManager.");
                else if (req.type == ACT_BT_PAIR) copystr(message, sizeof message, "Pairing failed. A Bluetooth pairing agent may be required.");
                else copystr(message, sizeof message, "Action failed. Check device and permissions.");
            } else if (!rc && req.type < ACT_DISPLAY_APPLY) copystr(message, sizeof message, "Done.");
            wipe(&req, sizeof req);
            frame.completed++;
        }
    }
done:
    close(fd); _exit(0);
}
static int start_worker(Bar *b) {
    int fd[2]; pid_t child;
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, fd) < 0) return 0;
    fcntl(fd[0], F_SETFD, FD_CLOEXEC); fcntl(fd[1], F_SETFD, FD_CLOEXEC);
    child = fork();
    if (child == 0) { close(fd[0]); close(ConnectionNumber(b->dpy)); worker(fd[1]); }
    close(fd[1]);
    if (child < 0) { close(fd[0]); return 0; }
    fcntl(fd[0], F_SETFL, fcntl(fd[0], F_GETFL) | O_NONBLOCK);
    b->worker_fd = fd[0]; return 1;
}
static void read_stats(Bar *b);
static double island_now(void) {
    struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec / 1000000000.0;
}
static float frame_delta(double *last) {
    double now = island_now(), elapsed = *last > 0 ? now - *last : 1.0/60.0;
    *last = now;
    return (float)(elapsed > 0 ? elapsed : 1.0/60.0);
}
/* Respect CUI's animation and tooltip timers rather than redrawing at 4 FPS. */
static void timeout_for_cui(struct timeval *timeout, cui_ctx *ui) {
    float seconds; long micros, current;
    if (!ui) return;
    seconds = cui_needs_redraw(ui) ? 1.0f/60.0f : cui_next_wakeup(ui);
    if (seconds < 0) return;
    if (seconds > 3600) seconds = 3600;
    micros = (long)(seconds * 1000000.0f);
    if (micros < 1000) micros = 1000;
    current = timeout->tv_sec * 1000000L + timeout->tv_usec;
    if (micros < current) { timeout->tv_sec = micros / 1000000L; timeout->tv_usec = micros % 1000000L; }
}
static int start_island(Bar *b) {
    int fd[2]; pid_t child;
    if (socketpair(AF_UNIX, SOCK_SEQPACKET, 0, fd) < 0) return 0;
    fcntl(fd[0], F_SETFD, FD_CLOEXEC); fcntl(fd[1], F_SETFD, FD_CLOEXEC);
    child = fork();
    if (child == 0) {
        close(fd[0]); close(ConnectionNumber(b->dpy));
        if (b->worker_fd >= 0) close(b->worker_fd);
        island_worker(fd[1]);
    }
    close(fd[1]);
    if (child < 0) { close(fd[0]); return 0; }
    fcntl(fd[0], F_SETFL, fcntl(fd[0], F_GETFL) | O_NONBLOCK);
    b->island_fd = fd[0]; return 1;
}
static int start_weather(Bar *b) {
    int fd[2], configured; double lat, lon; pid_t child;
    configured = weather_location(getenv("CUI_WEATHER_LATITUDE"), getenv("CUI_WEATHER_LONGITUDE"), &lat, &lon);
    if (configured <= 0) { b->weather.invalid = configured < 0; return 1; }
    b->weather.configured = 1;
    if (socketpair(AF_UNIX, SOCK_SEQPACKET, 0, fd) < 0) return 0;
    fcntl(fd[0], F_SETFD, FD_CLOEXEC); fcntl(fd[1], F_SETFD, FD_CLOEXEC);
    child = fork();
    if (!child) {
        close(fd[0]); close(ConnectionNumber(b->dpy));
        if (b->worker_fd >= 0) close(b->worker_fd);
        if (b->island_fd >= 0) close(b->island_fd);
        if (b->live_fd >= 0) close(b->live_fd);
        if (b->album_fd >= 0) close(b->album_fd);
        weather_worker(fd[1], lat, lon);
    }
    close(fd[1]); if (child < 0) { close(fd[0]); return 0; }
    fcntl(fd[0], F_SETFL, fcntl(fd[0], F_GETFL) | O_NONBLOCK); b->weather_fd=fd[0]; return 1;
}
static int start_album(Bar *b) {
    int fd[2]; pid_t child;
    if (socketpair(AF_UNIX, SOCK_SEQPACKET, 0, fd) < 0) return 0;
    fcntl(fd[0], F_SETFD, FD_CLOEXEC); fcntl(fd[1], F_SETFD, FD_CLOEXEC);
    child = fork();
    if (!child) {
        close(fd[0]); close(ConnectionNumber(b->dpy));
        if (b->worker_fd >= 0) close(b->worker_fd);
        if (b->island_fd >= 0) close(b->island_fd);
        if (b->live_fd >= 0) close(b->live_fd);
        album_worker(fd[1]);
    }
    close(fd[1]);
    if (child < 0) { close(fd[0]); return 0; }
    fcntl(fd[0], F_SETFL, fcntl(fd[0], F_GETFL) | O_NONBLOCK);
    b->album_fd = fd[0]; return 1;
}
static int start_live(Bar *b) {
    int fd[2]; pid_t child;
    if (socketpair(AF_UNIX, SOCK_SEQPACKET, 0, fd) < 0) return 0;
    fcntl(fd[0], F_SETFD, FD_CLOEXEC); fcntl(fd[1], F_SETFD, FD_CLOEXEC);
    child = fork();
    if (!child) {
        close(fd[0]); close(ConnectionNumber(b->dpy));
        if (b->worker_fd >= 0) close(b->worker_fd);
        if (b->island_fd >= 0) close(b->island_fd);
        live_worker(fd[1]);
    }
    close(fd[1]);
    if (child < 0) { close(fd[0]); return 0; }
    fcntl(fd[0], F_SETFL, fcntl(fd[0], F_GETFL) | O_NONBLOCK);
    b->live_fd = fd[0]; return 1;
}
static int island_send(Bar *b, const IslandRequest *request) {
    if (b->island_fd >= 0 && send(b->island_fd, request, sizeof *request, MSG_DONTWAIT | MSG_NOSIGNAL) == sizeof *request) return 1;
    fprintf(stderr, "cui-bar: could not queue island action\n"); return 0;
}
static void island_request(Bar *b, int action, int id) {
    IslandRequest request = {.action = action, .id = id}; island_send(b, &request);
}
static void island_action(Bar *b, int action) {
    IslandRequest request = {.action = action};
    copystr(request.player, sizeof request.player, b->island.player);
    island_send(b, &request);
}
static void next_keyboard_layout(Bar *b) {
    XkbStateRec state; XkbDescPtr keyboard = XkbGetMap(b->dpy, 0, XkbUseCoreKbd);
    if (!keyboard) return;
    if (XkbGetControls(b->dpy, XkbAllControlsMask, keyboard) == Success && keyboard->ctrls && keyboard->ctrls->num_groups > 1 &&
        XkbGetState(b->dpy, XkbUseCoreKbd, &state) == Success)
        XkbLockGroup(b->dpy, XkbUseCoreKbd, (state.group + 1) % keyboard->ctrls->num_groups);
    XkbFreeKeyboard(keyboard, XkbAllComponentsMask, True);
    XSync(b->dpy, False); read_stats(b);
}
static void audio_action(Bar *b, Action type, int value) {
    Request req = {0};
    if (b->worker_fd < 0 || b->worker_busy) return;
    req.type = type; req.value = value;
    if (send(b->worker_fd, &req, sizeof req, MSG_DONTWAIT | MSG_NOSIGNAL) == sizeof req) {
        b->worker_busy = 1; b->worker_waiting = b->worker_completed + 1;
    } else fprintf(stderr, "cui-bar: could not queue action\n");
}
static void send_command(Bar *b, long command, long value, int monitor) {
    XEvent e; memset(&e, 0, sizeof e);
    e.xclient.type = ClientMessage; e.xclient.window = b->root;
    e.xclient.message_type = b->command_atom; e.xclient.format = 32;
    e.xclient.data.l[0] = command; e.xclient.data.l[1] = value; e.xclient.data.l[2] = monitor;
    XSendEvent(b->dpy, b->root, False, SubstructureRedirectMask | SubstructureNotifyMask, &e);
    XFlush(b->dpy);
}
/* Shape the actual X window, not just the pixels, so corners show the desktop. */
static void shape_window(Bar *b, Window win, int width, int height, int radius) {
    typedef int (*Query)(Display *, int *, int *);
    typedef void (*Combine)(Display *, Window, int, int, int, Pixmap, int);
    static void *lib;
    if (!lib) lib = dlopen("libXext.so.6", RTLD_LAZY | RTLD_LOCAL);
    Query query; Combine combine; int event, error; Pixmap mask; GC gc;
    if (!lib) return;
    *(void **)(&query) = dlsym(lib, "XShapeQueryExtension");
    *(void **)(&combine) = dlsym(lib, "XShapeCombineMask");
    if (!query || !combine || !query(b->dpy, &event, &error)) { return; }
    if (width < radius * 2) radius = width / 2;
    if (height < radius * 2) radius = height / 2;
    mask = XCreatePixmap(b->dpy, win, width, height, 1);
    gc = XCreateGC(b->dpy, mask, 0, NULL);
    XSetForeground(b->dpy, gc, 0); XFillRectangle(b->dpy, mask, gc, 0, 0, width, height);
    XSetForeground(b->dpy, gc, 1);
    XFillRectangle(b->dpy, mask, gc, radius, 0, width - radius * 2, height);
    XFillRectangle(b->dpy, mask, gc, 0, radius, width, height - radius * 2);
    XFillArc(b->dpy, mask, gc, 0, 0, radius * 2, radius * 2, 0, 360 * 64);
    XFillArc(b->dpy, mask, gc, width - radius * 2, 0, radius * 2, radius * 2, 0, 360 * 64);
    XFillArc(b->dpy, mask, gc, 0, height - radius * 2, radius * 2, radius * 2, 0, 360 * 64);
    XFillArc(b->dpy, mask, gc, width - radius * 2, height - radius * 2, radius * 2, radius * 2, 0, 360 * 64);
    combine(b->dpy, win, 0 /* ShapeBounding */, 0, 0, mask, 0 /* ShapeSet */);
    XFreeGC(b->dpy, gc); XFreePixmap(b->dpy, mask);
}
static void use_panel(Bar *b, int i) {
    Panel *p = &b->panels[i];
    b->current = i; b->win = p->win; b->width = p->width;
    b->mx = p->x; b->my = p->y; b->mw = p->width;
    b->active = p->active; b->occupied = p->occupied; b->urgent = p->urgent;
}
static int panel_index(Bar *b, Window w) {
    int i; for (i = 0; i < b->panel_count; i++) if (b->panels[i].win == w) return i;
    return -1;
}
static void close_popup(Bar *b);
static void close_tooltip(Bar *b);
static void style(cui_ctx *ui);
static void zen_style(cui_ctx *ui, int enabled);
static void zen_background_sync(Bar *b, Panel *p, int x, int y, int width, int height);
static void zen_background_destroy(Bar *b, Panel *p);
static int zen_background_draw(Bar *b, Panel *p);
/* Accept the old geometry-only protocol too, so upgrading the bar first is safe. */
static int workspace_header(const unsigned long *v, unsigned long n, int *count, int *stride) {
    if (n < 3 || (v[0] != 2 && v[0] != 3)) return 0;
    *stride = v[0] == 3 ? 9 : 8;
    if (v[1] < 1 || v[1] > 16 || n < 3 + v[1] * (unsigned)*stride) return 0;
    *count = (int)v[1]; return 1;
}
static void read_workspace(Bar *b) {
    Atom type; int format; unsigned long n, left; unsigned char *data = NULL;
    if (XGetWindowProperty(b->dpy, b->root, b->state_atom, 0, 3 + 16 * 9, False, XA_CARDINAL,
                           &type, &format, &n, &left, &data) == Success && data &&
        type == XA_CARDINAL && format == 32) {
        unsigned long *v = (unsigned long *)data;
        int count, stride, i;
        if (!workspace_header(v, n, &count, &stride)) goto done;
        b->tag_count = v[2] > 9 ? 9 : (int)v[2];
        b->zen_supported = stride == 9 && (v[3 + 8] & DWM_BAR_FLAG_ZEN_SUPPORTED);
        b->zen_mode = b->zen_supported && (v[3 + 8] & DWM_BAR_FLAG_ZEN);
        b->zen_background_supported = stride == 9 && (v[3 + 8] & DWM_BAR_FLAG_ZEN_BACKGROUND);
        if (b->popup_ui) zen_style(b->popup_ui, b->zen_mode);
        if (b->tooltip_ui) zen_style(b->tooltip_ui, b->zen_mode);
        for (i = 0; i < count; i++) {
            int at = 3 + i * stride, old_id = b->panels[i].id;
            Panel *p = &b->panels[i];
            int is_new = i >= b->panel_count;
            int was_uninitialized = p->width <= 1;
            int old_x = p->x, old_y = p->y, old_width = p->width;
            if (is_new) {
                XSetWindowAttributes attr;
                p->mapped = 0;
                p->ui = cui_create(&(cui_ctx_desc){.renderer = cui_sw_iface(b->renderer), .theme = CUI_THEME_DARK});
                if (p->ui) {
                    zen_style(p->ui, b->zen_mode); cui_theme_get(p->ui)->control_sm = 22;
                    cui_theme_get(p->ui)->text_sm = 11; cui_theme_get(p->ui)->radius_control = 6;
                    ui_fonts_setup_override(p->ui, getenv("CUI_BAR_FONT"));
                }
                attr.override_redirect = True; attr.background_pixel = BlackPixel(b->dpy, b->screen);
                attr.event_mask = ExposureMask | ButtonPressMask | ButtonReleaseMask | PointerMotionMask | EnterWindowMask | LeaveWindowMask;
                p->win = XCreateWindow(b->dpy, b->root, 0, 0, 1, HEIGHT, 0, DefaultDepth(b->dpy, b->screen),
                                       InputOutput, DefaultVisual(b->dpy, b->screen), CWOverrideRedirect | CWBackPixel | CWEventMask, &attr);
            }
            if (p->ui) zen_style(p->ui, b->zen_mode);
            p->id = (int)v[at]; p->fullscreen = stride == 9 && (v[at + 8] & 1);
            zen_background_sync(b, p, (int32_t)v[at + 4], (int32_t)v[at + 5], (int)v[at + 6], (int)v[at + 7]);
            if (old_id != p->id && p->zen_bg) send_command(b, DWM_ZEN_BACKGROUND_COMMAND, (long)p->zen_bg, p->id);
            p->active = v[at + 1]; p->occupied = v[at + 2]; p->urgent = v[at + 3];
            p->x = (int32_t)v[at + 4]; p->y = (int32_t)v[at + 5] + TOP_GAP;
            p->width = (int)v[at + 6]; p->height = (int)v[at + 7] - TOP_GAP;
            if (p->width > SIDE_GAP * 2 + 1) { p->x += SIDE_GAP; p->width -= SIDE_GAP * 2; }
            if (p->width <= 0 || p->width > 32767) p->width = 1;
            XMoveResizeWindow(b->dpy, p->win, p->x, p->y, p->width, HEIGHT);
            if (is_new || old_width != p->width) shape_window(b, p->win, p->width, HEIGHT, RADIUS);
            if (p->fullscreen) {
                if (b->popup && b->popup_monitor == p->id) close_popup(b);
                if (b->tooltip && b->tooltip_panel == i) close_tooltip(b);
                if (p->mapped) {
                    if (p->ui) { cui_input_mouse_leave(p->ui); cui_input_mouse_button(p->ui, CUI_MOUSE_LEFT, false); }
                    XUnmapWindow(b->dpy, p->win); p->mapped = 0;
                }
            } else if (!p->mapped) {
                XMapRaised(b->dpy, p->win); p->mapped = 1;
            }
            if (is_new || old_id != p->id || was_uninitialized || old_x != p->x || old_y != p->y || old_width != p->width) send_command(b, 2, (long)p->win, p->id);
        }
        for (i = count; i < b->panel_count; i++) {
            zen_background_destroy(b, &b->panels[i]);
            XDestroyWindow(b->dpy, b->panels[i].win);
            if (b->panels[i].ui) cui_destroy(b->panels[i].ui);
            memset(&b->panels[i], 0, sizeof b->panels[i]);
        }
        b->panel_count = count;
        use_panel(b, 0); position_icons(b);
    }
done:
    if (data) XFree(data);
}

static int read_int(const char *path) {
    FILE *f = fopen(path, "r"); int n = -1;
    if (f) { if (fscanf(f, "%d", &n) != 1) n = -1; fclose(f); }
    return n;
}
/* Prefer actual CPU hwmon sensors over unrelated thermal zones. */
static int cpu_temperature(void) {
    const char *override = getenv("CUI_BAR_TEMP_PATH");
    const char *cpu_names[] = {"coretemp", "k10temp", "zenpower", "cpu", "x86_pkg_temp", "soc_thermal", NULL};
    glob_t g = {0}; char path[PATH_MAX], name[128]; int i, j, best = -1;
    if (override && *override) {
        int t = read_int(override); return t > 1000 && t < 150000 ? t / 1000 : t >= 0 && t < 150 ? t : -1;
    }
    if (!glob("/sys/class/hwmon/hwmon*/name", 0, NULL, &g)) {
        for (i = 0; i < (int)g.gl_pathc; i++) {
            FILE *f = fopen(g.gl_pathv[i], "r"); char *slash; glob_t sensors = {0};
            if (!f) continue;
            if (!fgets(name, sizeof name, f)) { fclose(f); continue; } fclose(f);
            for (j = 0; cpu_names[j] && !strstr(name, cpu_names[j]); j++) ;
            if (!cpu_names[j]) continue;
            snprintf(path, sizeof path, "%s", g.gl_pathv[i]); slash = strrchr(path, '/');
            if (!slash || (size_t)(slash - path) + sizeof "/temp*_input" > sizeof path) continue;
            strcpy(slash, "/temp*_input");
            if (!glob(path, 0, NULL, &sensors)) {
                size_t k;
                for (k = 0; k < sensors.gl_pathc; k++) {
                    int v = read_int(sensors.gl_pathv[k]);
                    if (v >= 1000 && v < 150000 && v / 1000 > best) best = v / 1000;
                }
            }
            globfree(&sensors);
        }
    }
    globfree(&g); if (best >= 0) return best;
    memset(&g, 0, sizeof g);
    if (!glob("/sys/class/thermal/thermal_zone*/type", 0, NULL, &g)) {
        for (i = 0; i < (int)g.gl_pathc; i++) {
            FILE *f = fopen(g.gl_pathv[i], "r"); char *slash; int v;
            if (!f) continue;
            if (!fgets(name, sizeof name, f)) { fclose(f); continue; } fclose(f);
            for (j = 0; cpu_names[j] && !strstr(name, cpu_names[j]); j++) ;
            if (!cpu_names[j]) continue;
            snprintf(path, sizeof path, "%s", g.gl_pathv[i]); slash = strrchr(path, '/');
            if (!slash) continue;
            strcpy(slash, "/temp"); v = read_int(path);
            if (v >= 1000 && v < 150000 && v / 1000 > best) best = v / 1000;
        }
    }
    globfree(&g); return best;
}
static void read_cpu_stream(Bar *b, FILE *f) {
    char line[256]; unsigned long long v[8] = {0}, total = 0, idle; int i;
    if (fgets(line, sizeof line, f) && sscanf(line, "cpu %llu %llu %llu %llu %llu %llu %llu %llu",
        &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6], &v[7]) >= 4) {
        for (i = 0; i < 8; i++) total += v[i];
        idle = v[3] + v[4];
        if (b->cpu_total && total > b->cpu_total && idle >= b->cpu_idle &&
            idle - b->cpu_idle <= total - b->cpu_total)
            b->cpu = (int)(100 * ((total - b->cpu_total) - (idle - b->cpu_idle)) / (total - b->cpu_total));
        b->cpu_total = total; b->cpu_idle = idle;
    }
    b->core_count = b->core_seen = 0;
    while (fgets(line, sizeof line, f) && !strncmp(line, "cpu", 3)) {
        int id, count; unsigned long long fields[8] = {0}, sum = 0, core_idle; int k, slot;
        if (!isdigit((unsigned char)line[3])) continue;
        count = sscanf(line, "cpu%d %llu %llu %llu %llu %llu %llu %llu %llu", &id,
                       &fields[0], &fields[1], &fields[2], &fields[3], &fields[4], &fields[5], &fields[6], &fields[7]);
        if (count < 5 || id < 0) continue;
        b->core_seen++;
        if (id >= MAX_CPU_THREADS) continue;
        for (k = 0; k < 8; k++) sum += fields[k];
        core_idle = fields[3] + fields[4]; slot = b->core_count++;
        b->core_id[slot] = id; b->core_load[slot] = -1;
        if (b->core_total[id] && sum > b->core_total[id] && core_idle >= b->core_idle[id] &&
            core_idle - b->core_idle[id] <= sum - b->core_total[id])
            b->core_load[slot] = (int)(100 * ((sum - b->core_total[id]) - (core_idle - b->core_idle[id])) / (sum - b->core_total[id]));
        b->core_total[id] = sum; b->core_idle[id] = core_idle;
    }
}
static void read_stats(Bar *b) {
    FILE *f; char line[256]; int i;
    unsigned long mem_total = 0, mem_available = 0;
    glob_t paths = {0}; time_t now = time(NULL); struct tm tm;
    localtime_r(&now, &tm); strftime(b->clock, sizeof b->clock, "%H:%M", &tm);
    strftime(b->date, sizeof b->date, "%Y-%m-%d", &tm);
    f = fopen("/proc/stat", "r");
    if (f) { read_cpu_stream(b, f); fclose(f); }
    f = fopen("/proc/meminfo", "r");
    if (f) {
        while (fgets(line, sizeof line, f)) {
            sscanf(line, "MemTotal: %lu", &mem_total);
            sscanf(line, "MemAvailable: %lu", &mem_available);
        }
        fclose(f);
        if (mem_total && mem_available <= mem_total) {
            b->memory = (int)(100 * (mem_total - mem_available) / mem_total);
            b->memory_total_kb = mem_total; b->memory_used_kb = mem_total - mem_available;
        }
    }
    b->temperature = cpu_temperature(); b->battery = -1; b->battery_status[0] = 0;
    if (!glob("/sys/class/power_supply/BAT*/capacity", 0, NULL, &paths) && paths.gl_pathc) {
        char status_path[PATH_MAX], *slash;
        b->battery = read_int(paths.gl_pathv[0]);
        snprintf(status_path, sizeof status_path, "%s", paths.gl_pathv[0]);
        slash = strrchr(status_path, '/');
        if (slash && (size_t)(slash - status_path) + sizeof "/status" <= sizeof status_path) {
            strcpy(slash, "/status"); f = fopen(status_path, "r");
            if (f) {
                if (fgets(b->battery_status, sizeof b->battery_status, f))
                    b->battery_status[strcspn(b->battery_status, "\r\n")] = 0;
                fclose(f);
            }
        }
    }
    globfree(&paths);
    {
        XkbStateRec state; Atom actual; int format; unsigned long n, left; unsigned char *data = NULL;
        snprintf(b->language, sizeof b->language, "--");
        if (XkbGetState(b->dpy, XkbUseCoreKbd, &state) == Success &&
            XGetWindowProperty(b->dpy, b->root, b->xkb_rules, 0, 4096, False, XA_STRING,
                               &actual, &format, &n, &left, &data) == Success &&
            actual == XA_STRING && format == 8 && data) {
            size_t pos = 0, end; unsigned int group = 0;
            for (i = 0; i < 2 && pos < n; i++) { while (pos < n && data[pos]) pos++; if (pos < n) pos++; }
            while (pos < n && data[pos] && group < state.group) {
                while (pos < n && data[pos] && data[pos] != ',') pos++;
                if (pos < n && data[pos] == ',') { pos++; group++; } else break;
            }
            end = pos; while (end < n && data[end] && data[end] != ',') end++;
            if (group == state.group && end > pos) {
                size_t len = end - pos; if (len >= sizeof b->language) len = sizeof b->language - 1;
                memcpy(b->language, data + pos, len); b->language[len] = 0;
                if (!strcmp(b->language, "ir")) strcpy(b->language, "fa");
                for (pos = 0; b->language[pos]; pos++) b->language[pos] = (char)toupper((unsigned char)b->language[pos]);
            }
        }
        if (data) XFree(data);
    }
}

/* The control center belongs to the bar process: one popup, one event loop,
 * and the same asynchronous worker used by the status modules. */
static Bar *popup_bar;
static bool request_action(Action action, const char *arg, const char *password, int value) {
    Request req = {0}; bool ok = false; Bar *b = popup_bar;
    if (!b || b->worker_fd < 0 || b->worker_busy) return false;
    req.type = action; req.value = value;
    copystr(req.arg, sizeof req.arg, arg); copystr(req.password, sizeof req.password, password);
    if (send(b->worker_fd, &req, sizeof req, MSG_DONTWAIT | MSG_NOSIGNAL) == sizeof req) {
        b->worker_busy = 1; b->worker_waiting = b->worker_completed + 1; ok = true;
    }
    if (!ok) copystr(b->snapshot.message, sizeof b->snapshot.message, "Could not send action to the service worker.");
    wipe(&req, sizeof req); return ok;
}
static void open_settings(const char *program) { launch(program); }
#include "popup_content.h"
static UIState popup_state;
static void zen_style(cui_ctx *ui, int enabled) {
    cui_theme *t;
    if (!ui) return;
    style_bar(ui);
    if (!enabled) return;
    t = cui_theme_get(ui);
    t->colors[CUI_TOKEN_BACKGROUND] = CUI_RGB(0x0e0e0e);
    t->colors[CUI_TOKEN_SURFACE] = CUI_RGB(0x0e0e0e);
    t->colors[CUI_TOKEN_SURFACE_RAISED] = CUI_RGB(0x191919);
    t->colors[CUI_TOKEN_SURFACE_MUTED] = CUI_RGB(0x222222);
    t->colors[CUI_TOKEN_FOREGROUND] = CUI_RGB(0xe0e0e0);
    t->colors[CUI_TOKEN_TEXT_SECONDARY] = CUI_RGB(0xc0c0c0);
    t->colors[CUI_TOKEN_TEXT_MUTED] = CUI_RGB(0x999999);
    t->colors[CUI_TOKEN_INFO] = CUI_RGB(0xc0c0c0);
    t->colors[CUI_TOKEN_ACCENT] = CUI_RGB(0xc0c0c0);
    t->colors[CUI_TOKEN_ACCENT_STRONG] = CUI_RGB(0xe0e0e0);
    t->colors[CUI_TOKEN_ACCENT_SUBTLE] = CUI_RGBA(0xe0e0e024);
    t->colors[CUI_TOKEN_ACCENT_FOREGROUND] = CUI_RGB(0x0e0e0e);
    t->colors[CUI_TOKEN_HOVER] = CUI_RGBA(0xe0e0e010);
    t->colors[CUI_TOKEN_ACTIVE] = CUI_RGBA(0xe0e0e01b);
    t->colors[CUI_TOKEN_FOCUS_RING] = CUI_RGB(0xe0e0e0);
}

#include "zen_background.h"

/* Focus normally instead of grabbing the keyboard, so dwm's global key
 * bindings remain available. Never override focus after the user switched. */
static void focus_popup(Bar *b) {
    Window focus; int revert;
    XGetInputFocus(b->dpy, &focus, &revert);
    if (focus == b->popup) return;
    b->popup_previous_focus = focus; b->popup_previous_revert = revert;
    XSetInputFocus(b->dpy, b->popup, RevertToPointerRoot, CurrentTime);
}
static void restore_popup_focus(Bar *b) {
    Window focus; int revert;
    XGetInputFocus(b->dpy, &focus, &revert);
    if (focus == b->popup)
        XSetInputFocus(b->dpy, b->popup_previous_focus, b->popup_previous_revert, CurrentTime);
}
static void close_popup(Bar *b) {
    if (!b->popup) return;
    restore_popup_focus(b);
    b->music_seek_pending = 0;
    XDestroyWindow(b->dpy, b->popup); b->popup = None;
    if (b->popup_ui) {
        int i;
        for (i = 0; i < ISLAND_NOTICES; i++) {
            if (b->notice_images[i].texture) cui_image_destroy(b->popup_ui, b->notice_images[i].texture);
        }
        memset(b->notice_images, 0, sizeof b->notice_images);
        if (b->live_texture) cui_image_destroy(b->popup_ui, b->live_texture);
        b->live_texture = 0; b->live_texture_generation = 0;
        cui_destroy(b->popup_ui); b->popup_ui = NULL;
    }
    wipe(&popup_state, sizeof popup_state); popup_bar = NULL;
}
static int notification_popup_x(const Bar *b, int width);
static void open_popup(Bar *b, int page) {
    XSetWindowAttributes attr; cui_renderer_iface iface;
    Panel *p = &b->panels[b->current];
    int max_width = page == 4 ? 360 : page == 6 || page == 7 ? 400 : page == 8 ? 820 : page == 9 ? 560 : 490;
    int max_height = page == 4 ? 450 : page == 6 ? 480 : page == 7 ? 540 : page == 8 ? 700 : page == 9 ? 520 : 650;
    int width = p->width < max_width ? p->width : max_width;
    int height = p->height - HEIGHT - 12;
    if (height > max_height) height = max_height;
    if (height < 100 || width < 100) return;
    if (b->popup) { close_popup(b); }
    attr.override_redirect = True; attr.background_pixel = BlackPixel(b->dpy, b->screen);
    attr.event_mask = ExposureMask | ButtonPressMask | ButtonReleaseMask | PointerMotionMask |
                      LeaveWindowMask | KeyPressMask | KeyReleaseMask | FocusChangeMask;
    b->popup = XCreateWindow(b->dpy, b->root, p->x + (page == 6 ? notification_popup_x(b, width) : page == 9 ? 0 : p->width - width), p->y + HEIGHT + 6,
                            width, height, 0, DefaultDepth(b->dpy, b->screen), InputOutput,
                            DefaultVisual(b->dpy, b->screen), CWOverrideRedirect | CWBackPixel | CWEventMask, &attr);
    if (!b->popup) return;
    shape_window(b, b->popup, width, height, 14);
    iface = cui_sw_iface(b->renderer);
    b->popup_ui = cui_create(&(cui_ctx_desc){ .renderer = iface, .theme = CUI_THEME_DARK });
    if (!b->popup_ui) { XDestroyWindow(b->dpy, b->popup); b->popup = None; return; }
    zen_style(b->popup_ui, b->zen_mode); b->popup_frame_at = 0;
    ui_fonts_setup_override(b->popup_ui, getenv("CUI_BAR_FONT"));
    b->popup_width = width; b->popup_height = height; b->popup_monitor = p->id;
    b->card_mouse_down = b->card_seek_valid = 0;
    memset(&popup_state, 0, sizeof popup_state); popup_state.page = page == 5 || page == 7 ? 4 : page;
    popup_bar = b; b->popup_dirty = 1; b->calendar_month = b->calendar_selected = (cui_date){0}; b->popup_calendar = page == 4; b->popup_notifications = page == 6; b->popup_user = page == 7; b->popup_keymap = page == 8; b->popup_dock = page == 9;
    if (b->popup_keymap) keymap_read(b);
    if (b->popup_dock) { b->dock_page = b->dock_mouse_in_progress = 0; dock_read(b); }
    XMapRaised(b->dpy, b->popup); XSync(b->dpy, False);
    focus_popup(b);
    cui_input_focus(b->popup_ui, true);
}
static void calendar_page(cui_ctx *ui, Bar *b) {
    time_t now = time(NULL); struct tm tm; char clock[16], date[80];
    localtime_r(&now, &tm); strftime(clock, sizeof clock, "%H:%M", &tm);
    strftime(date, sizeof date, "%A, %d %B %Y", &tm);
    cui_dot_display(ui, clock, .pitch = 3, .color = CUI_COLOR_INFO);
    cui_text(ui, date, .font = CUI_FONT_MEDIUM, .size = 12, .color = CUI_COLOR_TEXT_SECONDARY);
    (void)cui_calendar(ui, "calendar-picker", &b->calendar_selected);
    if (b->weather.available)
        cui_textf(ui, "%.1f °C · %s%s", b->weather.temperature, weather_description(b->weather.code), b->weather.stale ? " · cached" : "");
    else if (b->weather.invalid) cui_secondary(ui, "Weather location is invalid.");
    else if (b->weather.configured) cui_secondary(ui, "Weather unavailable or loading.");
    cui_text(ui, "Calendar events are not connected.", .size = 10, .color = CUI_COLOR_TEXT_SECONDARY);
}
/* Dunst history can expose a file path, but not raw image-data. Cache each
 * decoded image for the lifetime of the popup rather than loading every frame. */
static cui_texture notice_image(cui_ctx *ui, Bar *b, int i, const char *path) {
    struct stat st;
    if (strcmp(b->notice_images[i].path, path)) {
        if (b->notice_images[i].texture) cui_image_destroy(ui, b->notice_images[i].texture);
        b->notice_images[i].texture = 0;
        copystr(b->notice_images[i].path, sizeof b->notice_images[i].path, path);
        if (path[0] == '/' && !stat(path, &st) && S_ISREG(st.st_mode) && st.st_size > 0 && st.st_size <= 2 * 1024 * 1024)
            b->notice_images[i].texture = cui_image_load(ui, path, NULL, NULL);
    }
    return b->notice_images[i].texture;
}
/* Only local file URIs are read. Remote artwork requires a separate fetcher. */
static int album_path(const char *url, char *path, size_t cap) {
    size_t n = 0; const char *p;
    if (strncmp(url, "file://", 7)) return 0;
    p = url + 7;
    if (!strncmp(p, "localhost/", 10)) p += 9;
    if (*p != '/') return 0;
    while (*p) {
        unsigned char c = (unsigned char)*p++;
        if (c == '%') {
            int a, b;
            if (!p[0] || !p[1] || (a = island_hex(p[0])) < 0 || (b = island_hex(p[1])) < 0) return 0;
            c = (unsigned char)(a * 16 + b); p += 2;
        }
        if (!c || n + 1 >= cap) return 0;
        path[n++] = (char)c;
    }
    path[n] = 0; return n > 0;
}
static void refresh_album_art(Bar *b) {
    char path[1024]; struct stat st;
    if (!strcmp(b->album_url, b->island.art_url)) return;
    if (b->album_texture) cui_image_destroy(b->ui, b->album_texture);
    b->album_texture = 0;
    copystr(b->album_url, sizeof b->album_url, b->island.art_url);
    b->album_serial++;
    if (album_path(b->album_url, path, sizeof path) && !stat(path, &st) && S_ISREG(st.st_mode) && st.st_size > 0 && st.st_size <= 2 * 1024 * 1024)
        b->album_texture = cui_image_load(b->ui, path, NULL, NULL);
    else if (!strncmp(b->album_url, "https://", 8) && b->album_fd >= 0) {
        ArtRequest request = {.serial = b->album_serial};
        copystr(request.url, sizeof request.url, b->album_url);
        if (send(b->album_fd, &request, sizeof request, MSG_DONTWAIT | MSG_NOSIGNAL) != sizeof request)
            fprintf(stderr, "cui-bar: unable to queue album artwork\n");
    }
}
static void music_time(double seconds, char *out, size_t cap) {
    int t = (int)seconds;
    if (t >= 3600) snprintf(out, cap, "%d:%02d:%02d", t / 3600, (t / 60) % 60, t % 60);
    else snprintf(out, cap, "%d:%02d", t / 60, t % 60);
}
static void music_progress(cui_ctx *ui, Bar *b) {
    const IslandFrame *f = &b->island; char left[24], right[24];
    if (b->music_seek_pending && (strcmp(b->seek_player, f->player) || strcmp(b->seek_track, f->track_id) ||
        strcmp(b->seek_title, f->title) || strcmp(b->seek_artist, f->artist))) b->music_seek_pending = 0;
    if (!b->music_seek_pending && !cui_mouse_down(ui, CUI_MOUSE_LEFT)) {
        b->music_seek = roundf((float)f->position);
        if (b->music_seek > f->duration) b->music_seek = (float)f->duration;
    }
    if (f->duration > 0 && f->position_available) {
        music_time(b->music_seek, left, sizeof left); music_time(f->duration, right, sizeof right);
        if (cui_slider(ui, "##track-position", &b->music_seek, 0, (float)f->duration,
                       .step = 1, .width = CUI_FILL, .disabled = !f->player[0] || b->island_fd < 0)) {
            if (!b->music_seek_pending) {
                copystr(b->seek_player, sizeof b->seek_player, f->player); copystr(b->seek_track, sizeof b->seek_track, f->track_id);
                copystr(b->seek_title, sizeof b->seek_title, f->title); copystr(b->seek_artist, sizeof b->seek_artist, f->artist);
            }
            b->music_seek_pending = 1;
        }
        cui_row(ui, .width = CUI_FILL) {
            cui_text(ui, left, .size = 10, .color = CUI_COLOR_TEXT_SECONDARY);
            cui_spacer(ui);
            cui_text(ui, right, .size = 10, .color = CUI_COLOR_TEXT_SECONDARY);
        }
        if (b->music_seek_pending && !cui_mouse_down(ui, CUI_MOUSE_LEFT)) {
            IslandRequest req = {.action = ISLAND_SEEK, .id = (int)b->music_seek};
            copystr(req.player, sizeof req.player, b->seek_player); copystr(req.track_id, sizeof req.track_id, b->seek_track);
            copystr(req.title, sizeof req.title, b->seek_title); copystr(req.artist, sizeof req.artist, b->seek_artist);
            island_send(b, &req);
            b->music_seek_pending = 0;
        }
    } else { b->music_seek_pending = 0; cui_secondary(ui, "Track position unavailable"); }
}
/* Keep the accessible slider below the card: CUI's card scrubber is
 * pointer-only. Bind a drag to the track present when it started so a track
 * change while dragging cannot seek the next track. */
static void music_card(cui_ctx *ui, Bar *b) {
    const IslandFrame *f = &b->island;
    bool down = cui_mouse_down(ui, CUI_MOUSE_LEFT);
    cui_rect scrub = cui_get_rect(ui, cui_make_id(ui, "now-playing") ^ 0x5C8Bu);
    cui_vec2 mouse = cui_mouse_pos(ui);
    if (down && !b->card_mouse_down) {
        b->card_seek_valid = b->island_fd >= 0 && f->position_available && f->duration > 0 && f->player[0] &&
            scrub.w > 0 && mouse.x >= scrub.x && mouse.x < scrub.x + scrub.w &&
            mouse.y >= scrub.y && mouse.y < scrub.y + scrub.h;
        if (b->card_seek_valid) {
            copystr(b->card_player, sizeof b->card_player, f->player);
            copystr(b->card_track, sizeof b->card_track, f->track_id);
            copystr(b->card_title, sizeof b->card_title, f->title);
            copystr(b->card_artist, sizeof b->card_artist, f->artist);
        }
    }
    cui_now_playing card = {.title = f->title, .artist = f->artist, .art = b->album_texture,
                            .position = f->position_available ? (float)f->position : 0,
                            .duration = f->position_available ? (float)f->duration : 0,
                            .playing = f->playing};
    int action = cui_now_playing(ui, "now-playing", &card, .width = CUI_FILL);
    if (action & CUI_PLAYER_PREV) island_action(b, ISLAND_PREVIOUS);
    if (action & CUI_PLAYER_TOGGLE) island_action(b, ISLAND_TOGGLE);
    if (action & CUI_PLAYER_NEXT) island_action(b, ISLAND_NEXT);
    if ((action & CUI_PLAYER_SEEK) && b->card_seek_valid && b->island_fd >= 0 &&
        f->position_available && f->duration > 0 && !strcmp(b->card_player, f->player) &&
        !strcmp(b->card_track, f->track_id) && !strcmp(b->card_title, f->title) && !strcmp(b->card_artist, f->artist)) {
        IslandRequest req = {.action = ISLAND_SEEK, .id = (int)card.position};
        copystr(req.player, sizeof req.player, b->card_player); copystr(req.track_id, sizeof req.track_id, b->card_track);
        copystr(req.title, sizeof req.title, b->card_title); copystr(req.artist, sizeof req.artist, b->card_artist);
        island_send(b, &req);
    }
    if (!down) b->card_seek_valid = 0;
    b->card_mouse_down = down;
}
static int live_matches(const Bar *b, const IslandNotice *n) {
    return b->live_seen && !strcmp(b->live_notice.app, n->app) && !strcmp(b->live_notice.title, n->title) && !strcmp(b->live_notice.body, n->body);
}
static cui_texture live_image(cui_ctx *ui, Bar *b) {
    if (b->live_texture_generation != b->live_generation) {
        if (b->live_texture) cui_image_destroy(ui, b->live_texture);
        b->live_texture = b->live_notice.has_image ? cui_image_create(ui, LIVE_IMAGE_SIDE, LIVE_IMAGE_SIDE, b->live_notice.rgba) : 0;
        b->live_texture_generation = b->live_generation;
    }
    return b->live_texture;
}
static void notifications_page(cui_ctx *ui, Bar *b) {
    int i;
    cui_scroll(ui, .id = "notifications", .width = CUI_FILL, .height = CUI_FILL, .pad = 14, .gap = 10) {
        cui_row(ui, .width = CUI_FILL, .align = CUI_ALIGN_CENTER, .gap = 8) {
            cui_column(ui, .width = CUI_GROW(1), .gap = 3) {
                cui_text(ui, "Notifications", .font = CUI_FONT_MEDIUM, .size = 18);
                cui_secondary(ui, "Recent history from Dunst");
            }
            if (cui_button(ui, "Clear all", .size = CUI_SIZE_SM, .variant = CUI_BUTTON_GHOST,
                           .disabled = b->island_fd < 0 || !b->island.notifications_available ||
                                       (!b->island.active_count && !b->island.history_count &&
                                        !(b->live_seen && b->live_until > island_now())))) {
                IslandRequest request = {.action = ISLAND_CLEAR_ALL};
                if (island_send(b, &request)) {
                    b->live_until = 0;
                    b->island_notice_until = 0;
                }
            }
            if (cui_button(ui, "Close", .size = CUI_SIZE_SM, .variant = CUI_BUTTON_GHOST)) b->popup_page = -1;
        }
        if (b->island.player_available) {
            music_card(ui, b);
            cui_card(ui, .width = CUI_FILL, .pad = 12, .gap = 8) {
                cui_secondary(ui, "Seek (keyboard accessible)");
                music_progress(ui, b);
                cui_row(ui, .width = CUI_FILL, .justify = CUI_JUSTIFY_CENTER, .gap = 8) {
                    if (cui_button(ui, b->island.shuffle ? "Shuffle on" : "Shuffle off", .size = CUI_SIZE_SM, .disabled = !b->island.player[0])) island_action(b, ISLAND_SHUFFLE);
                    { char loop[48]; snprintf(loop, sizeof loop, "Repeat: %s", b->island.loop[0] ? b->island.loop : "--");
                      if (cui_button(ui, loop, .size = CUI_SIZE_SM, .disabled = !b->island.player[0] || !b->island.loop[0])) island_action(b, ISLAND_LOOP); }
                }
            }
        }
        if (b->live_seen && b->live_until > island_now()) {
            int matched = 0;
            for (i = 0; i < b->island.notice_count; i++) if (live_matches(b, &b->island.notices[i])) matched = 1;
            if (!matched) cui_card(ui, .width = CUI_FILL, .pad = 14, .gap = 5) {
                cui_row(ui, .width = CUI_FILL, .align = CUI_ALIGN_CENTER, .gap = 8) {
                    cui_avatar(ui, b->live_notice.title, .size = 32, .image = live_image(ui, b));
                    cui_text(ui, b->live_notice.app[0] ? b->live_notice.app : "Notification", .size = 10, .color = CUI_COLOR_INFO);
                }
                cui_text(ui, b->live_notice.title, .font = CUI_FONT_MEDIUM, .size = 14);
                if (b->live_notice.body[0]) cui_text(ui, b->live_notice.body, .size = 12, .color = CUI_COLOR_TEXT_SECONDARY);
            }
        }
        if (!b->island.notifications_available) cui_card(ui, .width = CUI_FILL, .pad = 14) {
            cui_secondary(ui, "Dunst history unavailable. Install and run dunst with dunstctl.");
        }
        else if (!b->island.history_count) cui_card(ui, .width = CUI_FILL, .pad = 14) {
            cui_secondary(ui, "No notifications in history yet.");
        }
        else if (!b->island.notice_count) cui_card(ui, .width = CUI_FILL, .pad = 14) {
            cui_secondary(ui, "History details are unavailable; check dunstctl and busctl.");
        }
        for (i = 0; i < b->island.notice_count; i++) {
            const IslandNotice *n = &b->island.notices[i];
            cui_push_id_int(ui, n->id ? n->id : -(i + 1));
            cui_card(ui, .width = CUI_FILL, .pad = 14, .gap = 5) {
                cui_row(ui, .width = CUI_FILL, .align = CUI_ALIGN_CENTER, .gap = 8) {
                    cui_avatar(ui, n->title[0] ? n->title : n->app, .size = 32,
                               .image = live_matches(b, n) && b->live_notice.has_image ? live_image(ui, b) : notice_image(ui, b, i, n->icon_path));
                    cui_column(ui, .width = CUI_FILL) {
                        cui_text(ui, n->app[0] ? n->app : "Notification", .size = 10, .color = CUI_COLOR_INFO);
                    }
                    if (cui_button(ui, "Dismiss", .size = CUI_SIZE_SM, .variant = CUI_BUTTON_GHOST, .color = CUI_RGB(0xb86a6a), .disabled = !n->id || b->island_fd < 0))
                        island_request(b, ISLAND_DISMISS, n->id);
                }
                cui_text(ui, n->title[0] ? n->title : "Notification", .font = CUI_FONT_MEDIUM, .size = 14);
                if (n->body[0]) cui_text(ui, n->body, .size = 12, .color = CUI_COLOR_TEXT_SECONDARY);
            }
            cui_pop_id(ui);
        }
    }
}
enum { SESSION_NONE, SESSION_SETTINGS, SESSION_POWER, SESSION_LOCK, SESSION_SHORTCUTS, SESSION_WINDOWS, SESSION_CLOSE };
/* Return intent only; the enclosing popup executes actions after the frame. */
static int session_menu(cui_ctx *ui) {
    const char *user = getenv("USER"); int action = SESSION_NONE;
    if (!user || !*user) user = "Session";
    cui_scroll(ui, .id = "session", .width = CUI_FILL, .height = CUI_FILL, .pad = 16, .gap = 12) {
        cui_row(ui, .width = CUI_FILL, .align = CUI_ALIGN_CENTER, .gap = 10) {
            cui_avatar(ui, user, .size = 40);
            cui_column(ui, .width = CUI_GROW(1), .gap = 3) {
                cui_text(ui, user, .width = CUI_FILL, .font = CUI_FONT_MEDIUM, .size = 16, .nowrap = true);
                cui_secondary(ui, "Your desktop session");
            }
            if (cui_button(ui, "Close", .size = CUI_SIZE_SM, .variant = CUI_BUTTON_GHOST)) action = SESSION_CLOSE;
        }
        cui_separator(ui);
        if (cui_button(ui, "Desktop settings", .icon = CUI_ICON_SETTINGS, .width = CUI_FILL)) action = SESSION_SETTINGS;
        if (cui_button(ui, "Open windows", .icon = CUI_ICON_GRID_3X3, .width = CUI_FILL)) action = SESSION_WINDOWS;
        if (cui_button(ui, "Keyboard shortcuts", .icon = CUI_ICON_KEYBOARD, .width = CUI_FILL)) action = SESSION_SHORTCUTS;
        if (cui_button(ui, "Lock screen", .icon = CUI_ICON_LOCK, .width = CUI_FILL)) action = SESSION_LOCK;
        if (cui_button(ui, "Power menu", .icon = CUI_ICON_LOG_OUT, .width = CUI_FILL)) action = SESSION_POWER;
        cui_secondary(ui, "Shutdown and restart are handled by your mel power menu.");
    }
    return action;
}
static int draw_popup(Bar *b) {
    XImage *image; int session_action = SESSION_NONE, dock_close = 0; Window dock_target = None;
    cui_ctx *ui = b->popup_ui;
    if (!b->popup || !ui) return 1;
    image = XCreateImage(b->dpy, DefaultVisual(b->dpy, b->screen), DefaultDepth(b->dpy, b->screen),
                         ZPixmap, 0, NULL, b->popup_width, b->popup_height, 32, 0);
    if (!image) return 0;
    if (image->bits_per_pixel != 32 || image->byte_order != LSBFirst || image->red_mask != 0xff0000 ||
        image->green_mask != 0xff00 || image->blue_mask != 0xff) { XDestroyImage(image); return 0; }
    image->data = calloc((size_t)image->bytes_per_line, b->popup_height);
    if (!image->data) { XDestroyImage(image); return 0; }
    cui_set_viewport(ui, b->popup_width, b->popup_height, 1);
    cui_begin_frame(ui, frame_delta(&b->popup_frame_at));
    if (b->popup_calendar) {
        cui_scroll(ui, .id = "calendar", .width = CUI_FILL, .height = CUI_FILL, .pad = 10, .gap = 8) {
            calendar_page(ui, b);
            cui_row(ui, .width = CUI_FILL, .align = CUI_ALIGN_CENTER) {
                cui_column(ui, .width = CUI_FILL) { cui_secondary(ui, "Local time"); }
                if (cui_button(ui, "Close", .size = CUI_SIZE_SM, .variant = CUI_BUTTON_GHOST)) b->popup_page = -1;
            }
        }
    } else if (b->popup_notifications) {
        notifications_page(ui, b);
    } else if (b->popup_user) {
        session_action = session_menu(ui);
    } else if (b->popup_keymap) {
        if (keymap_page(ui, &b->keymap, b->popup_width)) b->popup_page = -1;
    } else if (b->popup_dock) {
        dock_target = dock_page(ui, b, &dock_close);
        if (dock_close) b->popup_page = -1;
    } else {
        popup_state.zen_active = b->zen_mode;
        popup_state.bar_context = true;
        if (dashboard_shell(ui, &popup_state, &b->snapshot, &b->desktop, b->worker_busy)) b->popup_page = -1;
    }
    cui_end_frame(ui);
    cui_sw_render(b->renderer, cui_get_draw_data(ui), image->data, b->popup_width, b->popup_height, image->bytes_per_line, CUI_SW_BGRA);
    XPutImage(b->dpy, b->popup, b->gc, image, 0, 0, 0, 0, b->popup_width, b->popup_height);
    XDestroyImage(image); XFlush(b->dpy);
    if (popup_state.wallpaper_requested) {
        int monitor = b->popup_monitor;
        close_popup(b); send_command(b, DWM_BAR_PALETTE_COMMAND, PALETTE_WALLPAPER, monitor); return 1;
    }
    if (dock_click_valid(b, dock_target)) {
        int monitor = b->popup_monitor;
        close_popup(b); send_command(b, DWM_DOCK_FOCUS_COMMAND, (long)dock_target, monitor); return 1;
    }
    if (session_action == SESSION_SHORTCUTS || session_action == SESSION_WINDOWS) {
        int i, index = 0;
        for (i = 0; i < b->panel_count; i++) if (b->panels[i].id == b->popup_monitor) { index = i; break; }
        use_panel(b, index); open_popup(b, session_action == SESSION_SHORTCUTS ? 8 : 9); use_panel(b, 0); return 1;
    }
    if (session_action == SESSION_SETTINGS) { b->popup_user = 0; popup_state.page = 4; b->popup_dirty = 1; }
    else if (session_action == SESSION_CLOSE) b->popup_page = -1;
    else if (session_action == SESSION_POWER) { b->popup_page = -1; launch_power_menu(); }
    else if (session_action == SESSION_LOCK) {
        static const char *const command[] = {"mel", NULL};
        b->popup_page = -1; lock_screen_start(b->dpy, command);
    }
    if (b->popup_page == -1) { b->popup_page = 0; close_popup(b); }
    return 1;
}
static cui_key popup_key(KeySym key) {
    if (key >= XK_a && key <= XK_z) return (cui_key)(CUI_KEY_A + key - XK_a);
    if (key >= XK_A && key <= XK_Z) return (cui_key)(CUI_KEY_A + key - XK_A);
    if (key >= XK_0 && key <= XK_9) return (cui_key)(CUI_KEY_0 + key - XK_0);
    switch (key) {
    case XK_Tab: return CUI_KEY_TAB; case XK_Return: case XK_KP_Enter: return CUI_KEY_ENTER;
    case XK_BackSpace: return CUI_KEY_BACKSPACE; case XK_Delete: return CUI_KEY_DELETE;
    case XK_space: return CUI_KEY_SPACE; case XK_Left: return CUI_KEY_LEFT; case XK_Right: return CUI_KEY_RIGHT;
    case XK_Up: return CUI_KEY_UP; case XK_Down: return CUI_KEY_DOWN;
    case XK_Home: return CUI_KEY_HOME; case XK_End: return CUI_KEY_END;
    case XK_Page_Up: return CUI_KEY_PAGE_UP; case XK_Page_Down: return CUI_KEY_PAGE_DOWN;
    default: return CUI_KEY_NONE;
    }
}
static void popup_event(Bar *b, XEvent *e) {
    cui_ctx *ui = b->popup_ui;
    if (!ui) return;
    if (e->type == FocusOut && e->xfocus.mode == NotifyNormal && e->xfocus.detail != NotifyInferior) {
        close_popup(b); return;
    }
    if (e->type == FocusIn) cui_input_focus(ui, true);
    else if (e->type == MotionNotify) cui_input_mouse_move(ui, e->xmotion.x, e->xmotion.y);
    else if (e->type == LeaveNotify) cui_input_mouse_leave(ui);
    else if (e->type == ButtonPress || e->type == ButtonRelease) {
        int down = e->type == ButtonPress; unsigned int button = e->xbutton.button;
        if (down) focus_popup(b);
        if (b->popup_dock && button == Button1 && down) {
            b->dock_mouse_in_progress = 1; b->dock_press_generation = b->dock_generation; b->dock_press_page = b->dock_page;
        }
        cui_input_mouse_move(ui, e->xbutton.x, e->xbutton.y);
        if (button == Button1) cui_input_mouse_button(ui, CUI_MOUSE_LEFT, down);
        else if (button == Button2) cui_input_mouse_button(ui, CUI_MOUSE_MIDDLE, down);
        else if (button == Button3) cui_input_mouse_button(ui, CUI_MOUSE_RIGHT, down);
        else if (down && button == Button4) cui_input_scroll(ui, 0, 1);
        else if (down && button == Button5) cui_input_scroll(ui, 0, -1);
    } else if (e->type == KeyPress || e->type == KeyRelease) {
        int down = e->type == KeyPress, mods = 0, n; char text[128]; KeySym sym;
        n = XLookupString(&e->xkey, text, sizeof text - 1, &sym, NULL);
        if (down && sym == XK_Escape) { close_popup(b); return; }
        if (e->xkey.state & ShiftMask) mods |= CUI_MOD_SHIFT;
        if (e->xkey.state & ControlMask) mods |= CUI_MOD_CTRL;
        if (e->xkey.state & Mod1Mask) mods |= CUI_MOD_ALT;
        if (e->xkey.state & Mod4Mask) mods |= CUI_MOD_SUPER;
        cui_input_key(ui, popup_key(sym), down, mods);
        if (down && n > 0 && !(mods & (CUI_MOD_CTRL | CUI_MOD_ALT | CUI_MOD_SUPER))) {
            text[n] = 0; cui_input_text(ui, text);
        }
        wipe(text, sizeof text);
    }
    if (b->popup && !draw_popup(b)) close_popup(b);
    if (e->type == ButtonRelease && e->xbutton.button == Button1) b->dock_mouse_in_progress = 0;
}

/* A left-hand workspace rail, optional telemetry, then a compact control dock.
 * The same geometry drives painting, hit testing and tray placement. */
typedef struct { int stats, weather, tags, audio, dashboard, network, network_width, bluetooth, tray, clock, language, lock, island, island_width; } Layout;
static Layout layout(const Bar *b) {
    Layout l; int right = b->width - PAD;
    l.lock = right - 28; right = l.lock - 4;
    l.clock = right - CLOCK_CELL_WIDTH; right = l.clock - 4;
    l.language = right - 34; right = l.language - 4;
    l.bluetooth = right - 54; right = l.bluetooth - 4;
    l.network_width = NET_WIDTH(b->width);
    l.network = right - l.network_width; right = l.network - 4;
    l.audio = right - 62; right = l.audio - 4;
    l.dashboard = right - 32; right = l.dashboard - 4;
    l.tray = right - (b->current == 0 ? b->tray_width : 0);
    l.tags = 10;
    {
        int left = l.tags + b->tag_count * 28 + 30, right_limit = l.tray - 6;
        l.stats = !b->zen_mode && b->bar_layout != 2 && right_limit - left >= 470;
        l.weather = l.stats && b->weather.configured && right_limit - left >= 545;
        if (l.stats) left = l.tags + b->tag_count * 28 + 22 + 296 + (l.weather ? 75 : 0);
        l.island_width = right_limit - left;
        { int max = b->bar_layout == 2 ? 240 : b->zen_mode ? 360 : 320;
          if (l.island_width > max) l.island_width = max; }
        if (l.island_width < 28) l.island_width = 0;
        l.island = b->bar_layout == 1 ? left : (b->width - l.island_width) / 2;
        if (l.island < left) l.island = left;
        if (l.island + l.island_width > right_limit) l.island = right_limit - l.island_width;
    }
    return l;
}
/* Align the notification panel with the island, clamped to this monitor.
 * If the island does not fit, the dashboard shortcut remains right-aligned. */
static int notification_popup_x(const Bar *b, int width) {
    Layout l = layout(b);
    int x = l.island_width ? l.island + l.island_width / 2 - width / 2 : b->width - width;
    if (x < 0) x = 0;
    if (x > b->width - width) x = b->width - width;
    return x;
}
static const char *network_label(const Bar *b) {
    int i;
    if (!b->network_available) return "--";
    if (b->snapshot.wifi_device[0]) {
        for (i = 0; i < b->snapshot.networks_count; i++)
            if (b->snapshot.networks[i].active && b->snapshot.networks[i].ssid[0]) return b->snapshot.networks[i].ssid;
        return "Connected";
    }
    return b->ethernet ? "Ethernet" : "Offline";
}
/* Small genuine CUI controls, sized to the existing bar and tray geometry. */
enum { BAR_NONE, BAR_DASHBOARD, BAR_AUDIO, BAR_NETWORK, BAR_BLUETOOTH, BAR_LANGUAGE,
       BAR_CLOCK, BAR_LOCK, BAR_ISLAND, BAR_PREVIOUS, BAR_TOGGLE, BAR_NEXT, BAR_TAG_BASE = 100 };
static void bar_space(cui_ctx *ui, float width) {
    if (width > 0) cui_box(ui, .width = CUI_PX(width), .height = CUI_PX(1)) { }
}
static void bar_metric(cui_ctx *ui, float width, const char *glyph, const char *value, cui_color color) {
    cui_row(ui, .width = CUI_PX(width), .height = CUI_PX(22), .align = CUI_ALIGN_CENTER, .gap = 4, .pad_x = 3, .clip = true) {
        cui_icon(ui, glyph, 12, CUI_COLOR_INFO);
        cui_text(ui, value, .font = CUI_FONT_MONO, .size = 11, .color = color, .nowrap = true);
    }
}
static int bar_status_button(cui_ctx *ui, const char *id, const char *glyph, const char *value, float width) {
    int pressed = 0;
    cui_box(ui, .dir = CUI_STACK, .width = CUI_PX(width), .height = CUI_PX(22),
            .align = CUI_ALIGN_CENTER, .justify = CUI_JUSTIFY_CENTER, .clip = true) {
        if (cui_button(ui, id, .variant = CUI_BUTTON_GHOST, .size = CUI_SIZE_SM, .width = CUI_PX(width))) pressed = 1;
        cui_row(ui, .width = CUI_PX(width), .height = CUI_PX(22), .align = CUI_ALIGN_CENTER,
                .pad_x = 5, .gap = 4, .clip = true) {
            cui_icon(ui, glyph, 13, CUI_COLOR_INFO);
            cui_text(ui, value, .width = CUI_FILL, .size = 11, .nowrap = true, .color = CUI_COLOR_TEXT_SECONDARY);
        }
    }
    return pressed;
}
/* Scroll by whole UTF-8 characters while the text is too wide. The CUI
 * button keeps a stable ID as its visible text moves. */
static const char *bar_scroll_text(cui_ctx *ui, const char *text, float width, double now, int animate) {
    size_t count = 0, step; const char *p;
    if (!animate || width <= 0 || cui_measure_text(ui, CUI_FONT_BODY, 11, text, -1).width <= width) return text;
    for (p = text; *p; p++) if (((unsigned char)*p & 0xc0) != 0x80) count++;
    if (!count) return text;
    step = (size_t)(now * 3.0) % (count + 10);
    if (step < 5 || step >= count + 5) return text;
    step -= 5;
    p = text;
    while (*p && step) { p++; if (((unsigned char)*p & 0xc0) != 0x80) step--; }
    return p;
}
static int bar_frame(cui_ctx *ui, Bar *b) {
    Layout l = layout(b); int action = BAR_NONE, x = 0, i; char text[512], label[560], fitted[512];
    cui_color fg = CUI_COLOR_TEXT_SECONDARY;
    cui_row(ui, .width = CUI_FILL, .height = CUI_FILL, .align = CUI_ALIGN_CENTER,
            .bg = CUI_COLOR_BACKGROUND, .clip = true) {
        if (l.tags + b->tag_count * 28 <= l.tray - 4) {
            bar_space(ui, l.tags); x = l.tags;
            for (i = 0; i < b->tag_count; i++) {
                unsigned long mask = 1ul << i;
                snprintf(label, sizeof label, "%d###workspace%d", i + 1, i + 1);
                if (cui_button(ui, label, .variant = CUI_BUTTON_GHOST, .size = CUI_SIZE_SM,
                               .width = CUI_PX(28), .selected = !!(b->active & mask),
                               .color = b->urgent & mask ? CUI_COLOR_DANGER : b->occupied & mask ? CUI_COLOR_FOREGROUND : CUI_COLOR_TEXT_MUTED))
                    action = BAR_TAG_BASE + i;
                x += 28;
            }
        }
        if (l.stats) {
            int sx = l.tags + b->tag_count * 28 + 22;
            bar_space(ui, sx - x); x = sx;
            if (b->cpu >= 0) snprintf(text, sizeof text, "%d%%", b->cpu); else strcpy(text, "--");
            bar_metric(ui, 75, CUI_ICON_CPU, text, fg);
            if (b->memory_total_kb) snprintf(text, sizeof text, "%.1fG", b->memory_used_kb / 1048576.0); else strcpy(text, "--");
            bar_metric(ui, 75, CUI_ICON_DATABASE, text, fg);
            if (b->temperature >= 0) snprintf(text, sizeof text, "%d C", b->temperature); else strcpy(text, "-- C");
            bar_metric(ui, 75, CUI_ICON_ACTIVITY, text, fg);
            if (b->battery >= 0) { snprintf(text, sizeof text, "%d%%", b->battery); bar_metric(ui, 70, CUI_ICON_BATTERY, text, b->battery <= 15 ? CUI_COLOR_DANGER : fg); }
            else bar_space(ui, 70);
            x += 295;
            if (l.weather) {
                if (b->weather.available) snprintf(text, sizeof text, "%.0f C%s", b->weather.temperature, b->weather.stale ? "*" : ""); else strcpy(text, "-- C");
                bar_metric(ui, 75, weather_icon(&b->weather), text, fg); x += 75;
            }
        }
        if (l.island_width) {
            int body = l.island_width - (l.island_width >= 100 ? 66 : 0);
            double now = island_now();
            bar_space(ui, l.island - x); x = l.island;
            if (!b->zen_mode && b->island_notice_until > now && b->island_live && b->live_seen)
                snprintf(text, sizeof text, "%s: %s", b->live_notice.app[0] ? b->live_notice.app : "Notification", b->live_notice.title);
            else if (!b->zen_mode && b->island_notice_until > now && b->island_live) strcpy(text, "New notification");
            else if (!b->zen_mode && b->island_notice_until > now && b->island.notice_count)
                snprintf(text, sizeof text, "%s: %s", b->island.notices[0].app[0] ? b->island.notices[0].app : "Notification", b->island.notices[0].title);
            else if (b->island.player_available) snprintf(text, sizeof text, "%s%s%s", b->island.artist,
                                                          b->island.artist[0] && b->island.title[0] ? "  ·  " : "", b->island.title);
            else strcpy(text, b->zen_mode || b->island.notifications_available ? "No music playing" : "No player / Dunst");
            cui_row(ui, .width = CUI_PX(l.island_width), .height = CUI_PX(24), .align = CUI_ALIGN_CENTER,
                    .bg = b->zen_mode ? CUI_COLOR_BACKGROUND : CUI_COLOR_SURFACE_RAISED, .radius = 8, .clip = true) {
                cui_box(ui, .dir = CUI_STACK, .width = CUI_PX(body), .height = CUI_PX(22),
                        .align = CUI_ALIGN_CENTER, .justify = CUI_JUSTIFY_CENTER, .clip = true) {
                    if (cui_button(ui, "###island-open", .variant = CUI_BUTTON_GHOST, .size = CUI_SIZE_SM,
                                   .width = CUI_PX(body))) action = BAR_ISLAND;
                    cui_row(ui, .width = CUI_PX(body), .height = CUI_PX(22), .align = CUI_ALIGN_CENTER,
                            .pad_x = 5, .gap = 5, .clip = true) {
                        if (body >= 75 && b->album_texture && b->island.player_available)
                            cui_avatar(ui, b->island.title, .size = 18, .image = b->album_texture, .square = true);
                        else cui_icon(ui, (!b->zen_mode && (b->island.active_count || b->island_notice_until > now)) ? CUI_ICON_BELL : CUI_ICON_MUSIC, 13, CUI_COLOR_INFO);
                        if (body >= 50) {
                            int count = b->island.active_count ? b->island.active_count : b->island.history_count;
                            if (!b->zen_mode && b->island.notifications_available && count > 0) {
                                snprintf(fitted, sizeof fitted, "%d · %.480s", count > 99 ? 99 : count, text);
                                cui_text(ui, bar_scroll_text(ui, fitted, body - 28, now, b->island.playing || b->island_notice_until > now),
                                         .width = CUI_FILL, .size = 11, .nowrap = true, .color = CUI_COLOR_TEXT_SECONDARY);
                            } else cui_text(ui, bar_scroll_text(ui, text, body - 28, now, b->island.playing || b->island_notice_until > now),
                                            .width = CUI_FILL, .size = 11, .nowrap = true, .color = CUI_COLOR_TEXT_SECONDARY);
                        }
                    }
                }
                if (l.island_width >= 100) {
                    cui_push_id(ui, "bar-player");
                    if (cui_icon_button(ui, CUI_ICON_SKIP_BACK, .size = CUI_SIZE_SM, .disabled = !b->island.player_available)) action = BAR_PREVIOUS;
                    if (cui_icon_button(ui, b->island.playing ? CUI_ICON_PAUSE : CUI_ICON_PLAY, .size = CUI_SIZE_SM, .disabled = !b->island.player_available)) action = BAR_TOGGLE;
                    if (cui_icon_button(ui, CUI_ICON_SKIP_FORWARD, .size = CUI_SIZE_SM, .disabled = !b->island.player_available)) action = BAR_NEXT;
                    cui_pop_id(ui);
                }
            }
            x += l.island_width;
        }
        if (l.dashboard >= x) {
            bar_space(ui, l.dashboard - x);
            cui_row(ui, .width = CUI_PX(32), .justify = CUI_JUSTIFY_CENTER, .align = CUI_ALIGN_CENTER) {
                if (cui_icon_button(ui, CUI_ICON_LAYOUT_DASHBOARD, .size = CUI_SIZE_SM, .color = CUI_COLOR_INFO)) action = BAR_DASHBOARD;
            }
            bar_space(ui, 4);
            if (b->snapshot.audio_available) { if (b->snapshot.muted) strcpy(text, "MUTE"); else snprintf(text, sizeof text, "%d%%", b->snapshot.volume); } else strcpy(text, "--");
            if (bar_status_button(ui, "###audio", b->snapshot.muted ? CUI_ICON_VOLUME_X : CUI_ICON_VOLUME_2, text, 62)) action = BAR_AUDIO;
            bar_space(ui, 4);
            if (bar_status_button(ui, "###network", b->snapshot.wifi_device[0] ? CUI_ICON_WIFI : CUI_ICON_GLOBE,
                                  network_label(b), l.network_width)) action = BAR_NETWORK;
            bar_space(ui, 4);
            if (!b->snapshot.bluetooth_available) strcpy(text, "--"); else if (!b->snapshot.bluetooth_enabled) strcpy(text, "OFF");
            else { int connected = 0; for (i = 0; i < b->snapshot.devices_count; i++) connected += b->snapshot.devices[i].connected;
                   if (connected) snprintf(text, sizeof text, "%d", connected); else strcpy(text, "ON"); }
            if (bar_status_button(ui, "###bluetooth", CUI_ICON_LINK, text, 54)) action = BAR_BLUETOOTH;
            bar_space(ui, 4);
            snprintf(label, sizeof label, "%s###language", b->language);
            cui_row(ui, .width = CUI_PX(34), .clip = true) {
                if (cui_button(ui, label, .variant = CUI_BUTTON_GHOST, .size = CUI_SIZE_SM, .width = CUI_PX(34))) action = BAR_LANGUAGE;
            }
            bar_space(ui, 4);
            cui_box(ui, .dir = CUI_STACK, .width = CUI_PX(CLOCK_CELL_WIDTH), .height = CUI_PX(22),
                    .align = CUI_ALIGN_CENTER, .justify = CUI_JUSTIFY_CENTER) {
                if (cui_button(ui, "###clock", .variant = CUI_BUTTON_GHOST, .size = CUI_SIZE_SM, .width = CUI_PX(CLOCK_CELL_WIDTH))) action = BAR_CLOCK;
                cui_dot_display(ui, b->clock, .pitch = 2, .width = CUI_PX(62), .color = CUI_COLOR_FOREGROUND);
            }
            bar_space(ui, 4);
            cui_row(ui, .width = CUI_PX(28), .justify = CUI_JUSTIFY_CENTER, .align = CUI_ALIGN_CENTER) {
                if (cui_icon_button(ui, CUI_ICON_LOCK, .size = CUI_SIZE_SM)) action = BAR_LOCK;
            }
        }
    }
    return action;
}
enum { TIP_NONE, TIP_CPU, TIP_MEMORY, TIP_TEMP, TIP_BATTERY, TIP_WEATHER, TIP_SOUND, TIP_NETWORK, TIP_BT, TIP_CLOCK, TIP_LANGUAGE, TIP_LOCK, TIP_DASHBOARD, TIP_ISLAND };
static int hover_kind(const Bar *b, int x) {
    Layout l = layout(b); int sx = l.tags + b->tag_count * 28 + 22;
    if (l.stats && x >= sx && x < sx + 75) return TIP_CPU;
    if (l.stats && x >= sx + 75 && x < sx + 150) return TIP_MEMORY;
    if (l.stats && x >= sx + 150 && x < sx + 225) return TIP_TEMP;
    if (l.stats && b->battery >= 0 && x >= sx + 225 && x < sx + 295) return TIP_BATTERY;
    if (l.weather && x >= sx + 295 && x < sx + 370) return TIP_WEATHER;
    if (l.island_width && x >= l.island && x < l.island + l.island_width) return TIP_ISLAND;
    if (x >= l.dashboard && x < l.dashboard + 32) return TIP_DASHBOARD;
    if (x >= l.audio && x < l.audio + 62) return TIP_SOUND;
    if (x >= l.network && x < l.network + l.network_width) return TIP_NETWORK;
    if (x >= l.bluetooth && x < l.bluetooth + 54) return TIP_BT;
    if (x >= l.clock && x < l.clock + CLOCK_CELL_WIDTH) return TIP_CLOCK;
    if (x >= l.language && x < l.language + 34) return TIP_LANGUAGE;
    if (x >= l.lock && x < l.lock + 28) return TIP_LOCK;
    return TIP_NONE;
}
static void close_tooltip(Bar *b) {
    if (b->tooltip) XDestroyWindow(b->dpy, b->tooltip);
    b->tooltip = None; b->tooltip_kind = TIP_NONE;
    if (b->tooltip_ui) cui_destroy(b->tooltip_ui);
    b->tooltip_ui = NULL;
}
/* Hover content shares one flat surface, with compact icon tiles and a
 * readable hierarchy. It is informational only; actions remain on the bar. */
static void hover_icon(cui_ctx *ui, const char *glyph) {
    cui_box(ui, .width = CUI_PX(36), .height = CUI_PX(36), .dir = CUI_STACK,
            .align = CUI_ALIGN_CENTER, .justify = CUI_JUSTIFY_CENTER,
            .radius = 11, .bg = CUI_COLOR_SURFACE_RAISED) {
        cui_text(ui, glyph, .font = CUI_FONT_ICONS, .size = 16, .color = CUI_COLOR_INFO);
    }
}
static void simple_tooltip(cui_ctx *ui, const Bar *b) {
    const char *title = "", *detail = "", *hint = "", *glyph = CUI_ICON_ACTIVITY;
    char line[256];
    switch (b->tooltip_kind) {
    case TIP_TEMP:
        title = "CPU temperature"; glyph = CUI_ICON_ACTIVITY;
        if (b->temperature >= 0) snprintf(line, sizeof line, "%d °C", b->temperature);
        else strcpy(line, "Sensor unavailable");
        detail = line; hint = "CPU temperature sensor"; break;
    case TIP_WEATHER:
        title = "Weather"; glyph = weather_icon(&b->weather);
        if (b->weather.available) snprintf(line, sizeof line, "%.1f °C  ·  %s", b->weather.temperature, weather_description(b->weather.code));
        else strcpy(line, "Weather unavailable");
        detail = line; hint = b->weather.stale ? "Last update failed · showing cached weather" : "Current weather · Open-Meteo"; break;
    case TIP_SOUND:
        title = "Sound"; glyph = b->snapshot.muted ? CUI_ICON_VOLUME_X : CUI_ICON_VOLUME_2;
        if (b->snapshot.audio_available) snprintf(line, sizeof line, "%d%%  ·  %s", b->snapshot.volume, b->snapshot.muted ? "Muted" : "Default output");
        else strcpy(line, "Audio service unavailable");
        detail = line; hint = "Click to open sound controls"; break;
    case TIP_NETWORK:
        title = "Network"; glyph = b->snapshot.wifi_device[0] ? CUI_ICON_WIFI : CUI_ICON_GLOBE;
        detail = b->network_available ? network_label(b) : "Network service unavailable";
        hint = "Click to manage connections"; break;
    case TIP_BT: {
        int i, count = 0;
        title = "Bluetooth"; glyph = CUI_ICON_LINK;
        for (i = 0; i < b->snapshot.devices_count; i++) if (b->snapshot.devices[i].connected) count++;
        if (!b->snapshot.bluetooth_available) strcpy(line, "Controller unavailable");
        else if (!b->snapshot.bluetooth_enabled) strcpy(line, "Off");
        else if (!b->snapshot.connected_known) strcpy(line, "On · device status unavailable");
        else snprintf(line, sizeof line, "On  ·  %d connected", count);
        detail = line; hint = "Click: devices  ·  right-click: power"; break;
    }
    case TIP_LANGUAGE:
        title = "Keyboard layout"; glyph = CUI_ICON_KEYBOARD; detail = b->language;
        hint = "Click: layout · right-click: shortcuts"; break;
    case TIP_DASHBOARD:
        title = "Control center"; glyph = CUI_ICON_LAYOUT_DASHBOARD; detail = "Your desktop controls";
        hint = "Click to open · right-click notifications"; break;
    case TIP_ISLAND:
        title = "Music & notifications"; glyph = CUI_ICON_MUSIC;
        if (b->island.player_available) detail = b->island.title[0] ? b->island.title : "Music playing";
        else detail = b->island.notifications_available ? "No player active" : "Player and Dunst unavailable";
        if (b->island.notifications_available) {
            snprintf(line, sizeof line, "%d active  ·  %d in history", b->island.active_count, b->island.history_count);
            hint = line;
        } else hint = "Click to open";
        break;
    case TIP_LOCK:
        title = "Session"; glyph = CUI_ICON_LOCK; detail = "Lock or manage your session";
        hint = "Click to lock  ·  right-click: session menu"; break;
    default: break;
    }
    cui_row(ui, .width = CUI_FILL, .align = CUI_ALIGN_CENTER, .gap = 11) {
        hover_icon(ui, glyph);
        cui_column(ui, .width = CUI_GROW(1), .gap = 3) {
            cui_text(ui, title, .font = CUI_FONT_MEDIUM, .size = 14, .nowrap = true, .color = CUI_COLOR_FOREGROUND);
            cui_text(ui, detail, .width = CUI_FILL, .size = 12, .nowrap = true, .color = CUI_COLOR_TEXT_SECONDARY);
        }
    }
    cui_text(ui, hint, .width = CUI_FILL, .size = 11, .nowrap = true, .color = CUI_COLOR_TEXT_MUTED);
}
/* Limit core rows to the available height as well as width. */
static int hover_cpu_cols(int width) {
    int cols = (width - 32) / 88;
    return cols < 1 ? 1 : cols;
}
static int hover_cpu_limit(const Bar *b) {
    int cols = hover_cpu_cols(b->tooltip_width), rows = (b->tooltip_height - 136) / 24;
    if (rows < 0) rows = 0;
    if (rows > 8) rows = 8;
    if (b->core_seen > rows * cols && rows > 0)
        rows = (b->tooltip_height - 156) / 24;
    if (rows < 0) rows = 0;
    return b->core_count < rows * cols ? b->core_count : rows * cols;
}
/* CUI radial gauges show sampled percentages, never invented levels. */
static void metrics_tooltip(cui_ctx *ui, const Bar *b) {
    int value = b->tooltip_kind == TIP_CPU ? b->cpu : b->tooltip_kind == TIP_MEMORY ? b->memory : b->battery;
    const char *title = b->tooltip_kind == TIP_CPU ? "CPU activity" : b->tooltip_kind == TIP_MEMORY ? "Memory" : "Battery";
    cui_row(ui, .width = CUI_FILL, .align = CUI_ALIGN_CENTER, .gap = 14) {
        if (value >= 0) cui_radial_gauge(ui, "usage", (float)value, 0, 100, .size = 82,
                                         .unit = "%", .no_needle = true, .ticks = -1);
        else hover_icon(ui, b->tooltip_kind == TIP_CPU ? CUI_ICON_CPU : CUI_ICON_DATABASE);
        cui_column(ui, .width = CUI_GROW(1), .gap = 4) {
            cui_text(ui, title, .font = CUI_FONT_MEDIUM, .size = 15, .color = CUI_COLOR_FOREGROUND);
            if (value < 0) cui_secondary(ui, "Data unavailable");
            else if (b->tooltip_kind == TIP_CPU) cui_textf(ui, "%d logical CPUs", b->core_seen);
            else if (b->tooltip_kind == TIP_MEMORY && b->memory_total_kb)
                cui_textf(ui, "%.2f / %.2f GiB", b->memory_used_kb / 1048576.0, b->memory_total_kb / 1048576.0);
            else if (b->tooltip_kind == TIP_BATTERY)
                cui_secondary(ui, b->battery_status[0] ? b->battery_status : "Charge status unavailable");
        }
    }
    if (b->tooltip_kind == TIP_CPU) {
        int cols = hover_cpu_cols(b->tooltip_width), limit = hover_cpu_limit(b), row, col;
        float cell = (float)(b->tooltip_width - 32 - (cols - 1) * 3) / cols;
        if (cell < 1) cell = 1;
        if (limit) cui_text(ui, "PER-CORE USAGE", .size = 10, .color = CUI_COLOR_TEXT_MUTED);
        for (row = 0; row * cols < limit; row++) cui_row(ui, .width = CUI_FILL, .gap = 3) {
            for (col = 0; col < cols && row * cols + col < limit; col++) {
                int i = row * cols + col; char text[32];
                if (b->core_load[i] >= 0) snprintf(text, sizeof text, "CPU%d  %d%%", b->core_id[i], b->core_load[i]);
                else snprintf(text, sizeof text, "CPU%d  --", b->core_id[i]);
                cui_text(ui, text, .width = CUI_PX(cell), .size = 11, .nowrap = true, .color = CUI_COLOR_TEXT_SECONDARY);
            }
        }
        if (b->core_seen > limit) cui_textf(ui, "%d of %d logical CPUs shown", limit, b->core_seen);
        if (!b->core_count) cui_secondary(ui, "Per-CPU data unavailable");
    } else if (b->tooltip_kind == TIP_MEMORY) {
        cui_text(ui, "Used excludes reclaimable cache", .width = CUI_FILL, .size = 11, .nowrap = true, .color = CUI_COLOR_TEXT_MUTED);
    }
}
static void clock_tooltip(cui_ctx *ui, Bar *b) {
    time_t now = time(NULL); struct tm tm; char clock[16], date[80];
    localtime_r(&now, &tm); strftime(clock, sizeof clock, "%H:%M", &tm);
    strftime(date, sizeof date, "%A, %d %B %Y", &tm);
    cui_dot_display(ui, clock, .pitch = 3, .color = CUI_COLOR_INFO);
    cui_text(ui, date, .font = CUI_FONT_MEDIUM, .size = 12, .color = CUI_COLOR_TEXT_SECONDARY);
    (void)cui_calendar(ui, "hover-calendar", NULL);
    cui_text(ui, "Click the clock to open the calendar", .size = 11, .color = CUI_COLOR_TEXT_MUTED);
    (void)b;
}
static void tooltip_content(cui_ctx *ui, Bar *b) {
    cui_column(ui, .width = CUI_FILL, .height = CUI_FILL, .pad = 16, .gap = 9, .bg = CUI_COLOR_BACKGROUND) {
        if (b->tooltip_kind == TIP_CPU || b->tooltip_kind == TIP_MEMORY || b->tooltip_kind == TIP_BATTERY)
            metrics_tooltip(ui, b);
        else if (b->tooltip_kind == TIP_CLOCK) clock_tooltip(ui, b);
        else simple_tooltip(ui, b);
    }
}
static int draw_tooltip(Bar *b) {
    XImage *image;
    if (!b->tooltip || !b->tooltip_ui) return 1;
    image = XCreateImage(b->dpy, DefaultVisual(b->dpy, b->screen), DefaultDepth(b->dpy, b->screen), ZPixmap, 0, NULL,
                         b->tooltip_width, b->tooltip_height, 32, 0);
    if (!image) return 0;
    if (image->bits_per_pixel != 32 || image->byte_order != LSBFirst || image->red_mask != 0xff0000 ||
        image->green_mask != 0xff00 || image->blue_mask != 0xff) { XDestroyImage(image); return 0; }
    image->data = calloc((size_t)image->bytes_per_line, b->tooltip_height);
    if (!image->data) { XDestroyImage(image); return 0; }
    cui_set_viewport(b->tooltip_ui, b->tooltip_width, b->tooltip_height, 1);
    cui_begin_frame(b->tooltip_ui, frame_delta(&b->tooltip_frame_at));
    tooltip_content(b->tooltip_ui, b);
    cui_end_frame(b->tooltip_ui);
    cui_sw_render(b->renderer, cui_get_draw_data(b->tooltip_ui), image->data, b->tooltip_width, b->tooltip_height, image->bytes_per_line, CUI_SW_BGRA);
    XPutImage(b->dpy, b->tooltip, b->gc, image, 0, 0, 0, 0, b->tooltip_width, b->tooltip_height);
    XDestroyImage(image); XFlush(b->dpy); return 1;
}
static void hover_panel(Bar *b, int index, int x) {
    Panel *p = &b->panels[index]; int kind, width, height, xpos; XSetWindowAttributes a; cui_renderer_iface iface;
    use_panel(b, index); kind = b->popup ? TIP_NONE : hover_kind(b, x);
    if (kind == b->tooltip_kind && index == b->tooltip_panel) { use_panel(b, 0); return; }
    close_tooltip(b);
    if (kind == TIP_NONE || p->width < 100) { use_panel(b, 0); return; }
    width = kind == TIP_CPU || kind == TIP_CLOCK ? 340 : kind == TIP_ISLAND ? 320 : 280;
    if (width > p->width) width = p->width;
    if (kind == TIP_CPU) {
        int cols = hover_cpu_cols(width), limit, rows;
        limit = cols * 8; if (limit > b->core_count) limit = b->core_count;
        rows = (limit + cols - 1) / cols;
        height = 136 + rows * 24 + (b->core_seen > limit ? 20 : 0);
    } else height = kind == TIP_CLOCK ? 410 : kind == TIP_MEMORY ? 145 : kind == TIP_BATTERY ? 120 : 104;
    if (height > p->height - HEIGHT - 12) height = p->height - HEIGHT - 12;
    if (height < 40) { use_panel(b, 0); return; }
    xpos = x - width / 2; if (xpos < 0) xpos = 0; if (xpos > p->width - width) xpos = p->width - width;
    a.override_redirect = True; a.background_pixel = BlackPixel(b->dpy, b->screen); a.event_mask = ExposureMask;
    b->tooltip = XCreateWindow(b->dpy, b->root, p->x + xpos, p->y + HEIGHT + 6, width, height, 0,
                                DefaultDepth(b->dpy, b->screen), InputOutput, DefaultVisual(b->dpy, b->screen), CWOverrideRedirect | CWBackPixel | CWEventMask, &a);
    if (!b->tooltip) { use_panel(b, 0); return; }
    shape_window(b, b->tooltip, width, height, 14);
    b->tooltip_kind = kind; b->tooltip_panel = index; b->tooltip_width = width; b->tooltip_height = height;
    iface = cui_sw_iface(b->renderer); b->tooltip_ui = cui_create(&(cui_ctx_desc){.renderer = iface, .theme = CUI_THEME_DARK});
    if (!b->tooltip_ui) { close_tooltip(b); use_panel(b, 0); return; }
    zen_style(b->tooltip_ui, b->zen_mode); b->tooltip_frame_at = 0;
    ui_fonts_setup_override(b->tooltip_ui, getenv("CUI_BAR_FONT"));
    if (kind == TIP_CLOCK) b->calendar_month = b->calendar_selected = (cui_date){0};
    XMapRaised(b->dpy, b->tooltip); if (!draw_tooltip(b)) close_tooltip(b);
    use_panel(b, 0);
}
static void bar_activate(Bar *b, int action);
static int draw(Bar *b) {
    cui_ctx *ui = b->panels[b->current].ui; int action;
    XImage *image = XCreateImage(b->dpy, DefaultVisual(b->dpy, b->screen), DefaultDepth(b->dpy, b->screen),
                                 ZPixmap, 0, NULL, b->width, HEIGHT, 32, 0);
    if (!image) return 0;
    if (!ui || image->bits_per_pixel != 32 || image->byte_order != LSBFirst || image->red_mask != 0xff0000 ||
        image->green_mask != 0xff00 || image->blue_mask != 0xff) { XDestroyImage(image); return 0; }
    image->data = calloc((size_t)image->bytes_per_line, HEIGHT);
    if (!image->data) { XDestroyImage(image); return 0; }
    cui_set_viewport(ui, (float)b->width, HEIGHT, 1.0f);
    cui_begin_frame(ui, 0.016f);
    action = bar_frame(ui, b);
    cui_end_frame(ui);
    cui_sw_render(b->renderer, cui_get_draw_data(ui), image->data, b->width, HEIGHT, image->bytes_per_line, CUI_SW_BGRA);
    XPutImage(b->dpy, b->win, b->gc, image, 0, 0, 0, 0, b->width, HEIGHT);
    XDestroyImage(image); XFlush(b->dpy);
    if (action) bar_activate(b, action);
    return 1;
}
static void clicked(Bar *b, XButtonEvent *e) {
    Layout l = layout(b); int x = e->x;
    if (l.tags >= 0 && l.tags + b->tag_count * 28 <= l.tray - 4 && x >= l.tags && x < l.tags + b->tag_count * 28 && e->button == Button3) {
        open_popup(b, 9);
    }
    else if (x >= l.dashboard && x < l.dashboard + 32) {
        if (e->button == Button3) open_popup(b, 6);
    }
    else if (x >= l.language && x < l.language + 34) {
        if (e->button == Button3) open_popup(b, 8);
    }
    else if (x >= l.audio && x < l.audio + 62) {
        if (e->button == Button3 && b->snapshot.audio_available) audio_action(b, ACT_AUDIO_MUTE, 0);
        else if ((e->button == Button4 || e->button == Button5) && b->snapshot.audio_available) {
            int value = b->snapshot.volume + (e->button == Button4 ? 2 : -2);
            if (value < 0) value = 0;
            if (value > 100) value = 100;
            audio_action(b, ACT_AUDIO_VOLUME, value);
        }
    } else if (x >= l.network && x < l.network + l.network_width) {
        if (e->button == Button3 && b->snapshot.wifi_available)
            audio_action(b, b->snapshot.wifi_enabled ? ACT_WIFI_OFF : ACT_WIFI_ON, 0);
    } else if (x >= l.bluetooth && x < l.bluetooth + 54) {
        if (e->button == Button3 && b->snapshot.bluetooth_available)
            audio_action(b, b->snapshot.bluetooth_enabled ? ACT_BT_OFF : ACT_BT_ON, 0);
    }
    else if (x >= l.lock && x < l.lock + 28 && e->button == Button3) open_popup(b, 7);
}

static void bar_activate(Bar *b, int action) {
    if (action >= BAR_TAG_BASE && action < BAR_TAG_BASE + b->tag_count)
        send_command(b, 1, 1l << (action - BAR_TAG_BASE), b->panels[b->current].id);
    else switch (action) {
    case BAR_DASHBOARD: open_popup(b, 5); break;
    case BAR_AUDIO: open_popup(b, 2); break;
    case BAR_NETWORK: open_popup(b, 0); break;
    case BAR_BLUETOOTH: open_popup(b, 1); break;
    case BAR_LANGUAGE: next_keyboard_layout(b); break;
    case BAR_CLOCK: open_popup(b, 4); break;
    case BAR_LOCK: { static const char *const command[] = {"mel", NULL}; lock_screen_start(b->dpy, command); break; }
    case BAR_ISLAND: open_popup(b, 6); break;
    case BAR_PREVIOUS: island_action(b, ISLAND_PREVIOUS); break;
    case BAR_TOGGLE: island_action(b, ISLAND_TOGGLE); break;
    case BAR_NEXT: island_action(b, ISLAND_NEXT); break;
    default: break;
    }
}

int main(void) {
    Bar b = {0}; XSetWindowAttributes attr; WorkerFrame incoming; size_t received = 0;
    time_t next_stats = 0; int dirty = 1, i, result = 0;
    cui_renderer_iface iface;
    b.worker_fd = b.island_fd = b.live_fd = b.album_fd = b.weather_fd = -1; b.cpu = b.memory = b.temperature = b.battery = -1;
    b.tag_count = 9; strcpy(b.clock, "--:--"); strcpy(b.language, "--");
    signal(SIGINT, terminate); signal(SIGTERM, terminate); signal(SIGCHLD, SIG_DFL); signal(SIGPIPE, SIG_IGN);
    b.dpy = XOpenDisplay(NULL);
    if (!b.dpy) { fprintf(stderr, "cui-bar: cannot open X display\n"); return 1; }
    fcntl(ConnectionNumber(b.dpy), F_SETFD, FD_CLOEXEC);
    XSetErrorHandler(xerror);
    b.screen = DefaultScreen(b.dpy); b.root = RootWindow(b.dpy, b.screen);
    /* Do not show a root-sized fallback: the root can span several monitors. */
    b.width = 1;
    b.state_atom = XInternAtom(b.dpy, "_DWM_BAR_STATE", False);
    b.command_atom = XInternAtom(b.dpy, "_DWM_BAR_COMMAND", False);
    b.wm_atom = XInternAtom(b.dpy, "_NET_SUPPORTING_WM_CHECK", False);
    b.appearance_atom = XInternAtom(b.dpy, DWM_APPEARANCE_ATOM, False);
    b.control_atom = XInternAtom(b.dpy, "_DWM_OPEN_CONTROL_CENTER", False);
    { Appearance a; appearance_load(&a); b.bar_layout = a.bar_layout; }
    b.dock_atom = XInternAtom(b.dpy, DWM_DOCK_PROPERTY, False);
    b.dock_title_atom = XInternAtom(b.dpy, "_NET_WM_NAME", False);
    b.dock_utf8_atom = XInternAtom(b.dpy, "UTF8_STRING", False);
    b.xkb_rules = XInternAtom(b.dpy, "_XKB_RULES_NAMES", False);
    attr.override_redirect = True; attr.background_pixel = BlackPixel(b.dpy, b.screen);
    attr.event_mask = ExposureMask | ButtonPressMask | ButtonReleaseMask | PointerMotionMask | EnterWindowMask | LeaveWindowMask | SubstructureNotifyMask | SubstructureRedirectMask;
    b.win = XCreateWindow(b.dpy, b.root, 0, 0, b.width, HEIGHT, 0, DefaultDepth(b.dpy, b.screen),
                          InputOutput, DefaultVisual(b.dpy, b.screen), CWOverrideRedirect | CWBackPixel | CWEventMask, &attr);
    b.panels[0].win = b.win; b.panels[0].id = 0; b.panels[0].width = b.width;
    b.panels[0].height = DisplayHeight(b.dpy, b.screen); b.panel_count = 1;
    b.gc = XCreateGC(b.dpy, b.win, 0, NULL);
    b.renderer = cui_sw_create();
    if (!b.renderer) { fprintf(stderr, "cui-bar: renderer initialization failed\n"); result = 1; goto cleanup; }
    cui_sw_set_threads(b.renderer, 1);
    iface = cui_sw_iface(b.renderer);
    b.ui = cui_create(&(cui_ctx_desc){ .renderer = iface, .theme = CUI_THEME_DARK });
    if (!b.ui) { fprintf(stderr, "cui-bar: CUI initialization failed\n"); result = 1; goto cleanup; }
    b.panels[0].ui = b.ui;
    style_bar(b.ui); cui_theme_get(b.ui)->control_sm = 22; cui_theme_get(b.ui)->text_sm = 11;
    cui_theme_get(b.ui)->radius_control = 6;
    /* Resolve and cache both fontconfig faces before auto-reaping children;
     * the command runner must be able to wait for fc-match. */
    ui_fonts_setup_override(b.ui, getenv("CUI_BAR_FONT"));
    signal(SIGCHLD, SIG_IGN);
    if (!acquire_tray(&b)) { result = 1; goto cleanup; }
    XSelectInput(b.dpy, b.root, PropertyChangeMask | StructureNotifyMask);
    read_workspace(&b);
    if (b.panels[0].width <= 1)
        fprintf(stderr, "cui-bar: waiting for dwm monitor IPC; rebuild and restart dwm if it does not appear\n");
    if (!start_worker(&b)) fprintf(stderr, "cui-bar: could not start service worker\n");
    if (!start_island(&b)) fprintf(stderr, "cui-bar: could not start island worker\n");
    if (!start_live(&b)) fprintf(stderr, "cui-bar: could not start live notification monitor\n");
    if (!start_album(&b)) fprintf(stderr, "cui-bar: could not start album artwork worker\n");
    if (!start_weather(&b)) fprintf(stderr, "cui-bar: could not start weather worker\n");
    while (running) {
        fd_set fds; int xfd = ConnectionNumber(b.dpy), maxfd = xfd, ready;
        struct timeval timeout; time_t now = time(NULL);
        if (now >= next_stats) {
            read_stats(&b); next_stats = now + 1; dirty = 1;
            for (i = 0; i < b.panel_count; i++) if (b.panels[i].zen_bg && (strcmp(b.panels[i].bg_clock, b.clock) || strcmp(b.panels[i].bg_date, b.date)))
                zen_background_draw(&b, &b.panels[i]);
        }
        if (dirty) {
            for (i = 0; i < b.panel_count; i++) {
                use_panel(&b, i);
                if (b.panels[i].mapped && !draw(&b)) { fprintf(stderr, "cui-bar: unsupported X11 visual or allocation failure\n"); result = 1; running = 0; break; }
            }
            use_panel(&b, 0);
            if (!running) break;
            dirty = 0;
            if (b.popup) b.popup_dirty = 1;
            if (b.tooltip && !draw_tooltip(&b)) close_tooltip(&b);
        }
        if (b.popup && b.popup_dirty) { if (!draw_popup(&b)) close_popup(&b); b.popup_dirty = 0; }
        FD_ZERO(&fds); FD_SET(xfd, &fds);
        if (b.worker_fd >= 0) { FD_SET(b.worker_fd, &fds); if (b.worker_fd > maxfd) maxfd = b.worker_fd; }
        if (b.island_fd >= 0) { FD_SET(b.island_fd, &fds); if (b.island_fd > maxfd) maxfd = b.island_fd; }
        if (b.live_fd >= 0) { FD_SET(b.live_fd, &fds); if (b.live_fd > maxfd) maxfd = b.live_fd; }
        if (b.album_fd >= 0) { FD_SET(b.album_fd, &fds); if (b.album_fd > maxfd) maxfd = b.album_fd; }
        if (b.weather_fd >= 0) { FD_SET(b.weather_fd, &fds); if (b.weather_fd > maxfd) maxfd = b.weather_fd; }
        timeout.tv_sec = next_stats > now ? next_stats - now : 0; timeout.tv_usec = 0;
        if ((b.island.playing || (!b.zen_mode && b.island_notice_until > island_now())) && timeout.tv_sec > 0) { timeout.tv_sec = 0; timeout.tv_usec = 33333; }
        else if (b.popup && b.worker_busy && (popup_state.wifi_scanning || popup_state.bluetooth_scanning) && timeout.tv_sec > 0) {
            timeout.tv_sec = 0; timeout.tv_usec = 50000;
        } else if (b.popup && timeout.tv_sec > 0) { timeout.tv_sec = 0; timeout.tv_usec = 250000; }
        for (i = 0; i < b.panel_count; i++) if (b.panels[i].mapped) timeout_for_cui(&timeout, b.panels[i].ui);
        if (b.popup) timeout_for_cui(&timeout, b.popup_ui);
        if (b.tooltip) timeout_for_cui(&timeout, b.tooltip_ui);
        ready = XPending(b.dpy) ? 0 : select(maxfd + 1, &fds, NULL, NULL, &timeout);
        if (ready == 0) for (i = 0; i < b.panel_count; i++)
            if (b.panels[i].mapped && b.panels[i].ui && cui_needs_redraw(b.panels[i].ui)) dirty = 1;
        if (ready == 0 && b.popup) b.popup_dirty = 1;
        if (ready == 0 && b.tooltip && (cui_needs_redraw(b.tooltip_ui) || cui_next_wakeup(b.tooltip_ui) >= 0))
            if (!draw_tooltip(&b)) close_tooltip(&b);
        if (ready == 0 && (b.island.playing || (!b.zen_mode && b.island_notice_until > island_now()))) dirty = 1;
        if (ready < 0 && errno != EINTR) { fprintf(stderr, "cui-bar: select: %s\n", strerror(errno)); result = 1; break; }
        if (ready > 0 && b.weather_fd >= 0 && FD_ISSET(b.weather_fd, &fds)) {
            Weather weather; ssize_t n = recv(b.weather_fd, &weather, sizeof weather, 0);
            if (n == sizeof weather) { b.weather = weather; dirty = 1; if (b.popup) b.popup_dirty = 1; }
            else if (n == 0 || (n < 0 && errno != EAGAIN && errno != EINTR)) {
                close(b.weather_fd); b.weather_fd = -1; if (b.weather.available) b.weather.stale = 1; dirty = 1;
            }
        }
        if (ready > 0 && b.album_fd >= 0 && FD_ISSET(b.album_fd, &fds)) {
            ArtReply reply; ssize_t n = recv(b.album_fd, &reply, sizeof reply, 0);
            if (n == sizeof reply) {
                reply.path[sizeof reply.path - 1] = 0;
                if (reply.ok && reply.serial == b.album_serial) {
                    if (b.album_texture) cui_image_destroy(b.ui, b.album_texture);
                    b.album_texture = cui_image_load(b.ui, reply.path, NULL, NULL); dirty = 1;
                }
                if (reply.path[0]) unlink(reply.path);
            } else if (n == 0 || (n < 0 && errno != EAGAIN && errno != EINTR)) {
                close(b.album_fd); b.album_fd = -1;
            }
        }
        if (ready > 0 && b.live_fd >= 0 && FD_ISSET(b.live_fd, &fds)) {
            LiveNotice event; ssize_t n = recv(b.live_fd, &event, sizeof event, 0);
            if (n == sizeof event) {
                b.live_notice = event; b.live_seen = 1; b.live_generation++;
                b.live_started = island_now(); b.live_until = b.live_started + 30; b.live_active_seen = 0;
                b.island_notice_until = b.live_started + 3; b.island_live = 1;
                dirty = 1;
            } else if (n == 0 || (n < 0 && errno != EAGAIN && errno != EINTR)) {
                fprintf(stderr, "cui-bar: live notification monitor unavailable; using Dunst history\n");
                close(b.live_fd); b.live_fd = -1;
            }
        }
        if (ready > 0 && b.island_fd >= 0 && FD_ISSET(b.island_fd, &fds)) {
            IslandFrame next; ssize_t n = recv(b.island_fd, &next, sizeof next, 0);
            if (n == sizeof next) {
                if (b.live_seen && next.notifications_available) {
                    if (next.active_count > 0) b.live_active_seen = 1;
                    else if (b.live_active_seen || island_now() - b.live_started > 2) b.live_until = 0;
                }
                if (b.island_initialized && next.notifications_available && b.island.notifications_available) {
                    if (next.notice_count && !(b.live_seen && live_matches(&b, &next.notices[0])) && (next.history_count > b.island.history_count ||
                        (b.island.notice_count && (strcmp(next.notices[0].title, b.island.notices[0].title) || strcmp(next.notices[0].app, b.island.notices[0].app))))) {
                        b.island_notice_until = island_now() + 3; b.island_live = 0;
                    } else if (next.active_count > b.island.active_count && b.live_fd < 0) {
                        b.island_notice_until = island_now() + 3; b.island_live = 1;
                    }
                }
                b.island = next; refresh_album_art(&b); b.island_initialized = 1; dirty = 1;
            } else if (n == 0 || (n < 0 && errno != EAGAIN && errno != EINTR)) {
                close(b.island_fd); b.island_fd = -1; memset(&b.island, 0, sizeof b.island); dirty = 1;
            }
        }
        if (ready > 0 && b.worker_fd >= 0 && FD_ISSET(b.worker_fd, &fds)) {
            ssize_t n = read(b.worker_fd, (char *)&incoming + received, sizeof incoming - received);
            if (n > 0) {
                received += (size_t)n;
                if (received == sizeof incoming) {
                    b.snapshot = incoming.snapshot; b.desktop = incoming.desktop; b.ethernet = incoming.ethernet; b.network_available = incoming.network_available;
                    b.worker_completed = incoming.completed;
                    if (b.worker_completed >= b.worker_waiting) b.worker_busy = 0;
                    received = 0; dirty = 1;
                }
            } else if (n == 0 || (errno != EAGAIN && errno != EINTR)) {
                fprintf(stderr, "cui-bar: service worker stopped\n"); close(b.worker_fd); b.worker_fd = -1;
            }
        }
        while (XPending(b.dpy)) {
            XEvent e; int index;
            XNextEvent(b.dpy, &e);
            if (b.popup && e.xany.window == b.popup) { popup_event(&b, &e); continue; }
            if (e.type == Expose && e.xexpose.count == 0) {
                int bg_index;
                for (bg_index = 0; bg_index < b.panel_count; bg_index++)
                    if (b.panels[bg_index].zen_bg == e.xexpose.window) { zen_background_draw(&b, &b.panels[bg_index]); break; }
                if (bg_index < b.panel_count) continue;
            }
            if (e.type == Expose && e.xexpose.window == b.tooltip && e.xexpose.count == 0) { if (!draw_tooltip(&b)) close_tooltip(&b); }
            else if ((e.type == MotionNotify || e.type == EnterNotify || e.type == LeaveNotify ||
                      e.type == ButtonPress || e.type == ButtonRelease) && (index = panel_index(&b, e.xany.window)) >= 0) {
                cui_ctx *ui = b.panels[index].ui;
                use_panel(&b, index);
                if (e.type == MotionNotify) {
                    if (ui) cui_input_mouse_move(ui, e.xmotion.x, e.xmotion.y);
                    hover_panel(&b, index, e.xmotion.x);
                } else if (e.type == EnterNotify) {
                    if (ui) cui_input_mouse_move(ui, e.xcrossing.x, e.xcrossing.y);
                    hover_panel(&b, index, e.xcrossing.x);
                } else if (e.type == LeaveNotify) {
                    if (ui) cui_input_mouse_leave(ui);
                    close_tooltip(&b);
                } else {
                    int down = e.type == ButtonPress;
                    if (down) close_tooltip(&b);
                    if (ui) {
                        cui_input_mouse_move(ui, e.xbutton.x, e.xbutton.y);
                        if (e.xbutton.button == Button1) cui_input_mouse_button(ui, CUI_MOUSE_LEFT, down);
                    }
                    if (down && e.xbutton.button != Button1) clicked(&b, &e.xbutton);
                }
                /* CUI consumes press and release on separate frames, even when
                 * both X events arrive in the same batch. */
                if (b.panels[index].mapped && !draw(&b)) { result = 1; running = 0; }
                use_panel(&b, 0);
            }
            else if (e.type == Expose && panel_index(&b, e.xexpose.window) >= 0 && e.xexpose.count == 0) dirty = 1;
            else if (e.type == ClientMessage && e.xclient.message_type == b.control_atom && e.xclient.format == 32 &&
                     (index = panel_index(&b, e.xclient.window)) >= 0) {
                close_tooltip(&b); use_panel(&b, index); open_popup(&b, 5); use_panel(&b, 0);
            }
            else if (e.type == ClientMessage && e.xclient.window == b.win && e.xclient.message_type == b.opcode && e.xclient.data.l[1] == 0) {
                dock(&b, (Window)e.xclient.data.l[2]); dirty = 1;
            } else if (e.type == SelectionClear && e.xselectionclear.selection == b.selection) {
                fprintf(stderr, "cui-bar: system tray ownership lost\n"); running = 0;
            } else if (e.type == DestroyNotify && (index = icon_index(&b, e.xdestroywindow.window)) >= 0) {
                remove_icon(&b, index); dirty = 1;
            } else if (e.type == PropertyNotify && e.xproperty.window == b.root && e.xproperty.atom == b.state_atom) {
                close_tooltip(&b); read_workspace(&b); dirty = 1;
            } else if (e.type == PropertyNotify && e.xproperty.window == b.root && e.xproperty.atom == b.appearance_atom) {
                Appearance a; appearance_load(&a); b.bar_layout = a.bar_layout;
                close_tooltip(&b);
                for (i = 0; i < b.panel_count; i++) zen_style(b.panels[i].ui, b.zen_mode);
                if (b.popup_ui) { zen_style(b.popup_ui, b.zen_mode); b.popup_dirty = 1; }
                if (b.tooltip_ui) { zen_style(b.tooltip_ui, b.zen_mode); draw_tooltip(&b); }
                dirty = 1;
            } else if (e.type == PropertyNotify && e.xproperty.window == b.root && e.xproperty.atom == b.dock_atom) {
                if (b.popup && b.popup_dock) { dock_read(&b); b.popup_dirty = 1; }
            } else if (e.type == PropertyNotify && e.xproperty.window == b.root && e.xproperty.atom == b.wm_atom) {
                if (b.popup && b.popup_keymap) { keymap_read(&b); b.popup_dirty = 1; }
                if (b.popup && b.popup_dock) { dock_read(&b); b.popup_dirty = 1; }
                for (i = 0; i < b.panel_count; i++) {
                    send_command(&b, 2, (long)b.panels[i].win, b.panels[i].id);
                    if (b.panels[i].zen_bg) send_command(&b, DWM_ZEN_BACKGROUND_COMMAND, (long)b.panels[i].zen_bg, b.panels[i].id);
                }
            } else if (e.type == PropertyNotify && (index = icon_index(&b, e.xproperty.window)) >= 0 && e.xproperty.atom == b.xembed_info) {
                int mapped = icon_mapped(&b, b.icons[index].win);
                if (mapped != b.icons[index].mapped) { b.icons[index].mapped = mapped; position_icons(&b); dirty = 1; }
            } else if (e.type == MapRequest && (index = icon_index(&b, e.xmaprequest.window)) >= 0) {
                if (b.icons[index].mapped) XMapWindow(b.dpy, b.icons[index].win);
            } else if (e.type == ResizeRequest && icon_index(&b, e.xresizerequest.window) >= 0) position_icons(&b);
            else if (e.type == ConfigureRequest && icon_index(&b, e.xconfigurerequest.window) >= 0) position_icons(&b);
            else if (e.type == ConfigureNotify && e.xconfigure.window == b.root) { close_tooltip(&b); read_workspace(&b); dirty = 1; }
        }
    }
cleanup:
    close_tooltip(&b);
    close_popup(&b);
    if (b.worker_fd >= 0) close(b.worker_fd);
    if (b.island_fd >= 0) close(b.island_fd);
    if (b.live_fd >= 0) close(b.live_fd);
    if (b.album_fd >= 0) close(b.album_fd);
    if (b.weather_fd >= 0) close(b.weather_fd);
    if (b.selection && XGetSelectionOwner(b.dpy, b.selection) == b.win) XSetSelectionOwner(b.dpy, b.selection, None, CurrentTime);
    for (i = 0; i < b.count; i++) {
        XReparentWindow(b.dpy, b.icons[i].win, b.root, 0, 0);
        XRemoveFromSaveSet(b.dpy, b.icons[i].win);
    }
    if (b.ui && b.album_texture) cui_image_destroy(b.ui, b.album_texture);
    for (i = 0; i < b.panel_count; i++) {
        zen_background_destroy(&b, &b.panels[i]);
        if (b.panels[i].win) XDestroyWindow(b.dpy, b.panels[i].win);
        if (i && b.panels[i].ui) cui_destroy(b.panels[i].ui);
    }
    if (b.zen_clock_ui) cui_destroy(b.zen_clock_ui);
    if (b.ui) cui_destroy(b.ui);
    if (b.renderer) cui_sw_destroy(b.renderer);
    if (b.gc) XFreeGC(b.dpy, b.gc);
    XCloseDisplay(b.dpy);
    return result;
}
