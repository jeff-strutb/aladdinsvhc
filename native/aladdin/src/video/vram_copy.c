/*
 * vram_copy.c: copying a block of the unpack buffer to the tile sets or
 * maps an entry of a table of copies names.
 */
#include <stdio.h>

#include "data/video_tables.h"
#include "system/state.h"
#include "video/video.h"

/* the entry's bytes in the unpack buffer; NULL (reported) when they run past it */
static const uint8_t *entry_bytes(const VramCopyEntry *e)
{
    if ((uint32_t)e->from + e->bytes <= sizeof g.unpacked)
        return &g.unpacked[e->from];
    fprintf(stderr, "video: a copy of %u bytes from %04X runs past the unpack buffer; left out\n", e->bytes, e->from);
    return NULL;
}

static void copy_entry(unsigned table, int entry)
{
    VramCopyEntry e = vram_copy_entry(table, (unsigned)entry);
    const uint8_t *from = entry_bytes(&e);

    if (from)
        video_places_put(&e.to, from);
}

/*
 * @routine 81:F5DC VramCopy
 * WHAT IT DOES: Copies the block of words entry `entry` of the copy table
 * names from the unpack buffer to its tile set or map.
 * HOW: The entry gives the source, the place and the count of words; the
 * original sends them through the video port, the address stepping a word
 * at a time.
 */
void VramCopy(int entry)
{
    copy_entry(0, entry);
}

/*
 * @routine 81:F60D VramCopy2
 * WHAT IT DOES: VramCopy for an entry of the second copy table.
 * HOW: The original adds $103 to the entry's offset: the table 37 entries
 * on.
 */
void VramCopy2(int entry)
{
    copy_entry(1, entry);
}

/*
 * CopyEntryAsTiles (native): an entry's bytes as `set`'s tiles from `first` on,
 * where a screen draws them from another set than the one the table names
 * (the console's two sets lay over the same memory): as many whole tiles
 * as its bytes make.
 */
void CopyEntryAsTiles(unsigned table, int entry, VideoTiles set, unsigned first)
{
    VramCopyEntry e = vram_copy_entry(table, (unsigned)entry);
    const uint8_t *from = entry_bytes(&e);

    if (from)
        video_tiles_put(set, first, from, e.bytes / (set == VIDEO_TILES_TEXT ? 16u : 32u));
}
