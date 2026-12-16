/*
 * graphics.c: the shared graphics formats: the palette loads, packed
 * graphics, the level graphics lists, the unpack sets (data.h).
 */
#include <stdio.h>
#include <stdlib.h>

#include "data/data.h"
#include "data/data_internal.h"

/* PaletteLoad's table at $84:C000: 98 entries of 6 bytes (where the colours
   are, from $84:C000; how many words; the byte offset in the palette), then
   the colours (the first entry's start at $84:C24C ends the table). The
   original's sums are kept to 16 bits in bank $84. Every set byte is decoded,
   with its first 256 colours (as many as a palette takes) or as many as it
   has; past them a colour is read as the original's. */
#define PALETTE_LOADS_BANK 0x84
#define PALETTE_LOADS_ADDR 0xC000
#define PALETTE_SETS 256
#define PALETTE_COLOURS 256

typedef struct PaletteLoadSet {
    uint16_t count;
    uint8_t first;
    unsigned colour_count;      /* the colours decoded */
    uint16_t *colour;
} PaletteLoadSet;

static PaletteLoadSet palette_loads[PALETTE_SETS];

static uint16_t palette_entry(uint8_t set, unsigned field)
{
    return cart16(cart_offset(PALETTE_LOADS_BANK, (uint16_t)(PALETTE_LOADS_ADDR + 6u * set + 2u * field)));
}

static uint16_t palette_colour_read(uint8_t set, uint16_t i)
{
    return cart16(cart_offset(PALETTE_LOADS_BANK, (uint16_t)(PALETTE_LOADS_ADDR + palette_entry(set, 0) + 2u * i)));
}

static void *alloc_or_die(size_t bytes)
{
    void *p = malloc(bytes ? bytes : 1);

    if (!p) {
        fprintf(stderr, "data: no memory for the graphics tables\n");
        exit(1);
    }
    return p;
}

static void palette_loads_decode(void)
{
    for (unsigned set = 0; set < PALETTE_SETS; set++) {
        PaletteLoadSet *p = &palette_loads[set];
        unsigned n;

        p->count = palette_entry((uint8_t)set, 1);
        p->first = (uint8_t)(palette_entry((uint8_t)set, 2) >> 1);
        n = p->count ? p->count : 0x10000u;
        p->colour_count = n < PALETTE_COLOURS ? n : PALETTE_COLOURS;
        p->colour = alloc_or_die(p->colour_count * sizeof *p->colour);
        for (unsigned i = 0; i < p->colour_count; i++)
            p->colour[i] = palette_colour_read((uint8_t)set, (uint16_t)i);
    }
}

uint16_t palette_load_count(uint8_t set) { return palette_loads[set].count; }
uint8_t palette_load_first(uint8_t set) { return palette_loads[set].first; }

uint16_t palette_load_colour(uint8_t set, uint16_t i)
{
    return i < palette_loads[set].colour_count ? palette_loads[set].colour[i] : palette_colour_read(set, i);
}

/* ---- packed graphics ---- */

/* the original's group count for a length in bytes: rounded up, in 16 bits */
static uint16_t groups_of(uint16_t length)
{
    return (uint16_t)(((uint16_t)(length + 7u) & 0xFFF8u) >> 3);
}

/* a source the original names by its bank and offset; it reads on past
   $FFFF at $8000 of the next bank, which is the next byte of the image */
static DataRef ref_at(uint8_t bank, uint16_t addr)
{
    DataRef r;

    r.at = cart_offset(bank, addr);
    return r;
}

uint32_t unpack_graphics(PackedGraphics p, uint8_t *out)
{
    uint32_t at = p.src.at, n = 0;
    uint16_t g;
    int i;

    for (g = 0; g < p.groups; g++) {
        uint8_t flags = cart8(at++), fill = cart8(at++);

        for (i = 0; i < 8; i++, flags = (uint8_t)(flags << 1))
            out[n++] = flags & 0x80 ? cart8(at++) : fill;
    }
    return n;
}

/* LevelGraphicsLoad's table at $80:DF98: per level a word, its list's
   offset from $DF98. A list: a count byte, then 7-byte parts (source offset,
   bank, length in bytes, VRAM address) from the byte after it; then a count
   byte, then 5-byte parts (source offset, bank, length) from the byte after
   it. (The record's comment names bank $81; the routine runs with DB = $80
   and its bytes there are the table.) The LEVEL_GRAPHICS levels' lists are
   decoded once; a level past them, or a part past a list's count, is read as
   the original's. */
#define LEVEL_GFX_BANK 0x80
#define LEVEL_GFX_ADDR 0xDF98

typedef struct LevelGraphics {
    unsigned vram_count;
    LevelVramPart *vram;
    unsigned kept_count;
    PackedGraphics *kept;
} LevelGraphics;

static LevelGraphics level_graphics[LEVEL_GRAPHICS];

static uint16_t level_list(uint16_t level)
{
    return cart16(cart_offset(LEVEL_GFX_BANK, (uint16_t)(LEVEL_GFX_ADDR + 2u * level)));
}

static uint8_t lg8(uint16_t at) { return cart8(cart_offset(LEVEL_GFX_BANK, (uint16_t)(LEVEL_GFX_ADDR + at))); }
static uint16_t lg16(uint16_t at) { return cart16(cart_offset(LEVEL_GFX_BANK, (uint16_t)(LEVEL_GFX_ADDR + at))); }

static unsigned vram_parts_read(uint16_t level) { return lg8(level_list(level)); }

