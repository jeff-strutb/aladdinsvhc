/*
 * graphics.c: the shared graphics formats: the palette loads, packed graphics, the level graphics lists, the unpack
 * sets and the animation sets' graphics (data.h). Packed bytes are in the pool.
 */
#include <stdio.h>

#include "data/data.h"
#include "data/pool.h"
#include "data/store.h"

/* every set byte, with its first 256 colours (as many as a palette takes) or as many as it has */
#define PALETTE_SETS 256
#define PALETTE_COLOURS 256

typedef struct PaletteLoadSet {
    uint16_t count;
    uint8_t first;
    uint16_t colour[PALETTE_COLOURS];
} PaletteLoadSet;

static PaletteLoadSet palette_loads[PALETTE_SETS];

typedef struct LevelGraphics {
    uint32_t vram_count;
    LevelVramPart *vram;
    uint32_t kept_count;
    PackedGraphics *kept;
} LevelGraphics;

static LevelGraphics level_graphics[LEVEL_GRAPHICS];
static UnpackSetEntry unpack_sets[256];

#define VARIANTS 4
static AnimSetGraphics anim_graphics[256];
static uint8_t anim_variants[256][VARIANTS];

void graphics_store(Store *s)
{
    STORE(s, palette_loads);
    for (unsigned level = 0; level < LEVEL_GRAPHICS; level++) {
        LevelGraphics *l = &level_graphics[level];

        store_list(s, &l->vram, sizeof *l->vram, &l->vram_count);
        store_list(s, &l->kept, sizeof *l->kept, &l->kept_count);
    }
    STORE(s, unpack_sets);
    STORE(s, anim_graphics);
    STORE(s, anim_variants);
}

uint16_t palette_load_count(uint8_t set) { return palette_loads[set].count; }
uint8_t palette_load_first(uint8_t set) { return palette_loads[set].first; }

uint16_t palette_load_colour(uint8_t set, uint16_t i)
{
    return i < PALETTE_COLOURS ? palette_loads[set].colour[i] : 0;
}

uint32_t unpack_graphics(PackedGraphics p, uint8_t *out)
{
    uint32_t at = p.src.at, n = 0;
    uint16_t g;
    int i;

    for (g = 0; g < p.groups; g++) {
        uint8_t flags = pool8(at++), fill = pool8(at++);

        for (i = 0; i < 8; i++, flags = (uint8_t)(flags << 1))
            out[n++] = flags & 0x80 ? pool8(at++) : fill;
    }
    return n;
}

unsigned level_vram_parts(uint16_t level) { return level < LEVEL_GRAPHICS ? level_graphics[level].vram_count : 0; }

LevelVramPart level_vram_part(uint16_t level, unsigned i)
{
    if (level < LEVEL_GRAPHICS && i < level_graphics[level].vram_count)
        return level_graphics[level].vram[i];
    return (LevelVramPart){0};
}

unsigned level_kept_parts(uint16_t level) { return level < LEVEL_GRAPHICS ? level_graphics[level].kept_count : 0; }

PackedGraphics level_kept_part(uint16_t level, unsigned i)
{
    if (level < LEVEL_GRAPHICS && i < level_graphics[level].kept_count)
        return level_graphics[level].kept[i];
    return (PackedGraphics){0};
}

UnpackSetEntry unpack_set(uint8_t set) { return unpack_sets[set]; }

AnimSetGraphics anim_set_graphics(uint8_t set) { return anim_graphics[set]; }

static void kind_asked(uint8_t kind)
{
    static int said;

    if (kind < 32 && !said) {
        said = 1;
        fprintf(stderr, "data: actor graphics asked for kind %u: entries below 32 lie in code no trace reads\n", kind);
    }
}

PackedGraphics actor_graphics(uint8_t kind, uint8_t *extra_slots)
{
    kind_asked(kind);
    if (extra_slots)
        *extra_slots = (uint8_t)(anim_graphics[kind].length >> 14);
    return anim_graphics[kind].packed;
}

uint8_t actor_graphics_variant_byte(uint8_t kind, uint8_t variant)
{
    kind_asked(kind);
    return anim_variants[kind][variant % VARIANTS];
}
