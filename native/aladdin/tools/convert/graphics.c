/* graphics.c: decodes data/graphics.c's tables (convert.h) */
#include "data/graphics.c"
#include "convert.h"

/* PaletteLoad's table at $84:C000: 98 entries of 6 bytes (where the colours are, from $84:C000; how many words; the
   byte offset in the palette), then the colours. The original's sums are kept to 16 bits in bank $84. */
#define PALETTE_LOADS_BANK 0x84
#define PALETTE_LOADS_ADDR 0xC000

static uint16_t palette_entry(uint8_t set, unsigned field)
{
    return cart16(cart_offset(PALETTE_LOADS_BANK, (uint16_t)(PALETTE_LOADS_ADDR + 6u * set + 2u * field)));
}

static void palette_loads_decode(void)
{
    for (unsigned set = 0; set < PALETTE_SETS; set++) {
        PaletteLoadSet *p = &palette_loads[set];
        unsigned n;

        p->count = palette_entry((uint8_t)set, 1);
        p->first = (uint8_t)(palette_entry((uint8_t)set, 2) >> 1);
        n = p->count ? p->count : 0x10000u;
        for (unsigned i = 0; i < n && i < PALETTE_COLOURS; i++)
            p->colour[i] = cart16(cart_offset(PALETTE_LOADS_BANK,
                                              (uint16_t)(PALETTE_LOADS_ADDR + palette_entry((uint8_t)set, 0) + 2u * i)));
    }
}

/* the original's group count for a length in bytes: rounded up, in 16 bits */
static uint16_t groups_of(uint16_t length)
{
    return (uint16_t)(((uint16_t)(length + 7u) & 0xFFF8u) >> 3);
}

/* the packed stream at the original's bank and address: its bytes, as many as `groups` take */
static DataRef packed_ref(uint8_t bank, uint16_t addr, uint16_t groups)
{
    uint32_t at = cart_offset(bank, addr), end = at;
    DataRef r;

    for (uint16_t g = 0; g < groups; g++) {
        uint8_t flags = cart8(end);

        end += 2;
        for (; flags; flags &= (uint8_t)(flags - 1))
            end++;
    }
    r.at = pool_ref(at, end - at);
    return r;
}

/* LevelGraphicsLoad's table at $80:DF98: per level a word, its list's offset from $DF98. A list: a count byte, then
   7-byte parts (source offset, bank, length in bytes, VRAM address) from the byte after it; then a count byte, then
   5-byte parts (source offset, bank, length) from the byte after it. */
#define LEVEL_GFX_BANK 0x80
#define LEVEL_GFX_ADDR 0xDF98

static uint16_t level_list(uint16_t level) { return cart16(cart_offset(LEVEL_GFX_BANK, (uint16_t)(LEVEL_GFX_ADDR + 2u * level))); }
static uint8_t lg8(uint16_t at) { return cart8(cart_offset(LEVEL_GFX_BANK, (uint16_t)(LEVEL_GFX_ADDR + at))); }
static uint16_t lg16(uint16_t at) { return cart16(cart_offset(LEVEL_GFX_BANK, (uint16_t)(LEVEL_GFX_ADDR + at))); }

static void level_graphics_decode(void)
{
    for (uint16_t level = 0; level < LEVEL_GRAPHICS; level++) {
        LevelGraphics *l = &level_graphics[level];
        uint16_t list = level_list(level), kept;

        l->vram_count = lg8(list);
        l->vram = convert_alloc(l->vram_count * sizeof *l->vram);
        for (unsigned i = 0; i < l->vram_count; i++) {
            uint16_t e = (uint16_t)(list + 7u * i);
            LevelVramPart *p = &l->vram[i];

            p->bytes = lg16((uint16_t)(e + 4));
            p->packed.groups = groups_of(p->bytes);
            p->packed.src = packed_ref(lg8((uint16_t)(e + 3)), lg16((uint16_t)(e + 1)), p->packed.groups);
            video_places_into(&p->to, lg16((uint16_t)(e + 6)), p->bytes / 2u, 0);
        }
        /* with no parts to video memory the original ends there and keeps none */
        kept = (uint16_t)(list + 7u * l->vram_count);
        l->kept_count = l->vram_count ? lg8((uint16_t)(kept + 1)) : 0;
        l->kept = convert_alloc(l->kept_count * sizeof *l->kept);
        for (unsigned i = 0; i < l->kept_count; i++) {
            uint16_t e = (uint16_t)(kept + 5u * i);
            PackedGraphics *p = &l->kept[i];

            p->groups = groups_of(lg16((uint16_t)(e + 5)));
            p->src = packed_ref(lg8((uint16_t)(e + 4)), lg16((uint16_t)(e + 2)), p->groups);
        }
    }
}

/* UnpackSetBegin's table at $80:F039: 7 bytes a set (where it goes in bank $7F, source offset, bank, length in bytes) */
#define UNPACK_SETS_BANK 0x80
#define UNPACK_SETS_ADDR 0xF039

static void unpack_sets_decode(void)
{
    for (unsigned set = 0; set < 256; set++) {
        uint32_t e = cart_offset(UNPACK_SETS_BANK, (uint16_t)(UNPACK_SETS_ADDR + 7u * set));
        UnpackSetEntry *u = &unpack_sets[set];

        u->to = cart16(e);
        u->packed.groups = groups_of(cart16(e + 5));
        /* from set 50 the bytes are not sets */
        u->packed.src = packed_ref(cart8(e + 4), cart16(e + 2), set < UNPACK_SETS ? u->packed.groups : 0);
    }
}

/* AnimSetGraphicsUnpack: a word per set at $82:AC18 + set * 2, its entry's offset from $82:AC58; an entry is the length
   (low 14 bits), the source offset and the bank, then the actors' variant bytes at +5. */
#define ANIM_GFX_BANK 0x82
#define ANIM_GFX_ENTRIES 0xAC18
#define ANIM_GFX_PARTS 0xAC58

static uint16_t anim_entry(uint8_t set) { return cart16(cart_offset(ANIM_GFX_BANK, (uint16_t)(ANIM_GFX_ENTRIES + 2u * set))); }

static void anim_graphics_decode(void)
{
    for (unsigned set = 0; set < 256; set++) {
        uint32_t e = cart_offset(ANIM_GFX_BANK, (uint16_t)(ANIM_GFX_PARTS + anim_entry((uint8_t)set)));
        AnimSetGraphics *a = &anim_graphics[set];

        a->length = cart16(e);
        a->packed.groups = (uint16_t)((a->length & 0x3FFFu) >> 3);
        a->packed.src = packed_ref(cart8(e + 4), cart16(e + 2), a->packed.groups);
        for (unsigned v = 0; v < VARIANTS; v++) {
            /* the original's long sum: $82:AC5D + (the entry's offset + the variant, in 16 bits) */
            uint32_t at = ((uint32_t)ANIM_GFX_BANK << 16 | (ANIM_GFX_PARTS + 5u)) + (uint16_t)(anim_entry((uint8_t)set) + v);

            anim_variants[set][v] = cart8(cart_offset((uint8_t)(at >> 16), (uint16_t)at));
        }
    }
}

void graphics_decode(void)
{
    palette_loads_decode();
    level_graphics_decode();
    unpack_sets_decode();
    anim_graphics_decode();
}
