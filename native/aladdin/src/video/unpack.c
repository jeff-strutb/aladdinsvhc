/*
 * unpack.c: unpacking packed graphics, each packed set, level part and
 * animation set into storage of its own (loaded_graphics.h). What a piece
 * unpacks to depends on the cartridge alone, so it is made once and kept;
 * the game's state is only which pieces are loaded (g.loaded_graphics).
 *
 * Packed data is groups: a flag byte and a fill byte, then a byte for each
 * set flag bit; the group's 8 bytes take, from bit 7 down, the next of
 * those bytes for a set bit and the fill byte for a clear one. A length
 * unpacks in whole groups, rounded up.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "data/data.h"
#include "system/state.h"
#include "video/loaded_graphics.h"
#include "video/video.h"

#define LEVEL_PARTS 16          /* the most parts of a level kept apart (the table's levels have 13 at most) */
#define KEPT_PLACE 0x5800u      /* where the tables name a level's kept parts */

typedef struct Piece {
    uint8_t *bytes;             /* NULL: not unpacked yet */
    uint32_t length;
} Piece;

static Piece sets[256], anim_sets[256];
static Piece level_tiles[LEVEL_GRAPHICS][LEVEL_PARTS], level_kept[LEVEL_GRAPHICS];

static void piece_make(Piece *p, uint32_t length)
{
    p->bytes = malloc(length ? length : 1);
    if (!p->bytes) {
        fprintf(stderr, "video: no memory for unpacked graphics\n");
        exit(1);
    }
    p->length = length;
}

static const Piece *piece_of(Piece *p, PackedGraphics packed)
{
    if (!p->bytes) {
        piece_make(p, 8u * packed.groups);
        (void)unpack_graphics(packed, p->bytes);
    }
    return p;
}

static const Piece *set_piece(uint8_t set)
{
    return piece_of(&sets[set], unpack_set(set).packed);
}

static const Piece *anim_piece(uint8_t set)
{
    AnimSetGraphics a = anim_set_graphics(set);

    if (!a.length)
        a.packed.groups = 0;
    return piece_of(&anim_sets[set], a.packed);
}

/* a level's part for the layers' tiles; NULL (reported) for one the storage has no place for */
static const Piece *tiles_piece(uint16_t level, unsigned part)
{
    if (level >= LEVEL_GRAPHICS || part >= LEVEL_PARTS) {
        fprintf(stderr, "video: level %u's graphics part %u is not in the table; left out\n", level, part);
        return NULL;
    }
    return piece_of(&level_tiles[level][part], level_vram_part(level, part).packed);
}

/* a level's kept parts, one after another */
static const Piece *kept_piece(uint16_t level)
{
    Piece *p;
    unsigned n;
    uint32_t length = 0;

    if (level >= LEVEL_GRAPHICS)
        return NULL;
    p = &level_kept[level];
    if (p->bytes)
        return p;
    n = level_kept_parts(level);
    for (unsigned i = 0; i < n; i++)
        length += 8u * level_kept_part(level, i).groups;
    piece_make(p, length);
    for (unsigned i = 0, at = 0; i < n; i++)
        at += unpack_graphics(level_kept_part(level, i), p->bytes + at);
    return p;
}

static const Piece *loaded_piece(const LoadedGraphics *l)
{
    switch (l->what) {
    case GRAPHICS_SET:          return set_piece((uint8_t)l->id);
    case GRAPHICS_ANIM_SET:     return anim_piece((uint8_t)l->id);
    case GRAPHICS_LEVEL_TILES:  return tiles_piece(l->id, l->part);
    default:                    return kept_piece(l->id);
    }
}

/* Names `length` bytes of a piece by the tables' places from `place` on, over what was named there before;
   0 (reported) when they pass GRAPHICS_PLACES */
static int load(GraphicsKind what, uint16_t id, unsigned part, uint32_t place, uint32_t length)
{
    LoadedGraphics kept[GRAPHICS_LOADED];
    unsigned n = 0;
    uint32_t end = place + length;

    if (end > GRAPHICS_PLACES) {
        fprintf(stderr, "video: %u bytes of graphics at %04X run past the tables' places; left out\n", (unsigned)length, (unsigned)place);
        return 0;
    }
    if (!length)
        return 1;
    for (unsigned i = 0; i <= g.loaded_graphics_count; i++) {
        LoadedGraphics piece[2];
        unsigned pieces = 0;

        if (i == g.loaded_graphics_count) {
            piece[pieces++] = (LoadedGraphics){ (uint16_t)place, (uint16_t)length, 0, id, (uint8_t)what, (uint8_t)part };
        } else {
            LoadedGraphics l = g.loaded_graphics[i];
            uint32_t l_end = (uint32_t)l.place + l.length;

            if (l_end <= place || l.place >= end) {
                piece[pieces++] = l;
            } else {
                if (l.place < place) {
                    piece[pieces] = l;
                    piece[pieces++].length = (uint16_t)(place - l.place);
                }
                if (l_end > end) {
                    piece[pieces] = l;
                    piece[pieces].place = (uint16_t)end;
                    piece[pieces].length = (uint16_t)(l_end - end);
                    piece[pieces++].skip = (uint16_t)(l.skip + (end - l.place));
                }
            }
        }
        for (unsigned k = 0; k < pieces; k++) {
            if (n == GRAPHICS_LOADED) {
                fprintf(stderr, "video: too many pieces of graphics loaded; one left out\n");
                break;
            }
            kept[n++] = piece[k];
        }
    }
    memcpy(g.loaded_graphics, kept, n * sizeof kept[0]);
    g.loaded_graphics_count = (uint8_t)n;
    return 1;
}

