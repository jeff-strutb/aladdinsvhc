/*
 * uploads.c: the uploads the cartridge's tables describe, besides the copy
 * tables (vram_copy.c): the value sequences' lists, the text map's parts
 * and the uploads by number. Each table record's places are data/'s
 * (video_art.h).
 */
#include <stdio.h>

#include "data/data.h"
#include "data/video_tables.h"
#include "system/state.h"
#include "video/video.h"
#include "video/video_internal.h"

/* the text map as the original held it, low byte first */
static uint8_t text_bytes[2 * 32 * 32];

static const uint8_t *text_map_bytes(void)
{
    for (unsigned i = 0; i < 32 * 32; i++) {
        text_bytes[2 * i] = (uint8_t)g.text_map[i];
        text_bytes[2 * i + 1] = (uint8_t)(g.text_map[i] >> 8);
    }
    return text_bytes;
}

/* an upload's bytes; NULL (reported) when `bytes` from there run past its array */
static const uint8_t *source_bytes(UploadSource s, uint32_t bytes)
{
    switch (s.from) {
    case FROM_UNPACKED:
        if (s.at + bytes <= sizeof g.unpacked)
            return &g.unpacked[s.at];
        break;
    case FROM_TEXT_MAP:
        if (s.at + bytes <= sizeof text_bytes)
            return text_map_bytes() + s.at;
        break;
    default:
        return upload_cart_bytes(s);
    }
    fprintf(stderr, "video: an upload of %u bytes at %04X runs past its source; left out\n", bytes, s.at);
    return NULL;
}

/*
 * @routine 80:8899 VramListUpload
 * WHAT IT DOES: When value sequence `slot` has a new word, makes the list of
 * uploads it names (the level's animated tiles).
 * HOW: Its new-word byte cleared; each record of the list in turn, while a
 * record says another follows.
 */
static void list_upload(int slot)
{
    if (!g.vram_list_pending[slot])
        return;
    g.vram_list_pending[slot] = 0;
    for (unsigned i = 0;; i++) {
        VramListRecord r = vram_list_record(g.vram_list[slot], i);
        const uint8_t *from = source_bytes(r.source, r.bytes);

        if (from)
            video_places_put(&r.to, from);
        if (!r.more)
            break;
    }
}

/*
 * @routine 80:8883 VramListsUpload
 * WHAT IT DOES: At the frame's end, makes the lists of the ten value
 * sequences that have a new word, last first, unless they are held this
 * frame (an actor kind's graphics were placed: they wait a frame).
 * HOW: Held while g.uploads_held or the byte before the play field's layer
 * record ($1737) is nonzero. No instruction of the record names $1737 but
 * this read, so it has no field (any write to it would be an indexed one
 * not yet found; listed in the report).
 */
void VramListsUpload(void)
{
    if (g.uploads_held)
        return;
    for (int slot = 9; slot >= 0; slot--)
        list_upload(slot);
}

/*
 * @routine 80:84AA TextBufferPartUpload
 * WHAT IT DOES: Sends part `part` of the text map when it was asked for:
 * its rows to the same rows of the text layer's map.
 */
static void text_part_upload(unsigned part)
{
    TextPart p;

    if (!g.text_parts_pending[part])
        return;
    g.text_parts_pending[part] = 0;
    p = text_part(part);
    if (p.from + (uint32_t)p.bytes <= sizeof text_bytes)
        video_places_put(&p.to, text_map_bytes() + p.from);
}

/*
 * @routine 80:849E TextBufferPartsUpload
 * WHAT IT DOES: At the frame's end, sends whichever of the text map's three
 * parts were asked for, in order.
 */
void TextBufferPartsUpload(void)
{
    for (unsigned part = 0; part < 3; part++)
        text_part_upload(part);
}

/*
 * @routine 80:84E2 VramUploadByNumber
 * WHAT IT DOES: Makes the fixed upload `number` (1-11): from the unpack
 * buffer or the text map, whole map words or the low or high bytes alone
 * (level 7's backdrop picture's frames). The original's callers set the
 * number ($0834) and its NMI made the upload at the frame's end; here the
 * callers make it at once.
 */
void VideoUploadNumbered(uint8_t number)
{
    NumberedUpload u;
    const uint8_t *from;

    if (number == 0)
        return;                 /* none (the original's 0: no upload) */
    if (number > NUMBERED_UPLOADS) {
        fprintf(stderr, "video: upload number %u is not in the table\n", number);
        return;
    }
    u = numbered_upload(number);
    if ((from = source_bytes(u.source, u.bytes)) != NULL)
        video_places_put(&u.to, from);
}
