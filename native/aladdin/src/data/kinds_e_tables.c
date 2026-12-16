/*
 * kinds_e_tables.c: the tables kinds E's actors read (kinds_e_tables.h),
 * decoded once from the cartridge (kinds_e_tables_decode, at data_load).
 *
 * All are in bank $80, the data bank the actor loop leaves, as the traces
 * read them (build/aladdin/box/<script>/rommap.bin, through
 * tools/aladdin/codemap.py), not the record's comments where they differ.
 * A table the game indexes with a byte is decoded for every value a byte can
 * hold, so an index past the table's real entries gives the bytes that
 * follow it, as the original read them.
 */
#include "data/kinds_e_tables.h"
#include "data/data_internal.h"

static uint8_t at8(uint16_t addr) { return cart8(cart_offset(0x80, addr)); }
static uint16_t at16(uint16_t addr) { return cart16(cart_offset(0x80, addr)); }
static DataRef ref(uint16_t addr) { DataRef r = { cart_offset(0x80, addr) }; return r; }

/* the picture lists (an actor's +$29). The record says DB = $81 for
   ActorPictureQueue; the traces read $80:8909 on as data and $81:8909 never
   (code only). Those bytes are code the game also reads as data, which
   cart.dat leaves out until that is settled (data/NOTES): until then the
   words read 0. */
static DataRef k21_picture_list, k98_picture_list, k5a_picture_list, k8f_picture_list, k73_picture_list;

/* the probe lists (an actor's +$16) */
static DataRef k31_probe_list, k98_probe_list, k54_probe_list, k55_probe_list, k56_probe_list;

/* kind $2E: part 2's offsets beside Aladdin by his frame times 2 */
static uint16_t k2e_beside_xs[256], k2e_beside_ys[256];

/* kind $35: the set gems' bits by the digit's byte offset */
static uint16_t k35_set_bits[256];

/* kind $3B's track: the pixels ahead (x then y, 4 bytes a direction), the
   direction after a turn, and a spot's direction out and turn */
static uint16_t k3b_ahead_xs[256], k3b_ahead_ys[256];
static uint8_t k3b_turns[256], k3b_spot_dirs[256], k3b_spot_turns[256];

/* kind $2A: the leaper's reach, the pacer's speeds and first paces */
static uint8_t k2a_reaches[256], k2a_legs[256];
static uint16_t k2a_speeds[256];

/* kinds $54 and $55: their speeds up and across by +$07 bits 0-1 */
static uint8_t k54_rises[256], k55_acrosses[256];

/* kind $97: its windows (a low and a high word each). No trace reads them
   (no script meets kind $97); bank $80 is the data bank the actor loop runs
   every kind with. */
static uint16_t k97_windows[256];

/* kind $28: its wave, $24 signed bytes */
static uint8_t k28_waves[256];

/* kind $94's sparks: x and y byte pairs */
static uint8_t k94_sparks_x[256], k94_sparks_y[256];

/* kind $A8: its delays; kind $58: its first legs and directions */
static uint8_t k_a8_delays[256], k58_legs[256], k58_directions[256];

/* kind $73: its touch offsets by pose (x then y, 4 bytes a pose) */
static int16_t k73_touch_dxs[256], k73_touch_dys[256];

/* the chain: the speeds a stream starts with by the actor's flip (words 0
   and 1), the streams by number, the slides' targets in rows 0-7 (each
   row's word the offset of its places), the slides' steps, the followers'
   waits and the sweep's x steps */
#define STREAM_WORDS 2
#define SLIDE_ROWS 8
#define SLIDE_STEPS 1024
static uint16_t stream_speeds[256][STREAM_WORDS];
static DataRef stream_refs[256];
static uint16_t slide_targets[SLIDE_ROWS][256];
static uint16_t slide_steps[SLIDE_STEPS];
static uint8_t follow_waits[256];
static uint16_t sweep_steps[256];

static uint16_t stream_speed_at(uint8_t i, int word) { return at16((uint16_t)(0xD71D + i + 2 * word)); }

