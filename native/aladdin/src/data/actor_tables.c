/*
 * actor_tables.c: the tables the actors read (actor_tables.h), decoded once at load (actor_tables_decode).
 *
 * The figures of the opening story read their tables in bank $80: the
 * decomp's comments on kinds $95 and $96 say the data bank is $84, but the
 * code reads through whatever bank its caller left, and the attract play's
 * trace (build/aladdin/box/attract, read with tools/aladdin/codemap.py)
 * read $80:D8B6-$80:D8FD and none of $84:D8B6-$84:D8FD.
 */
#include <stdio.h>
#include <stdlib.h>

#include "data/actor_tables.h"
#include "data/data_internal.h"
#include "video/view.h"

static uint8_t at8(uint8_t bank, uint16_t addr) { return cart8(cart_offset(bank, addr)); }
static uint16_t at16(uint8_t bank, uint16_t addr) { return cart16(cart_offset(bank, addr)); }
static uint32_t at24(uint8_t bank, uint16_t addr)
{
    uint32_t o = cart_offset(bank, addr);
    return (uint32_t)cart8(o) | (uint32_t)cart8(o + 1) << 8 | (uint32_t)cart8(o + 2) << 16;
}

/* ---- placements: by level a word at $82:8A7A, the list's offset from
   there; at it a count byte, then 6-byte entries. Every level a byte can
   name is decoded at load; a level past them (no caller has one) is read
   as the original read it ---- */
#define PLACEMENT_BANK 0x82
#define PLACEMENT_LISTS 0x8A7A
#define PLACEMENT_LEVELS 256

static uint16_t placement_list_at(uint16_t level)
{
    return (uint16_t)(PLACEMENT_LISTS + at16(PLACEMENT_BANK, (uint16_t)(PLACEMENT_LISTS + 2u * level)));
}

static uint8_t placement_read_count(uint16_t level)
{
    return at8(PLACEMENT_BANK, placement_list_at(level));
}

static Placement placement_read(uint16_t level, unsigned n)
{
    uint16_t e = (uint16_t)(placement_list_at(level) + 1u + 6u * n);
    Placement p;

    p.kind = at8(PLACEMENT_BANK, e);
    p.byte = at8(PLACEMENT_BANK, (uint16_t)(e + 1));
    p.x_word = at16(PLACEMENT_BANK, (uint16_t)(e + 2));
    p.y_word = at16(PLACEMENT_BANK, (uint16_t)(e + 4));
    return p;
}

static struct {
    uint8_t count;
    Placement *list;
} placements[PLACEMENT_LEVELS];

static void placements_decode(void)
{
    for (unsigned level = 0; level < PLACEMENT_LEVELS; level++) {
        unsigned n = placement_read_count((uint16_t)level);
        Placement *list = n ? malloc(n * sizeof *list) : NULL;

        if (n && !list) {
            fprintf(stderr, "data: no memory for level %u's placements\n", level);
            exit(1);
        }
        for (unsigned i = 0; i < n; i++)
            list[i] = placement_read((uint16_t)level, i);
        placements[level].count = (uint8_t)n;
        placements[level].list = list;
    }
}

unsigned placement_count(uint16_t level)
{
    return level < PLACEMENT_LEVELS ? placements[level].count : placement_read_count(level);
}

Placement placement_at(uint16_t level, unsigned n)
{
    if (level < PLACEMENT_LEVELS && n < placements[level].count)
        return placements[level].list[n];
    return placement_read(level, n);    /* past the list (no caller does this): the bytes after it, as the original read them */
}

/* ---- creating: by kind its set-up class ($82:B000) and its graphics'
   length (a word at $82:AC18 by kind, an offset from $82:AC58 to a word
   whose low 14 bits it is); by slot the sprite attributes ($82:AC06); by
   level's low byte its escort ($80:B79E) ---- */

static uint8_t setup_classes[256];
static uint16_t graphics_bytes[256];
static uint16_t slot_looks[256];
static uint8_t escorts[256];

uint8_t kind_setup_class(uint8_t kind) { return setup_classes[kind]; }
uint16_t kind_graphics_bytes(uint8_t kind) { return graphics_bytes[kind]; }
uint16_t palette_slot_look(uint8_t slot) { return slot_looks[slot]; }
uint8_t level_escort(uint16_t level) { return escorts[level & 0xFF]; }

/* ---- animation: each kind's set ($81:EF6F); per set, its picture list
   (at $A6:8000 3 bytes: an offset less $8000, then a bank past $A6) and its
   table (at $A5:C000 a word, its offset from $C000), each a count word and
   then the data. The lists stay in the loaded image; the decoder keeps a
   pointer to each and its length ---- */