const uint8_t *video_set_graphics(uint8_t set, uint32_t offset, uint32_t bytes)
{
    const Piece *p = set_piece(set);

    if (offset + bytes <= p->length)
        return p->bytes + offset;
    fprintf(stderr, "video: %u bytes at %04X run past set %u's graphics; left out\n", (unsigned)bytes, (unsigned)offset, set);
    return NULL;
}

const uint8_t *video_graphics_at(uint32_t place, uint32_t bytes)
{
    static uint8_t joined[GRAPHICS_PLACES];    /* bytes of more than one piece, side by side */
    uint32_t end = place + bytes;

    if (end > GRAPHICS_PLACES) {
        fprintf(stderr, "video: %u bytes of graphics at %04X run past the tables' places; left out\n", (unsigned)bytes, (unsigned)place);
        return NULL;
    }
    for (unsigned i = 0; i < g.loaded_graphics_count; i++) {
        const LoadedGraphics *l = &g.loaded_graphics[i];

        if (place >= l->place && end <= (uint32_t)l->place + l->length) {
            const Piece *p = loaded_piece(l);

            return p ? p->bytes + l->skip + (place - l->place) : NULL;
        }
    }
    memset(joined, 0, bytes);
    for (unsigned i = 0; i < g.loaded_graphics_count; i++) {
        const LoadedGraphics *l = &g.loaded_graphics[i];
        uint32_t from = l->place > place ? l->place : place;
        uint32_t to = (uint32_t)l->place + l->length < end ? (uint32_t)l->place + l->length : end;
        const Piece *p;

        if (from < to && (p = loaded_piece(l)) != NULL)
            memcpy(joined + (from - place), p->bytes + l->skip + (from - l->place), to - from);
    }
    return joined;
}

const uint8_t *video_kind_graphics(uint8_t kind, uint32_t offset, uint32_t bytes)
{
    const Piece *p;

    if (!g.kind_gfx_set[kind])
        return video_graphics_at(offset, bytes);
    p = anim_piece(g.kind_gfx_set[kind]);
    return offset + bytes <= p->length ? p->bytes + offset : NULL;
}

/*
 * @routine 81:BAF1 UnpackSet
 * WHAT IT DOES: Loads packed set `set` (graphics), named by the tables at
 * the place its entry gives.
 * HOW: UnpackSetBegin (81:BB04), UnpackBegin (81:BB3D) and UnpackGroup
 * (81:BB49) are data/'s unpack_graphics and the set's entry.
 */
void UnpackSet(int set)
{
    UnpackSetEntry e = unpack_set((uint8_t)set);

    (void)load(GRAPHICS_SET, (uint8_t)set, 0, e.to, set_piece((uint8_t)set)->length);
}

/*
 * @routine 81:B92D LevelGraphicsLoad
 * WHAT IT DOES: Loads the level's graphics: each part for the layers'
 * tiles unpacked and its bytes copied to its place there (named by the
 * tables from place 0, each over the last); then the parts kept unpacked,
 * from place $5800, after which the actors' graphics go on
 * (g.unpack_next). With no parts for the tiles it does nothing more.
 * HOW: LevelGraphicsLoadEnd (81:B9F1), its shared way out, folded in.
 */
void LevelGraphicsLoad(void)
{
    unsigned n = level_vram_parts(g.level);
    const Piece *p;

    if (n == 0)
        return;
    for (unsigned i = 0; i < n; i++) {
        LevelVramPart part = level_vram_part(g.level, i);

        if ((p = tiles_piece(g.level, i)) == NULL)
            continue;
        (void)load(GRAPHICS_LEVEL_TILES, g.level, i, 0, p->length);
        video_places_put(&part.to, p->bytes);
    }
    g.unpack_next = KEPT_PLACE;
    if ((p = kept_piece(g.level)) != NULL && load(GRAPHICS_LEVEL_KEPT, g.level, 0, KEPT_PLACE, p->length))
        g.unpack_next = (uint16_t)(KEPT_PLACE + p->length);
}

/*
 * @routine 81:BA9E AnimSetGraphicsUnpack
 * WHAT IT DOES: Loads animation set `set`'s graphics for its kind
 * (g.kind_gfx_set), named by the tables where the last load stopped
 * (g.unpack_next); a set whose entry's word is 0 has none.
 */
void AnimSetGraphicsUnpack(uint8_t set)
{
    uint32_t length = anim_piece(set)->length;

    g.kind_gfx_set[set] = set;
    if (length && load(GRAPHICS_ANIM_SET, set, 0, g.unpack_next, length))
        g.unpack_next = (uint16_t)(g.unpack_next + length);
}

/*
 * @routine 81:BC16 UnpackTask
 * Dead: no task is created at it (the record: "Nothing found creates it");
 * the bytes $16 $BC $81 (its address, as a task's entry or a long pointer
 * names it) are nowhere in the cartridge.
 */
