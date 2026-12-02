/* Bounded _NET_WM_ICON parser. Xlib expands format-32 CARDINALs to longs. */
#ifndef CUI_BAR_WINDOW_ICON_H
#define CUI_BAR_WINDOW_ICON_H
#define WINDOW_ICON_PROPERTY_LONGS 524288L
#define WINDOW_ICON_MAX_SIDE 512
static unsigned char *window_icon_rgba(const unsigned long *words, size_t count, int *out_w, int *out_h) {
    size_t pos = 0, best = 0, best_pixels = 0; unsigned best_score = UINT_MAX;
    unsigned bw = 0, bh = 0;
    while (pos < count) {
        unsigned long w, h; size_t pixels; unsigned side, score;
        if (count - pos < 2) return NULL;
        w = words[pos++]; h = words[pos++];
        if (!w || !h || w > SIZE_MAX / h) return NULL;
        pixels = (size_t)w * (size_t)h;
        if (pixels > count - pos) return NULL;
        if (w > WINDOW_ICON_MAX_SIDE || h > WINDOW_ICON_MAX_SIDE) { pos += pixels; continue; }
        side = (unsigned)(w > h ? w : h);
        /* Prefer the smallest icon at least 64px, then the largest smaller one. */
        score = side >= 64 ? side - 64 : 512 + 64 - side;
        if (score < best_score) { best_score = score; best = pos; best_pixels = pixels; bw = (unsigned)w; bh = (unsigned)h; }
        pos += pixels;
    }
    if (!best_pixels || best_pixels > SIZE_MAX / 4) return NULL;
    /* Keep the texture cache bounded even if a client supplies huge icons. */
    unsigned tw = bw, th = bh, x, y;
    if (bw > 128 || bh > 128) {
        unsigned side = bw > bh ? bw : bh;
        tw = (bw * 128 + side - 1) / side; th = (bh * 128 + side - 1) / side;
    }
    unsigned char *rgba = malloc((size_t)tw * th * 4);
    if (!rgba) return NULL;
    for (y = 0; y < th; y++) for (x = 0; x < tw; x++) {
        size_t i = (size_t)y * tw + x;
        unsigned long argb = words[best + (size_t)(y * bh / th) * bw + x * bw / tw];
        rgba[4*i] = (argb >> 16) & 255; rgba[4*i+1] = (argb >> 8) & 255;
        rgba[4*i+2] = argb & 255; rgba[4*i+3] = (argb >> 24) & 255;
    }
    *out_w = (int)tw; *out_h = (int)th; return rgba;
}
#endif
