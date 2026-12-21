#ifndef DWM_ZEN_PROTOCOL_H
#define DWM_ZEN_PROTOCOL_H
#define DWM_ZEN_COMMAND 7
#define DWM_ZEN_BACKGROUND_COMMAND 8
#define DWM_BAR_FLAG_FULLSCREEN 1u
#define DWM_BAR_FLAG_ZEN 2u
#define DWM_BAR_FLAG_ZEN_SUPPORTED 4u
#define DWM_BAR_FLAG_ZEN_BACKGROUND 8u
#define DWM_ZEN_TAGS 3u
#define DWM_ZEN_MASK 7u
/* Existing hidden workspaces retain their tags and are restored on exit. */
static inline unsigned int zen_view_mask(unsigned int mask) {
    mask &= DWM_ZEN_MASK;
    return mask ? mask : 1u;
}
typedef struct { unsigned int tagset[2], seltags; } ZenSaved;
static inline void zen_enter(ZenSaved *saved, unsigned int tags[2], unsigned int selected) {
    saved->tagset[0] = tags[0]; saved->tagset[1] = tags[1]; saved->seltags = selected;
    tags[0] = zen_view_mask(tags[0]); tags[1] = zen_view_mask(tags[1]);
}
static inline void zen_leave(const ZenSaved *saved, unsigned int tags[2], unsigned int *selected) {
    tags[0] = saved->tagset[0] ? saved->tagset[0] : 1;
    tags[1] = saved->tagset[1] ? saved->tagset[1] : 1;
    *selected = saved->seltags;
}
static inline int zen_tags_allowed(unsigned int mask) {
    return !(mask & ~DWM_ZEN_MASK);
}
#endif