static uint16_t slide_target_at(uint8_t row, uint8_t index)
{
    uint16_t base = at16((uint16_t)(0xD6D3 + row));

    return at16((uint16_t)(0xD6D3 + base + 2 * index));
}

static uint16_t slide_step_at(unsigned at) { return at16((uint16_t)(0xD6BA + at)); }

void kinds_e_tables_decode(void)
{
    k21_picture_list = ref(0x8909);
    k98_picture_list = ref(0x891B);
    k5a_picture_list = ref(0x8915);
    k8f_picture_list = ref(0x890B);
    k73_picture_list = ref(0x8919);
    k31_probe_list = ref(0xD18B);
    k98_probe_list = ref(0xD90A);
    k54_probe_list = ref(0xD3A4);
    k55_probe_list = ref(0xD3AC);
    k56_probe_list = ref(0xD3B4);

    for (unsigned i = 0; i < 256; i++) {
        k2e_beside_xs[i] = at16((uint16_t)(0xD152 + i));
        k2e_beside_ys[i] = at16((uint16_t)(0xD160 + i));
        k35_set_bits[i] = at16((uint16_t)(0xD1B6 + i));
        k3b_ahead_xs[i] = at16((uint16_t)(0xD222 + i));
        k3b_ahead_ys[i] = at16((uint16_t)(0xD224 + i));
        k3b_turns[i] = at8((uint16_t)(0xD232 + i));
        k3b_spot_dirs[i] = at8((uint16_t)(0xD23A + i));
        k3b_spot_turns[i] = at8((uint16_t)(0xD242 + i));
        k2a_reaches[i] = at8((uint16_t)(0xD0A2 + i));
        k2a_speeds[i] = at16((uint16_t)(0xD0A4 + i));
        k2a_legs[i] = at8((uint16_t)(0xD0B0 + i));
        k54_rises[i] = at8((uint16_t)(0xD3A8 + i));
        k55_acrosses[i] = at8((uint16_t)(0xD3B0 + i));
        k97_windows[i] = at16((uint16_t)(0xD8FE + i));
        k28_waves[i] = at8((uint16_t)(0xD07A + i));
        k94_sparks_x[i] = at8((uint16_t)(0xD87C + i));
        k94_sparks_y[i] = at8((uint16_t)(0xD87D + i));
        k_a8_delays[i] = at8((uint16_t)(0xD9A6 + i));
        k58_legs[i] = at8((uint16_t)(0xD3C4 + i));
        k58_directions[i] = at8((uint16_t)(0xD3CA + i));
        k73_touch_dxs[i] = (int16_t)at16((uint16_t)(0xD7B6 + i));
        k73_touch_dys[i] = (int16_t)at16((uint16_t)(0xD7B8 + i));
        for (int w = 0; w < STREAM_WORDS; w++)
            stream_speeds[i][w] = stream_speed_at((uint8_t)i, w);
        stream_refs[i] = ref(at16((uint16_t)(0xD725 + i)));
        for (unsigned row = 0; row < SLIDE_ROWS; row++)
            slide_targets[row][i] = slide_target_at((uint8_t)row, (uint8_t)i);
        follow_waits[i] = at8((uint16_t)(0xD6CB + i));
        sweep_steps[i] = at16((uint16_t)(0xD7B2 + i));
    }
    for (unsigned at = 0; at < SLIDE_STEPS; at++)
        slide_steps[at] = slide_step_at(at);
}

/* ---- picture lists ---- */

DataRef k21_pictures(void) { return k21_picture_list; }
DataRef k98_pictures(void) { return k98_picture_list; }
DataRef k5a_pictures(void) { return k5a_picture_list; }
DataRef k8f_pictures(void) { return k8f_picture_list; }

/* ---- kind $2E ---- */

uint16_t k2e_beside_x(uint8_t at) { return k2e_beside_xs[at]; }
uint16_t k2e_beside_y(uint8_t at) { return k2e_beside_ys[at]; }