static uint8_t anim_sets[256];
static const uint8_t *set_pictures[256], *set_tables[256];
static uint16_t set_picture_bytes[256], set_table_words[256];

static void anim_sets_decode(void)
{
    for (unsigned set = 0; set < 256; set++) {
        uint16_t entry = (uint16_t)(0x8000 + 3u * set);
        uint32_t o = cart_offset((uint8_t)(0xA6 + at8(0xA6, (uint16_t)(entry + 2))),
                                 (uint16_t)(at16(0xA6, entry) + 0x8000));
        uint16_t at = (uint16_t)(0xC000 + at16(0xA5, (uint16_t)(0xC000 + 2u * set)));

        anim_sets[set] = at8(0x81, (uint16_t)(0xEF6F + set));
        set_picture_bytes[set] = cart16(o);
        set_pictures[set] = cart_at(o + 2);     /* a list running past its bank goes on in the next: the next bytes of cart.dat */
        set_table_words[set] = (uint16_t)(at16(0xA5, at) / 2 + 1);
        set_tables[set] = cart_at(cart_offset(0xA5, (uint16_t)(at + 2)));
    }
}

uint8_t kind_anim_set(uint8_t kind) { return anim_sets[kind]; }

const uint8_t *anim_set_pictures(uint8_t set, uint16_t *bytes)
{
    *bytes = set_picture_bytes[set];
    return set_pictures[set];
}

const uint8_t *anim_set_table(uint8_t set, uint16_t *words)
{
    *words = set_table_words[set];
    return set_tables[set];
}

/* ---- motion ---- */

/*
 * The creating, motion, spawning and view tables, decoded once (actor_tables_decode, at data_load). The game keeps a byte offset
 * into each table in its records (the original's index); every offset a byte can hold is decoded, so a reader is an
 * array index and gives exactly the original's value for any offset.
 */
static void vectors_decode(void);
static void story_decode(void);
static uint32_t speed_x_table[256], speed_y_table[256], speed_triple_table[256];
static MotionPreset motion_presets[256];
static uint16_t spawn_x_table[256], spawn_y_table[256];
static ViewBox view_boxes[256];

void actor_tables_decode(void)
{
    for (unsigned at = 0; at < 256; at++) {
        MotionPreset m;
        ViewBox b;

        speed_x_table[at] = at24(0x80, (uint16_t)(0xBAAB + at));
        speed_y_table[at] = at24(0x80, (uint16_t)(0xBB20 + at));
        speed_triple_table[at] = at24(0x80, (uint16_t)(0xD8D2 + at));
        /* seven tables of a byte per preset: speed x high, middle, fraction; speed y high, middle, fraction; gravity */
        m.speed_x = (uint32_t)at8(0x80, (uint16_t)(0xC059 + at)) | (uint32_t)at8(0x80, (uint16_t)(0xBFCC + at)) << 8
                  | (uint32_t)at8(0x80, (uint16_t)(0xBF3F + at)) << 16;
        m.speed_y = (uint32_t)at8(0x80, (uint16_t)(0xC200 + at)) | (uint32_t)at8(0x80, (uint16_t)(0xC173 + at)) << 8
                  | (uint32_t)at8(0x80, (uint16_t)(0xC0E6 + at)) << 16;
        m.gravity = at8(0x80, (uint16_t)(0xC28D + at));
        motion_presets[at] = m;
        spawn_x_table[at] = at16(0x80, (uint16_t)(0xDBBB + at));
        spawn_y_table[at] = at16(0x80, (uint16_t)(0xDC51 + at));
        b.x_off = at16(0x80, (uint16_t)(0xBA02 + at));
        b.x_span = at16(0x80, (uint16_t)(0xBA04 + at));
        b.y_off = at16(0x80, (uint16_t)(0xBA06 + at));
        b.y_span = at16(0x80, (uint16_t)(0xBA08 + at));
        view_boxes[at] = b;

        setup_classes[at] = at8(0x82, (uint16_t)(0xB000 + at));
        graphics_bytes[at] = (uint16_t)(at16(0x82, (uint16_t)(0xAC58 + at16(0x82, (uint16_t)(0xAC18 + 2u * at)))) & 0x3FFF);
        slot_looks[at] = at16(0x82, (uint16_t)(0xAC06 + 2u * at));
        escorts[at] = at8(0x80, (uint16_t)(0xB79E + at));
    }
    placements_decode();
    anim_sets_decode();
    vectors_decode();
    story_decode();
}

