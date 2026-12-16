/*
 * level_maps.c: the level maps (a shared format, data.h).
 *
 * LevelMapBuild's table at $80:E3DC: per level a word, its header's offset
 * from $E3DC. A header: the screen count, the banks of the block lists, the
 * block tiles and the metatiles, the layers byte (to both screens), then a
 * screen number a screen. A screen's block list is at $8000 + its number *
 * $80 in the block lists' bank; a block word indexes 4 map words at $8000 +
 * the word in the tiles' bank. The layouts' table at $80:E460: per level a
 * word, its entry's offset from $E460: the main layout's offset, then the
 * second's (0: none), each a width less one, a height less one, then the
 * screens row by row. Every sum is the original's, in 16 bits.
 *
 * The LEVEL_MAPS levels are decoded once: each header, its screens' block
 * lists and block tiles (by the bank they are in, decoded once however many
 * levels share it), and its layouts. A level past them, or an index past what
 * a level holds, is read as the original's.
 */
#include <stdio.h>
#include <stdlib.h>

#include "data/data.h"
#include "data/data_internal.h"

#define MAPS_BANK 0x80
#define MAPS_ADDR 0xE3DC
#define LAYOUTS_ADDR 0xE460

#define SCREENS 256             /* the screen numbers a level's list holds */
#define LIST_BYTES 132          /* a screen's block list as the original copies it: 64 block words and 4 bytes */
#define BLOCK_BYTES 8           /* a block: 4 map words */
#define BLOCKS (0x8000 / BLOCK_BYTES)   /* the blocks a tiles bank holds */
#define LAYOUTS 2

/* a bank of block lists: every screen's list */
typedef struct ScreenLists { uint8_t list[SCREENS][LIST_BYTES]; } ScreenLists;
/* a bank of block tiles: every block's 4 map words */
typedef struct BlockTiles { uint16_t tile[BLOCKS][4]; } BlockTiles;

typedef struct Layout {
    unsigned columns, rows;
    uint8_t *screen;            /* columns * rows screen numbers, row by row */
} Layout;

typedef struct LevelMap {
    unsigned screens;           /* built (0 in the count byte: 256) */
    uint8_t layers;
    uint8_t screen[SCREENS];    /* the i'th screen built */
    const ScreenLists *lists;
    const BlockTiles *tiles;
    DataRef metatiles;
    unsigned layout_count;
    Layout layout[LAYOUTS];
} LevelMap;

static LevelMap maps[LEVEL_MAPS];
static ScreenLists *lists_of_bank[256];
static BlockTiles *tiles_of_bank[256];

static uint8_t m8(uint16_t a) { return cart8(cart_offset(MAPS_BANK, a)); }
static uint16_t m16(uint16_t a) { return cart16(cart_offset(MAPS_BANK, a)); }

static uint16_t header(uint16_t level)
{
    return (uint16_t)(MAPS_ADDR + m16((uint16_t)(MAPS_ADDR + 2u * level)));
}

static unsigned screens_read(uint16_t level)
{
    unsigned n = m8(header(level));

    return n ? n : 256;
}

static uint8_t layers_read(uint16_t level) { return m8((uint16_t)(header(level) + 4)); }
static uint8_t screen_read(uint16_t level, unsigned i) { return m8((uint16_t)(header(level) + 5 + i)); }

static uint8_t list_byte_read(uint8_t bank, uint8_t screen, unsigned i)
{
    return cart8(cart_offset(bank, (uint16_t)(0x8000u + ((unsigned)screen << 7) + i)));
}

static uint16_t block_tile_read(uint8_t bank, uint16_t block, unsigned k)
{
    return cart16(cart_offset(bank, (uint16_t)(0x8000u + block + 2u * k)));
}

static DataRef metatiles_read(uint16_t level)
{
    DataRef r;

    r.at = cart_offset(m8((uint16_t)(header(level) + 3)), 0x8000);
    return r;
}

static uint16_t layout_entry(uint16_t level)
{
    return m16((uint16_t)(LAYOUTS_ADDR + 2u * level));
}

static uint16_t layout_at(uint16_t level, unsigned layout)
{
    return m16((uint16_t)(LAYOUTS_ADDR + layout_entry(level) + 2u * layout));
}

/* ScreenMapLayout counts each down past 0 (DEC, BPL): a byte below $80
   gives it plus one, $80 and up one */
static unsigned counted(uint8_t n) { return n < 0x80 ? n + 1u : 1u; }

static unsigned layout_columns_read(uint16_t level, unsigned layout) { return counted(m8((uint16_t)(LAYOUTS_ADDR + layout_at(level, layout)))); }
static unsigned layout_rows_read(uint16_t level, unsigned layout) { return counted(m8((uint16_t)(LAYOUTS_ADDR + layout_at(level, layout) + 1))); }
static uint8_t layout_screen_read(uint16_t level, unsigned layout, unsigned i) { return m8((uint16_t)(LAYOUTS_ADDR + layout_at(level, layout) + 2 + i)); }