/* ---- kind $35 ---- */

uint16_t k35_set_bit(uint8_t at) { return k35_set_bits[at]; }

/* ---- probe lists ---- */

DataRef k31_probes(void) { return k31_probe_list; }
DataRef k98_probes(void) { return k98_probe_list; }
DataRef k54_probes(void) { return k54_probe_list; }
DataRef k55_probes(void) { return k55_probe_list; }
DataRef k56_probes(void) { return k56_probe_list; }

/* ---- kind $3B's track ---- */

uint16_t k3b_ahead_x(uint8_t at) { return k3b_ahead_xs[at]; }
uint16_t k3b_ahead_y(uint8_t at) { return k3b_ahead_ys[at]; }
uint8_t k3b_turn(uint8_t at) { return k3b_turns[at]; }
uint8_t k3b_spot_dir(uint8_t at) { return k3b_spot_dirs[at]; }
uint8_t k3b_spot_turn(uint8_t at) { return k3b_spot_turns[at]; }

/* ---- kind $2A ---- */

uint8_t k2a_reach(uint8_t at) { return k2a_reaches[at]; }
uint16_t k2a_speed(uint8_t at) { return k2a_speeds[at]; }
uint8_t k2a_leg(uint8_t variant) { return k2a_legs[variant]; }

/* ---- kinds $54 and $55 ---- */

uint8_t k54_rise(uint8_t way) { return k54_rises[way]; }
uint8_t k55_across(uint8_t way) { return k55_acrosses[way]; }

/* ---- kind $97 ---- */

uint16_t k97_window(uint8_t at) { return k97_windows[at]; }

/* ---- kind $28 ---- */

uint8_t k28_wave(uint8_t at) { return k28_waves[at]; }

/* ---- kind $94's sparks ---- */

uint8_t k94_spark_x(uint8_t at) { return k94_sparks_x[at]; }
uint8_t k94_spark_y(uint8_t at) { return k94_sparks_y[at]; }

/* ---- kinds $A8 and $58 ---- */

uint8_t k_a8_delay(uint8_t at) { return k_a8_delays[at]; }
uint8_t k58_leg(uint8_t at) { return k58_legs[at]; }
uint8_t k58_direction(uint8_t at) { return k58_directions[at]; }

/* ---- kind $73 ---- */

DataRef k73_pictures(void) { return k73_picture_list; }
int16_t k73_touch_dx(uint8_t pose) { return k73_touch_dxs[pose]; }
int16_t k73_touch_dy(uint8_t pose) { return k73_touch_dys[pose]; }

/* ---- a path: its lists are in the bank its start entry names; an address
   in one is in that bank ---- */

uint16_t path_word(DataRef r, unsigned off) { return cart16(r.at + off); }
uint8_t path_byte(DataRef r, unsigned off) { return cart8(r.at + off); }
DataRef path_skip(DataRef r, unsigned bytes)
{
    DataRef n = { r.at + bytes };

    return n;
}

DataRef path_at(DataRef r, uint16_t addr)
{
    DataRef n = { (r.at & ~0x7FFFu) | (addr & 0x7FFFu) };

    return n;
}

/* ---- the chain. A stream word, slide row or step past the decoded ones
   (no caller asks for one) is read as the original read it. ---- */

uint16_t stream_speed(uint8_t i, int word)
{
    return word >= 0 && word < STREAM_WORDS ? stream_speeds[i][word] : stream_speed_at(i, word);
}

DataRef stream_ref(uint8_t x) { return stream_refs[x]; }

uint16_t slide_target(uint8_t row, uint8_t index)
{
    return row < SLIDE_ROWS ? slide_targets[row][index] : slide_target_at(row, index);
}

uint16_t slide_step_word(unsigned at) { return at < SLIDE_STEPS ? slide_steps[at] : slide_step_at(at); }
uint8_t follow_wait(uint8_t index) { return follow_waits[index]; }
uint16_t sweep_step(uint8_t speed) { return sweep_steps[speed]; }