uint32_t speed_x_entry(uint8_t at) { return speed_x_table[at]; }
uint32_t speed_y_entry(uint8_t at) { return speed_y_table[at]; }
uint32_t speed_triple(uint8_t at) { return speed_triple_table[at]; }
MotionPreset motion_preset(uint8_t p) { return motion_presets[p]; }

/* ---- spawning and view ---- */

uint16_t spawn_offset_x(uint8_t at) { return spawn_x_table[at]; }
uint16_t spawn_offset_y(uint8_t at) { return spawn_y_table[at]; }

ViewBox view_box(uint8_t at)
{
    ViewBox b = view_boxes[at];

    /* the box grows with the view: each side by dx across, dy down */
    b.x_off = (uint16_t)(b.x_off + view.dx);
    b.x_span = (uint16_t)(b.x_span + 2 * view.dx);
    b.y_off = (uint16_t)(b.y_off + view.dy);
    b.y_span = (uint16_t)(b.y_span + 2 * view.dy);
    return b;
}

/* the original's box, not grown with the view: ActorsInView's on_screen */
ViewBox view_box_screen(uint8_t at)
{
    return view_boxes[at];
}

/* ---- the story figures: kind $95's frames a step of part 8 ($80:D8F6);
   its hop sets ($80:D8B6 on: by set its pose, delay and count, then by set
   a pair each for the rise and the fall, frames and speed); kind $96's
   first wait by its +$07 ($80:D8FC). Every byte argument is decoded ---- */

static uint8_t k95_flights[256], k96_waits[256];
static Kind95Hops k95_hop_sets[256];

static void story_decode(void)
{
    for (unsigned at = 0; at < 256; at++) {
        Kind95Hops h;

        k95_flights[at] = at8(0x80, (uint16_t)(0xD8F6 + at));
        k96_waits[at] = at8(0x80, (uint16_t)(0xD8FC + at));
        h.pose = at8(0x80, (uint16_t)(0xD8B6 + at));
        h.delay = at8(0x80, (uint16_t)(0xD8BA + at));
        h.count = at8(0x80, (uint16_t)(0xD8BE + at));
        h.up_frames = at8(0x80, (uint16_t)(0xD8C2 + 2u * at));
        h.up_speed = at8(0x80, (uint16_t)(0xD8C3 + 2u * at));
        h.down_frames = at8(0x80, (uint16_t)(0xD8CA + 2u * at));
        h.down_speed = at8(0x80, (uint16_t)(0xD8CB + 2u * at));
        k95_hop_sets[at] = h;
    }
}

uint8_t k95_flight_frames(uint8_t step) { return k95_flights[step]; }
Kind95Hops k95_hops(uint8_t set) { return k95_hop_sets[set]; }
uint8_t k96_first_wait(uint8_t variant) { return k96_waits[variant]; }

/* ---- vectors: by direction set, its first vector (a word at $BBB9 in the
   data bank: $80, as every task runs and no caller of the vector routines
   changes it); per vector, six tables of a byte in bank $82, $409 apart:
   x fraction, pixels low, high; y fraction, pixels low, high ---- */

#define VECTORS 0x409               /* each of the six tables' length */
static uint16_t vector_firsts[256];
static uint32_t vectors_x[VECTORS], vectors_y[VECTORS];

static uint32_t vector_x_at(uint16_t v)
{
    return (uint32_t)at8(0x82, (uint16_t)(0xC000 + v)) | (uint32_t)at8(0x82, (uint16_t)(0xC409 + v)) << 8
         | (uint32_t)at8(0x82, (uint16_t)(0xC812 + v)) << 16;
}

static uint32_t vector_y_at(uint16_t v)
{
    return (uint32_t)at8(0x82, (uint16_t)(0xCC1B + v)) | (uint32_t)at8(0x82, (uint16_t)(0xD024 + v)) << 8
         | (uint32_t)at8(0x82, (uint16_t)(0xD42D + v)) << 16;
}

static void vectors_decode(void)
{
    for (unsigned at = 0; at < 256; at++)
        vector_firsts[at] = at16(0x80, (uint16_t)(0xBBB9 + at));
    for (uint16_t v = 0; v < VECTORS; v++) {
        vectors_x[v] = vector_x_at(v);
        vectors_y[v] = vector_y_at(v);
    }
}

uint16_t vector_set_first(uint8_t at) { return vector_firsts[at]; }
/* a vector past the tables (none is used) reads on into the next table's bytes, as the original's did */
uint32_t vector_x(uint16_t v) { return v < VECTORS ? vectors_x[v] : vector_x_at(v); }
uint32_t vector_y(uint16_t v) { return v < VECTORS ? vectors_y[v] : vector_y_at(v); }
