/* Opt-in Open-Meteo current weather, fetched in a separate process. Never
 * infer a location or contact a provider unless coordinates are supplied. */
#ifndef CUI_BAR_WEATHER_H
#define CUI_BAR_WEATHER_H
typedef struct {
    int configured, invalid, available, stale, code, is_day;
    double temperature; time_t updated;
} Weather;
static int weather_coordinate(const char *text, double min, double max, double *out) {
    char *end; double n;
    if (!text || !*text || strlen(text) > 32 || isspace((unsigned char)*text)) return 0;
    errno = 0; n = strtod(text, &end);
    if (errno || *end || !isfinite(n) || n < min || n > max) return 0;
    *out = n; return 1;
}
static int weather_location(const char *lat, const char *lon, double *a, double *b) {
    if ((!lat || !*lat) && (!lon || !*lon)) return 0;
    return weather_coordinate(lat, -90, 90, a) && weather_coordinate(lon, -180, 180, b) ? 1 : -1;
}
/* Extract only current numeric fields, never from units or the hourly block. */
static int weather_parse(const char *json, Weather *out) {
    const char *p, *end; double temp = 0; int code = -1, day = -1, seen = 0;
    if (!json || strlen(json) > 16000 || !(p = strstr(json, "\"current\""))) return 0;
    p += 9; while (isspace((unsigned char)*p)) p++;
    if (*p++ != ':') return 0;
    while (isspace((unsigned char)*p)) p++;
    if (*p++ != '{') return 0;
    end = strchr(p, '}');
    if (!end) return 0;
    while (p < end) {
        const char *key; size_t len; char *after; double value;
        while (p < end && (isspace((unsigned char)*p) || *p == ',')) p++;
        if (p == end) break;
        if (*p++ != '"') return 0;
        key = p;
        while (p < end && *p != '"' && *p != '\\') p++;
        if (p == end || *p != '"') return 0;
        len = (size_t)(p - key); p++;
        while (p < end && isspace((unsigned char)*p)) p++;
        if (p == end || *p++ != ':') return 0;
        while (p < end && isspace((unsigned char)*p)) p++;
        if (p < end && *p == '"') {
            p++; while (p < end && *p != '"') { if (*p == '\\' && p+1 < end) p++; p++; }
            if (p == end) return 0;
            p++;
        } else {
            errno = 0; value = strtod(p, &after);
            if (p == after || errno || after > end || !isfinite(value)) return 0;
            p = after;
            if (len == 14 && !strncmp(key, "temperature_2m", len)) {
                if ((seen & 1) || value < -100 || value > 70) return 0;
                temp = value; seen |= 1;
            } else if (len == 12 && !strncmp(key, "weather_code", len)) {
                if ((seen & 2) || value < 0 || value > 99 || value != (int)value) return 0;
                code = (int)value; seen |= 2;
            } else if (len == 6 && !strncmp(key, "is_day", len)) {
                if ((seen & 4) || (value != 0 && value != 1)) return 0;
                day = (int)value; seen |= 4;
            }
        }
        while (p < end && isspace((unsigned char)*p)) p++;
        if (p < end && *p != ',') return 0;
    }
    if (seen != 7) return 0;
    out->temperature = temp; out->code = code; out->is_day = day; return 1;
}
static const char *weather_description(int code) {
    if (code == 0) return "Clear";
    if (code <= 3) return "Cloudy";
    if (code == 45 || code == 48) return "Fog";
    if ((code >= 51 && code <= 67) || (code >= 80 && code <= 82)) return "Rain";
    if ((code >= 71 && code <= 77) || code == 85 || code == 86) return "Snow";
    if (code >= 95 && code <= 99) return "Thunderstorm";
    return "Weather";
}
static const char *weather_icon(const Weather *w) {
    return w->code == 0 && w->is_day ? CUI_ICON_SUN : CUI_ICON_CLOUD;
}
static void weather_worker(int fd, double lat, double lon) {
    Weather w = {.configured = 1}; char url[512], output[16001]; struct pollfd p = {.fd=fd,.events=POLLIN};
    char *args[] = {"curl", "--silent", "--show-error", "--fail", "--proto", "=https", "--max-redirs", "0",
                    "--connect-timeout", "3", "--max-time", "6", "--max-filesize", "16000", "--", url, NULL};
    signal(SIGCHLD, SIG_DFL); signal(SIGPIPE, SIG_IGN); setenv("LC_ALL", "C", 1);
    snprintf(url, sizeof url, "https://api.open-meteo.com/v1/forecast?latitude=%.4f&longitude=%.4f&current=temperature_2m,weather_code,is_day", lat, lon);
    for (;;) {
        Weather next = w;
        if (!run_command(args, NULL, output, sizeof output, 7000) && weather_parse(output, &next)) {
            next.available = 1; next.stale = 0; next.updated = time(NULL); w = next;
        } else if (w.available) w.stale = 1;
        if (send(fd, &w, sizeof w, MSG_NOSIGNAL) != sizeof w) break;
        int rc = poll(&p, 1, 900000);
        if (rc < 0 && errno == EINTR) continue;
        if (rc != 0) break;
    }
    close(fd); _exit(0);
}
#endif
