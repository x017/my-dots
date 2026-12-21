/* Mock brightnessctl; no real backlight is read or written. */
#define main dashboard_app_main
#include "../dashboard/dashboard.c"
#undef main
#include <assert.h>
static void fixture(Snapshot *s, const char *value) {
    assert(!setenv("BRIGHTNESS_FIXTURE", value, 1)); brightness_read(s);
}
int main(void) {
    char dir[] = "/tmp/dwm-brightness-test-XXXXXX", path[256], logpath[256], output[512];
    FILE *f; Snapshot s = {0}; Request r = {0};
    assert(mkdtemp(dir)); snprintf(path, sizeof path, "%s/brightnessctl", dir);
    snprintf(logpath, sizeof logpath, "%s/log", dir);
    f = fopen(path, "w"); assert(f);
    assert(fputs("#!/bin/sh\ncase \"$*\" in *info) printf '%s\\n' \"$BRIGHTNESS_FIXTURE\";; *) printf '%s' \"$*\" > \"$BRIGHTNESS_LOG\"; [ \"$BRIGHTNESS_FAIL\" != 1 ];; esac\n", f) >= 0);
    fclose(f); assert(!chmod(path, 0700)); assert(!setenv("PATH", dir, 1)); assert(!setenv("BRIGHTNESS_LOG", logpath, 1));
    fixture(&s, "intel_backlight,backlight,488,50%,976");
    assert(s.brightness_available && s.brightness == 50 && !strcmp(s.brightness_device, "intel_backlight"));
    fixture(&s, "panel-1,backlight,0,0%,10"); assert(s.brightness_available && s.brightness == 0);
    fixture(&s, "kbd,leds,5,50%,10"); assert(!s.brightness_available);
    fixture(&s, "panel,backlight,11,100%,10"); assert(!s.brightness_available);
    fixture(&s, "panel,backlight,5,50%,0"); assert(!s.brightness_available);
    fixture(&s, "panel,backlight,5,foo%,10"); assert(!s.brightness_available);
    fixture(&s, "../bad,backlight,5,50%,10"); assert(!s.brightness_available);
    fixture(&s, "panel,backlight,5,50%,10,extra"); assert(!s.brightness_available);
    r.type = ACT_BRIGHTNESS; strcpy(r.arg, "intel_backlight"); r.value = 75;
    assert(!execute(&r)); f = fopen(logpath, "r"); assert(f); assert(fgets(output, sizeof output, f)); fclose(f);
    assert(!strcmp(output, "--class=backlight --device intel_backlight --min-value=1 set 75%"));
    unlink(logpath); r.value = 0; assert(execute(&r) && access(logpath, F_OK));
    r.value = 101; assert(execute(&r) && access(logpath, F_OK));
    r.value = 25; strcpy(r.arg, "--bad"); assert(execute(&r) && access(logpath, F_OK));
    strcpy(r.arg, "panel;bad"); assert(execute(&r) && access(logpath, F_OK));
    strcpy(r.arg, "panel"); assert(!setenv("BRIGHTNESS_FAIL", "1", 1));
    assert(execute(&r) && strstr(dashboard_action_error, "permissions"));
    unlink(logpath); unlink(path); rmdir(dir);
    puts("brightnessctl detection, validation and safe action passed"); return 0;
}
