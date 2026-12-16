/*
 * scroll_tables.c: the scroll layers' tables (scroll_tables.h), decoded
 * once from bank $80.
 */
#include "data/data.h"
#include "data/data_internal.h"
#include "data/scroll_tables.h"

#define SCROLL_BANK 0x80
#define LAYER_SETUP_ADDR 0xC648
#define EDGE_START_ADDR 0xC656
#define DRAW_STEP_ADDR 0xC666
#define SIDE_EDGE_ADDR 0xC66A
#define SIDE_EDGE_BIT_ADDR 0xC66E

#define SCROLL_ENTRIES 16       /* the layers, edges and sides decoded (the game uses 2, 4 and 4); past them the bytes are read as the original's */

static LayerSetupEntry layer_setups[SCROLL_ENTRIES];
static int16_t edge_starts[SCROLL_ENTRIES][2];      /* x, y */
static int16_t draw_steps[SCROLL_ENTRIES];
static uint8_t side_edges[SCROLL_ENTRIES];          /* the edge's index (its record offset / 10) */
static uint8_t side_edge_bits[SCROLL_ENTRIES];

static uint8_t s8(uint16_t a) { return cart8(cart_offset(SCROLL_BANK, a)); }
static uint16_t s16(uint16_t a) { return cart16(cart_offset(SCROLL_BANK, a)); }

static LayerSetupEntry layer_setup_read(unsigned layer)
{
    uint16_t e = (uint16_t)(LAYER_SETUP_ADDR + 7u * layer);
    LayerSetupEntry l;

    l.map_base_high = s8(e);
    l.tilemap_base_high = s8((uint16_t)(e + 1));
    l.tilemap_mask = s16((uint16_t)(e + 2));
    l.screen_flip_high = s8((uint16_t)(e + 4));
    l.column_length = s8((uint16_t)(e + 5));
    l.row_length = s8((uint16_t)(e + 6));
    return l;
}

static int16_t edge_start_read(unsigned edge, unsigned y) { return (int16_t)s16((uint16_t)(EDGE_START_ADDR + 4u * edge + 2u * y)); }
static int16_t draw_step_read(unsigned side) { return (int16_t)s16((uint16_t)(DRAW_STEP_ADDR + 2u * side)); }
static uint8_t side_edge_read(unsigned side) { return (uint8_t)(s8((uint16_t)(SIDE_EDGE_ADDR + side)) / 10u); }
static uint8_t side_edge_bit_read(unsigned side) { return s8((uint16_t)(SIDE_EDGE_BIT_ADDR + side)); }

void scroll_tables_decode(void)
{
    for (unsigned i = 0; i < SCROLL_ENTRIES; i++) {
        layer_setups[i] = layer_setup_read(i);
        edge_starts[i][0] = edge_start_read(i, 0);
        edge_starts[i][1] = edge_start_read(i, 1);
        draw_steps[i] = draw_step_read(i);
        side_edges[i] = side_edge_read(i);
        side_edge_bits[i] = side_edge_bit_read(i);
    }
}

LayerSetupEntry layer_setup_entry(unsigned layer) { return layer < SCROLL_ENTRIES ? layer_setups[layer] : layer_setup_read(layer); }
int16_t edge_start_x(unsigned edge) { return edge < SCROLL_ENTRIES ? edge_starts[edge][0] : edge_start_read(edge, 0); }
int16_t edge_start_y(unsigned edge) { return edge < SCROLL_ENTRIES ? edge_starts[edge][1] : edge_start_read(edge, 1); }
int16_t layer_draw_step(unsigned side) { return side < SCROLL_ENTRIES ? draw_steps[side] : draw_step_read(side); }
uint8_t side_edge(unsigned side) { return side < SCROLL_ENTRIES ? side_edges[side] : side_edge_read(side); }
uint8_t side_edge_bit(unsigned side) { return side < SCROLL_ENTRIES ? side_edge_bits[side] : side_edge_bit_read(side); }

/* the original reads it as a long address, so past $FFFF it goes on into
   the next bank: the image's next byte */
uint16_t level_metatile_word(DataRef metatiles, uint16_t metatile, unsigned half)
{
    uint32_t at = metatiles.at + ((uint32_t)metatile - 0x8000u) + half;

    return (uint16_t)(cart8(at) | cart8(at + 1) << 8);
}