static void *alloc_or_die(size_t bytes)
{
    void *p = malloc(bytes);

    if (!p) {
        fprintf(stderr, "data: no memory for the level maps\n");
        exit(1);
    }
    return p;
}

static const ScreenLists *lists_decode(uint8_t bank)
{
    if (!lists_of_bank[bank]) {
        ScreenLists *s = alloc_or_die(sizeof *s);

        for (unsigned screen = 0; screen < SCREENS; screen++)
            for (unsigned i = 0; i < LIST_BYTES; i++)
                s->list[screen][i] = list_byte_read(bank, (uint8_t)screen, i);
        lists_of_bank[bank] = s;
    }
    return lists_of_bank[bank];
}

static const BlockTiles *tiles_decode(uint8_t bank)
{
    if (!tiles_of_bank[bank]) {
        BlockTiles *t = alloc_or_die(sizeof *t);

        for (unsigned b = 0; b < BLOCKS; b++)
            for (unsigned k = 0; k < 4; k++)
                t->tile[b][k] = block_tile_read(bank, (uint16_t)(b * BLOCK_BYTES), k);
        tiles_of_bank[bank] = t;
    }
    return tiles_of_bank[bank];
}

void level_maps_decode(void)
{
    for (uint16_t level = 0; level < LEVEL_MAPS; level++) {
        LevelMap *m = &maps[level];

        m->screens = screens_read(level);
        m->layers = layers_read(level);
        for (unsigned i = 0; i < SCREENS; i++)
            m->screen[i] = screen_read(level, i);
        m->lists = lists_decode(m8((uint16_t)(header(level) + 1)));
        m->tiles = tiles_decode(m8((uint16_t)(header(level) + 2)));
        m->metatiles = metatiles_read(level);
        m->layout_count = layout_at(level, 1) ? 2 : 1;
        for (unsigned l = 0; l < LAYOUTS; l++) {
            Layout *y = &m->layout[l];
            unsigned n;

            y->columns = layout_columns_read(level, l);
            y->rows = layout_rows_read(level, l);
            n = y->columns * y->rows;
            y->screen = alloc_or_die(n);
            for (unsigned i = 0; i < n; i++)
                y->screen[i] = layout_screen_read(level, l, i);
        }
    }
}

unsigned level_map_screens(uint16_t level) { return level < LEVEL_MAPS ? maps[level].screens : screens_read(level); }
uint8_t level_map_layers(uint16_t level) { return level < LEVEL_MAPS ? maps[level].layers : layers_read(level); }

uint8_t level_map_screen(uint16_t level, unsigned i)
{
    return level < LEVEL_MAPS && i < SCREENS ? maps[level].screen[i] : screen_read(level, i);
}

uint8_t level_screen_list_byte(uint16_t level, uint8_t screen, unsigned i)
{
    if (level < LEVEL_MAPS && i < LIST_BYTES)
        return maps[level].lists->list[screen][i];
    return list_byte_read(m8((uint16_t)(header(level) + 1)), screen, i);
}

uint16_t level_block_tile(uint16_t level, uint16_t block, unsigned k)
{
    if (level < LEVEL_MAPS && block < 0x8000u && block % BLOCK_BYTES == 0 && k < 4)
        return maps[level].tiles->tile[block / BLOCK_BYTES][k];
    return block_tile_read(m8((uint16_t)(header(level) + 2)), block, k);
}

DataRef level_metatiles(uint16_t level) { return level < LEVEL_MAPS ? maps[level].metatiles : metatiles_read(level); }

unsigned level_map_layout_count(uint16_t level)
{
    return level < LEVEL_MAPS ? maps[level].layout_count : layout_at(level, 1) ? 2 : 1;
}

unsigned level_map_layout_columns(uint16_t level, unsigned layout)
{
    return level < LEVEL_MAPS && layout < LAYOUTS ? maps[level].layout[layout].columns : layout_columns_read(level, layout);
}

unsigned level_map_layout_rows(uint16_t level, unsigned layout)
{
    return level < LEVEL_MAPS && layout < LAYOUTS ? maps[level].layout[layout].rows : layout_rows_read(level, layout);
}

uint8_t level_map_layout_screen(uint16_t level, unsigned layout, unsigned i)
{
    if (level < LEVEL_MAPS && layout < LAYOUTS) {
        const Layout *y = &maps[level].layout[layout];

        if (i < y->columns * y->rows)
            return y->screen[i];
    }
    return layout_screen_read(level, layout, i);
}
