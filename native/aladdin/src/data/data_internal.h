/*
 * data_internal.h: data/'s own access to cart.dat. Not for the rest of the game.
 */
#ifndef ALADDIN_DATA_INTERNAL_H
#define ALADDIN_DATA_INTERNAL_H

#include <stdint.h>

#include "video/video_art.h"

uint32_t cart_offset(uint8_t bank, uint16_t addr);  /* the image offset of the original's bank and address */
const uint8_t *cart_at(uint32_t offset);
uint8_t cart8(uint32_t offset);
uint16_t cart16(uint32_t offset);

/* the tables decoded once, after the image is read (data_load): each file's readers are lookups into what its
   decoder made */
void actor_tables_decode(void);
void actor_a_tables_decode(void);
void kinds_b_tables_decode(void);
void kinds_c_tables_decode(void);
void kinds_d_tables_decode(void);
void kinds_e_tables_decode(void);
void player_tables_decode(void);
void game_tables_decode(void);
void video_tables_decode(void);
void level_tables_decode(void);
void level_maps_decode(void);
void graphics_decode(void);
void scroll_tables_decode(void);
void parallax_tables_decode(void);
void system_tables_decode(void);
void input_tables_decode(void);
void sound_lists_decode(void);


#endif
