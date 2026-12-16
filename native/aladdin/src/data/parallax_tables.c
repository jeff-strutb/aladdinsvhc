/*
 * parallax_tables.c: the tables the parallax reads, decoded once: the band
 * sets' counts and their edges (parallax_tables.h), by the byte offset the
 * parallax names them with.
 */
#include "data/data.h"
#include "data/data_internal.h"
#include "data/parallax_tables.h"

#define BANDS_BANK 0x80
#define BAND_COUNTS 0xC602
#define BAND_EDGES 0xC606
#define BAND_OFFSETS 0x400      /* the byte offsets decoded; past them the bytes are read as the original's */

static uint16_t band_counts[BAND_OFFSETS];  /* a set's bands times 2, by the set's byte offset */
static uint16_t band_edges[BAND_OFFSETS];   /* the edges' words, by byte offset */

static uint16_t band_word(uint16_t addr) { return cart16(cart_offset(BANDS_BANK, addr)); }

void parallax_tables_decode(void)
{
    for (unsigned at = 0; at < BAND_OFFSETS; at++) {
        band_counts[at] = band_word((uint16_t)(BAND_COUNTS + at));
        band_edges[at] = band_word((uint16_t)(BAND_EDGES + at));
    }
}

uint16_t band_set_count2(uint16_t set)
{
    return set < BAND_OFFSETS ? band_counts[set] : band_word((uint16_t)(BAND_COUNTS + set));
}

uint16_t band_edge_word(uint16_t at)
{
    return at < BAND_OFFSETS ? band_edges[at] : band_word((uint16_t)(BAND_EDGES + at));
}
