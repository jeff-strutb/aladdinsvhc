/*
 * mode7_source.c: what Mode7ScreenSetup reads. The original reads the 256
 * tiles and the 32 x 32 map back from video memory (the layers' tiles 0-255
 * and the backdrop map's first screen); video/ takes them from the caller
 * (video.h), so the screens that put up a Mode 7 picture copy their
 * graphics through VramCopyKept, which keeps what lands in those places.
 */
#include <string.h>

#include "data/video_tables.h"
#include "game/game.h"
#include "video/loaded_graphics.h"
#include "video/video.h"
#include "system/runahead.h"

#define KEPT_TILES 256              /* the layers' tiles 0-255, 32 bytes each */
#define KEPT_CELLS 32               /* the backdrop map's first screen, 32 x 32 words */

static uint8_t kept_tiles[KEPT_TILES * 32];
RUNAHEAD_KEEP(kept_tiles)
static uint8_t kept_map[KEPT_CELLS * KEPT_CELLS * 2];
RUNAHEAD_KEEP(kept_map)

/* what of a copy's place `p` (its bytes from `from`) lies in the kept tiles or map, into them */
static void keep(const VideoPlace *p, const uint8_t *from)
{
    if (p->kind == PLACE_TILES && p->object == VIDEO_TILES_LOW && p->first < KEPT_TILES) {
        unsigned n = p->first + p->count <= KEPT_TILES ? p->count : KEPT_TILES - p->first;

        memcpy(&kept_tiles[32u * p->first], from, 32u * n);
    } else if (p->kind == PLACE_MAP && p->object == VIDEO_MAP_BACK && p->x < KEPT_CELLS && p->y < KEPT_CELLS) {
        for (unsigned r = 0; r < p->h && p->y + r < KEPT_CELLS; r++)
            memcpy(&kept_map[2u * ((p->y + r) * KEPT_CELLS + p->x)], from + 2u * r * p->w, 2u * p->w);
    }
}

/*
 * VramCopyKept: VramCopy (table 0) or VramCopy2 (table 1) of an entry that
 * also keeps what it puts in the layers' tiles 0-255 or the backdrop map's
 * first screen.
 */
void VramCopyKept(unsigned table, int entry)
{
    VramCopyEntry e = vram_copy_entry(table, (unsigned)entry);

    const uint8_t *from = video_graphics_at(e.from, e.bytes);

    if (from)
        for (unsigned i = 0; i < e.to.count; i++)
            keep(&e.to.at[i], from + e.to.at[i].skip);
    if (table == 0)
        VramCopy(entry);
    else
        VramCopy2(entry);
}

/* Mode7ScreenSetup (81:AF3B, video_mode7_screen_setup) from what was kept. */
void Mode7ScreenSetupKept(uint8_t row_flag)
{
    video_mode7_screen_setup(row_flag, kept_tiles, kept_map);
}