static LevelVramPart vram_part_read(uint16_t level, unsigned i)
{
    uint16_t e = (uint16_t)(level_list(level) + 7u * i);
    LevelVramPart p;

    p.bytes = lg16((uint16_t)(e + 4));
    p.packed.src = ref_at(lg8((uint16_t)(e + 3)), lg16((uint16_t)(e + 1)));
    p.packed.groups = groups_of(p.bytes);
    p.to = video_places_of(lg16((uint16_t)(e + 6)), p.bytes / 2u, 0);
    return p;
}

static uint16_t kept_list(uint16_t level)
{
    return (uint16_t)(level_list(level) + 7u * vram_parts_read(level));
}

/* with no parts to video memory the original ends there and keeps none */
static unsigned kept_parts_read(uint16_t level)
{
    return vram_parts_read(level) ? lg8((uint16_t)(kept_list(level) + 1)) : 0;
}

static PackedGraphics kept_part_read(uint16_t level, unsigned i)
{
    uint16_t e = (uint16_t)(kept_list(level) + 5u * i);
    PackedGraphics p;

    p.src = ref_at(lg8((uint16_t)(e + 4)), lg16((uint16_t)(e + 2)));
    p.groups = groups_of(lg16((uint16_t)(e + 5)));
    return p;
}

static void level_graphics_decode(void)
{
    for (uint16_t level = 0; level < LEVEL_GRAPHICS; level++) {
        LevelGraphics *l = &level_graphics[level];

        l->vram_count = vram_parts_read(level);
        l->vram = alloc_or_die(l->vram_count * sizeof *l->vram);
        for (unsigned i = 0; i < l->vram_count; i++)
            l->vram[i] = vram_part_read(level, i);
        l->kept_count = kept_parts_read(level);
        l->kept = alloc_or_die(l->kept_count * sizeof *l->kept);
        for (unsigned i = 0; i < l->kept_count; i++)
            l->kept[i] = kept_part_read(level, i);
    }
}

unsigned level_vram_parts(uint16_t level) { return level < LEVEL_GRAPHICS ? level_graphics[level].vram_count : vram_parts_read(level); }

LevelVramPart level_vram_part(uint16_t level, unsigned i)
{
    if (level < LEVEL_GRAPHICS && i < level_graphics[level].vram_count)
        return level_graphics[level].vram[i];
    return vram_part_read(level, i);
}

unsigned level_kept_parts(uint16_t level) { return level < LEVEL_GRAPHICS ? level_graphics[level].kept_count : kept_parts_read(level); }

PackedGraphics level_kept_part(uint16_t level, unsigned i)
{
    if (level < LEVEL_GRAPHICS && i < level_graphics[level].kept_count)
        return level_graphics[level].kept[i];
    return kept_part_read(level, i);
}

/* UnpackSetBegin's table at $80:F039: 7 bytes a set (where it goes in bank
   $7F, source offset, bank, length in bytes), decoded for every set byte */
#define UNPACK_SETS_BANK 0x80
#define UNPACK_SETS_ADDR 0xF039

static UnpackSetEntry unpack_sets[256];

static void unpack_sets_decode(void)
{
    for (unsigned set = 0; set < 256; set++) {
        uint32_t e = cart_offset(UNPACK_SETS_BANK, (uint16_t)(UNPACK_SETS_ADDR + 7u * set));
        UnpackSetEntry *u = &unpack_sets[set];

        u->to = cart16(e);
        u->packed.src = ref_at(cart8(e + 4), cart16(e + 2));
        u->packed.groups = groups_of(cart16(e + 5));
    }
}

UnpackSetEntry unpack_set(uint8_t set) { return unpack_sets[set]; }

/* AnimSetGraphicsUnpack: a word per set at $82:AC18 + set * 2, its entry's
   offset from $82:AC58; an entry is the length (low 14 bits), the source
   offset and the bank, then the actors' variant bytes at +5. Long addresses,
   as the original's. Decoded for every set byte, with variants 0-3. */
#define ANIM_GFX_BANK 0x82
#define ANIM_GFX_ENTRIES 0xAC18
#define ANIM_GFX_PARTS 0xAC58
#define VARIANTS 4

static AnimSetGraphics anim_graphics[256];
static uint8_t anim_variants[256][VARIANTS];

static uint16_t anim_entry(uint8_t set)
{
    return cart16(cart_offset(ANIM_GFX_BANK, (uint16_t)(ANIM_GFX_ENTRIES + 2u * set)));
}

/* the original's long sum: $82:AC5D + (the entry's offset + the variant, in 16 bits) */
static uint8_t variant_byte_read(uint8_t kind, uint8_t variant)
{
    uint32_t at = ((uint32_t)ANIM_GFX_BANK << 16 | (ANIM_GFX_PARTS + 5u)) + (uint16_t)(anim_entry(kind) + variant);

    return cart8(cart_offset((uint8_t)(at >> 16), (uint16_t)at));
}

static void anim_graphics_decode(void)
{
    for (unsigned set = 0; set < 256; set++) {
        uint32_t e = cart_offset(ANIM_GFX_BANK, (uint16_t)(ANIM_GFX_PARTS + anim_entry((uint8_t)set)));
        AnimSetGraphics *a = &anim_graphics[set];

        a->length = cart16(e);
        a->packed.groups = (uint16_t)((a->length & 0x3FFFu) >> 3);
        a->packed.src = ref_at(cart8(e + 4), cart16(e + 2));
        for (unsigned v = 0; v < VARIANTS; v++)
            anim_variants[set][v] = variant_byte_read((uint8_t)set, (uint8_t)v);
    }
}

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
    return variant < VARIANTS ? anim_variants[kind][variant] : variant_byte_read(kind, variant);
}

void graphics_decode(void)
{
    palette_loads_decode();
    level_graphics_decode();
    unpack_sets_decode();
    anim_graphics_decode();
}
