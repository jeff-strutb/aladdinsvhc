/*
 * kinds_c_tables.c: the tables the kinds of actor/kinds_c.h read
 * (kinds_c_tables.h), decoded once at load (kinds_c_tables_decode).
 *
 * The kinds' code reads its tables through the data bank the actor loop
 * runs with, $80, whatever the record's comments say: the traces
 * (tools/aladdin/codemap.py over every script's) read $80:D122-$80:D13B
 * (kind $2D), $80:D366-$80:D369 (kind $4F) and $80:D875-$80:D87D (kind
 * $90) as data; $83:D122-$83:D13B and $83:D366 up are code there. So too
 * the words the kinds keep at +$16 and +$29: the picture list at
 * $80:8911 ($81:8911 is code) and the probe lists at $80:D16E ($83:D16E is
 * code) and $80:CF8F.
 *
 * A reader's argument is the original's index (an entry number or a byte
 * offset); every value a byte can hold is decoded, so one past a table
 * gives the bytes after it, as the original's read did.
 */
#include "data/kinds_c_tables.h"
#include "data/data_internal.h"

#define BANK 0x80

static uint8_t at8(uint16_t addr) { return cart8(cart_offset(BANK, addr)); }
static uint16_t at16(uint16_t addr) { return cart16(cart_offset(BANK, addr)); }

static DataRef ref(uint16_t addr)
{
    DataRef r;

    r.at = cart_offset(BANK, addr);
    return r;
}

/* ---- kind $2B: by way its direction ($D0B6), walk ($D0BE), turn ($D0C6)
   and flip ($D0CE); by way the point ahead ($D0D6) and the point on its
   surface ($D0F6), x and y words, [0] ahead and [1] on the surface; its
   probe list ($D116); by n its leg ($D11A) and range ($D11E); its
   partner's half-span ($D2E3) and span ($D2E5) ---- */
static uint8_t k2b_directions[256], k2b_walk_anims[256], k2b_turn_anims[256], k2b_flips[256];
static uint16_t k2b_points_x[2][256], k2b_points_y[2][256];
static DataRef k2b_probe_list;
static uint8_t k2b_legs[256], k2b_ranges[256];
static uint16_t k2b_partner_half_word, k2b_partner_span_word;

/* ---- kind $33: the frames ($D199); the uploads ($D1AA, 6 bytes each, by
   byte offset): tile, source, bytes ---- */
static uint8_t k33_frames[256];
static uint16_t k33_upload_tiles[256], k33_upload_froms[256], k33_upload_byte_counts[256];

/* ---- kind $2D: by facing * 4 where its reach starts ($D122) and how far
   ($D124); by +$07 the throw's frames ($D130) and the frame its copy leaves
   ($D133); by arc the second arc ($D136) and the copy's pose ($D12A); its
   picture list ($8911) ---- */
static uint16_t k2d_reaches_from[256], k2d_reaches[256];
static uint8_t k2d_throws_frames[256], k2d_throws_leave[256], k2d_second_arcs[256], k2d_copy_poses[256];
static DataRef k2d_picture_list;

/* ---- kind $2F: its probe offsets ($D16E) ---- */
static DataRef k2f_probe_list;

/* ---- kind $4F: the four bits ($D366) ---- */
static uint8_t k4f_opened_bits[256];

/* ---- kind $59: the row lamps' places ($D3D0, 4 bytes each): x, y ---- */
static uint16_t k59_lamps_x[256], k59_lamps_y[256];

/* ---- kind $63: its probe list ($D4E5), its picture list ($891D); by
   +$07 * 2 its reach ($D4ED) and its aims ($D4F7, $D4F8) ---- */
static DataRef k63_probe_list, k63_picture_list;
static uint16_t k63_reaches_y[256];
static uint8_t k63_aims_near[256], k63_aims_mid[256];

/* ---- kind $6B: its probe list ($D663) ---- */
static DataRef k6b_probe_list;

/* ---- kind $83: its probe list ($D836); by +$07 its delays ($D83A), top
   speeds ($D83D) and presets ($D840) ---- */
static DataRef k83_probe_list;
static uint8_t k83_delays[256], k83_top_speeds[256], k83_presets[256];

/* ---- kind $3A: by its picture the hold's offsets, x ($D1FE) and y
   ($D210); by its frame his frame, [0] facing right ($D1DE) and [1] left
   ($D1EE) ---- */
static int16_t k3a_holds_x[256], k3a_holds_y[256];
static uint8_t k3a_frames[2][256];

/* ---- kind $23: by part - 1 the children's x ($D06E) and the +$07 they
   give their kind $6D ($D076) ---- */
static uint16_t k23_xs[256];
static uint8_t k23_next_byte07s[256];

/* ---- kind $8D: its picture list ($890B) ---- */
static DataRef k8d_picture_list;

/* ---- kind $41: its probe list ($D29F); by +$07 bits 1-2 the maker's
   pause ($D2A7); by bits 3-4 the timed maker's spawn point ($D2AE) ---- */
static DataRef k41_probe_list;
static uint8_t k41_pauses[256], k41_spawns_at[256];

/* ---- kind $3D: by +$07 the records needed ($D296); the bob's moves
   ($D286, 4 bytes an entry: a word, then its high byte and a pad) ---- */
static uint8_t k3d_records[256];
static int16_t k3d_bob_steps[256];

/* ---- kind $68 (the traces read $D50D-$D65C in bank $80): by +$07 the
   ways ($D50D), the move lists' starts ($D517), the first blocks ($D5C7, 4
   bytes: x, y), the leg blocks ($D5E7) and the waits ($D5EF); the pose by
   shape ($D515); the pauses ($D655); the moves (6 bytes each from $D51F,
   by byte offset: a 24-bit x speed, then y); the directions ($D62F); the
   spots ($D61F, by byte offset: x, y) ---- */
static uint8_t k68_way_counts[256], k68_poses[256], k68_leg_block_counts[256], k68_pauses[256];
static uint8_t k68_move_lists[256], k68_moves_at[256];
static uint16_t k68_start_waits[256], k68_blocks_x[256], k68_blocks_y[256], k68_dir_words[256];
static uint32_t k68_moves_x[256], k68_moves_y[256];
static int16_t k68_spots_x[256], k68_spots_y[256];

/* its boxes ($D5FF): words by the box's byte offset plus 2 * n; a byte
   offset and n each up to 255 reach word 765 */
#define K68_BOX_WORDS (255 + 2 * 255 + 1)
static int16_t k68_box_words[K68_BOX_WORDS];

/* its block steps ($D5A3): by alternation a word, the offset from $D5A3 of
   that alternation's steps, 4 bytes each (x, y words), by pick. The
   alternations its records hold (0 and 1) are decoded; another reads the
   table as the original did */
#define K68_ALTS 2
static int16_t k68_block_steps[K68_ALTS][2][256];

static int16_t k68_block_step_read(uint8_t alt, uint8_t pick, unsigned y)
{
    return (int16_t)at16((uint16_t)(0xD5A3 + 2u * y + 4u * pick + at16((uint16_t)(0xD5A3 + 2u * alt))));
}

/* its tiles ($D633): by shape the first pick's index, then the tile list
   by index (a byte, wrapping), [0] the tile and [1] the one 16 pixels
   below */
static uint8_t k68_tile_firsts[256];
static uint16_t k68_tiles[2][256];

/* ---- kinds $7E, $7F: the circlers' first angles ($D828); kind $7F's
   probe list ($D832) ---- */
static uint16_t k7e_first_angles[256];
static DataRef k7f_probe_list;

/* ---- kind $90: its probe offsets ($CF8F); by +$07 its steps ($D878),
   its preset ($D875), its flights a step ($D87B) ---- */
static DataRef k90_probe_list;
static uint8_t k90_step_counts[256], k90_presets[256], k90_flight_counts[256];

void kinds_c_tables_decode(void)
{
    for (unsigned i = 0; i < 256; i++) {
        k2b_directions[i] = at8((uint16_t)(0xD0B6 + i));
        k2b_walk_anims[i] = at8((uint16_t)(0xD0BE + i));
        k2b_turn_anims[i] = at8((uint16_t)(0xD0C6 + i));
        k2b_flips[i] = at8((uint16_t)(0xD0CE + i));
        k2b_points_x[0][i] = at16((uint16_t)(0xD0D6 + 4u * i));
        k2b_points_y[0][i] = at16((uint16_t)(0xD0D6 + 4u * i + 2));
        k2b_points_x[1][i] = at16((uint16_t)(0xD0F6 + 4u * i));
        k2b_points_y[1][i] = at16((uint16_t)(0xD0F6 + 4u * i + 2));
        k2b_legs[i] = at8((uint16_t)(0xD11A + i));
        k2b_ranges[i] = at8((uint16_t)(0xD11E + i));

        k33_frames[i] = at8((uint16_t)(0xD199 + i));
        k33_upload_tiles[i] = at16((uint16_t)(0xD1AA + i));
        k33_upload_froms[i] = at16((uint16_t)(0xD1AA + i + 2));
        k33_upload_byte_counts[i] = at16((uint16_t)(0xD1AA + i + 4));

        k2d_reaches_from[i] = at16((uint16_t)(0xD122 + i));
        k2d_reaches[i] = at16((uint16_t)(0xD124 + i));
        k2d_throws_frames[i] = at8((uint16_t)(0xD130 + i));
        k2d_throws_leave[i] = at8((uint16_t)(0xD133 + i));
        k2d_second_arcs[i] = at8((uint16_t)(0xD136 + i));
        k2d_copy_poses[i] = at8((uint16_t)(0xD12A + i));

        k4f_opened_bits[i] = at8((uint16_t)(0xD366 + i));
        k59_lamps_x[i] = at16((uint16_t)(0xD3D0 + i));
        k59_lamps_y[i] = at16((uint16_t)(0xD3D2 + i));
        k63_reaches_y[i] = at16((uint16_t)(0xD4ED + i));
        k63_aims_near[i] = at8((uint16_t)(0xD4F7 + i));
        k63_aims_mid[i] = at8((uint16_t)(0xD4F8 + i));
        k83_delays[i] = at8((uint16_t)(0xD83A + i));
        k83_top_speeds[i] = at8((uint16_t)(0xD83D + i));
        k83_presets[i] = at8((uint16_t)(0xD840 + i));

        k3a_holds_x[i] = (int16_t)at16((uint16_t)(0xD1FE + 2u * i));
        k3a_holds_y[i] = (int16_t)at16((uint16_t)(0xD210 + 2u * i));
        k3a_frames[0][i] = at8((uint16_t)(0xD1DE + i));
        k3a_frames[1][i] = at8((uint16_t)(0xD1EE + i));
        k23_xs[i] = at16((uint16_t)(0xD06E + 2u * i));
        k23_next_byte07s[i] = at8((uint16_t)(0xD076 + i));
        k41_pauses[i] = at8((uint16_t)(0xD2A7 + i));
        k41_spawns_at[i] = at8((uint16_t)(0xD2AE + i));
        k3d_records[i] = at8((uint16_t)(0xD296 + i));
        k3d_bob_steps[i] = (int16_t)at16((uint16_t)(0xD286 + 4u * i));

        k68_way_counts[i] = at8((uint16_t)(0xD50D + i));
        k68_poses[i] = at8((uint16_t)(0xD515 + i));
        k68_start_waits[i] = at16((uint16_t)(0xD5EF + 2u * i));
        k68_blocks_x[i] = at16((uint16_t)(0xD5C7 + 4u * i));
        k68_blocks_y[i] = at16((uint16_t)(0xD5C9 + 4u * i));
        k68_leg_block_counts[i] = at8((uint16_t)(0xD5E7 + i));
        k68_pauses[i] = at8((uint16_t)(0xD655 + i));
        k68_move_lists[i] = at8((uint16_t)(0xD517 + i));
        k68_moves_at[i] = at8((uint16_t)(0xD51F + i));
        k68_moves_x[i] = (uint32_t)at8((uint16_t)(0xD51F + i)) | (uint32_t)at8((uint16_t)(0xD520 + i)) << 8
                       | (uint32_t)at8((uint16_t)(0xD521 + i)) << 16;
        k68_moves_y[i] = (uint32_t)at8((uint16_t)(0xD522 + i)) | (uint32_t)at8((uint16_t)(0xD523 + i)) << 8
                       | (uint32_t)at8((uint16_t)(0xD524 + i)) << 16;
        k68_spots_x[i] = (int16_t)at16((uint16_t)(0xD61F + i));
        k68_spots_y[i] = (int16_t)at16((uint16_t)(0xD621 + i));
        k68_dir_words[i] = at16((uint16_t)(0xD62F + i));
        k68_tile_firsts[i] = at8((uint16_t)(0xD633 + i));
        k68_tiles[0][i] = at16((uint16_t)(0xD633 + i));
        k68_tiles[1][i] = at16((uint16_t)(0xD633 + 2 + i));
        for (unsigned alt = 0; alt < K68_ALTS; alt++) {
            k68_block_steps[alt][0][i] = k68_block_step_read((uint8_t)alt, (uint8_t)i, 0);
            k68_block_steps[alt][1][i] = k68_block_step_read((uint8_t)alt, (uint8_t)i, 1);
        }

        k7e_first_angles[i] = at16((uint16_t)(0xD828 + 2u * i));
        k90_step_counts[i] = at8((uint16_t)(0xD878 + i));
        k90_presets[i] = at8((uint16_t)(0xD875 + i));
        k90_flight_counts[i] = at8((uint16_t)(0xD87B + i));
    }
    for (unsigned w = 0; w < K68_BOX_WORDS; w++)
        k68_box_words[w] = (int16_t)at16((uint16_t)(0xD5FF + w));
    k2b_partner_half_word = at16(0xD2E3);
    k2b_partner_span_word = at16(0xD2E5);
    k2b_probe_list = ref(0xD116);
    k2d_picture_list = ref(0x8911);
    k2f_probe_list = ref(0xD16E);
    k63_probe_list = ref(0xD4E5);
    k63_picture_list = ref(0x891D);
    k6b_probe_list = ref(0xD663);
    k83_probe_list = ref(0xD836);
    k8d_picture_list = ref(0x890B);
    k41_probe_list = ref(0xD29F);
    k7f_probe_list = ref(0xD832);
    k90_probe_list = ref(0xCF8F);
}

uint8_t k2b_direction(uint8_t way) { return k2b_directions[way]; }
uint8_t k2b_walk_anim(uint8_t way) { return k2b_walk_anims[way]; }
uint8_t k2b_turn_anim(uint8_t way) { return k2b_turn_anims[way]; }
uint8_t k2b_flip(uint8_t way) { return k2b_flips[way]; }
uint16_t k2b_point_x(uint8_t way, int on_surface) { return k2b_points_x[on_surface != 0][way]; }
uint16_t k2b_point_y(uint8_t way, int on_surface) { return k2b_points_y[on_surface != 0][way]; }
DataRef k2b_probes(void) { return k2b_probe_list; }
uint8_t k2b_leg(uint8_t n) { return k2b_legs[n]; }
uint8_t k2b_range(uint8_t n) { return k2b_ranges[n]; }
uint16_t k2b_partner_half(void) { return k2b_partner_half_word; }
uint16_t k2b_partner_span(void) { return k2b_partner_span_word; }

uint8_t k33_frame(uint8_t n) { return k33_frames[n]; }
uint16_t k33_upload_tile(uint8_t at) { return k33_upload_tiles[at]; }
uint16_t k33_upload_from(uint8_t at) { return k33_upload_froms[at]; }
uint16_t k33_upload_bytes(uint8_t at) { return k33_upload_byte_counts[at]; }

uint16_t k2d_reach_from(uint8_t at) { return k2d_reaches_from[at]; }
uint16_t k2d_reach(uint8_t at) { return k2d_reaches[at]; }
uint8_t k2d_throw_frames(uint8_t variant) { return k2d_throws_frames[variant]; }
uint8_t k2d_throw_leaves(uint8_t variant) { return k2d_throws_leave[variant]; }
uint8_t k2d_second_arc(uint8_t arc) { return k2d_second_arcs[arc]; }
uint8_t k2d_copy_pose(uint8_t arc) { return k2d_copy_poses[arc]; }
DataRef k2d_pictures(void) { return k2d_picture_list; }

DataRef k2f_probes(void) { return k2f_probe_list; }

uint8_t k4f_opened_bit(uint8_t n) { return k4f_opened_bits[n]; }

uint16_t k59_lamp_x(uint8_t at) { return k59_lamps_x[at]; }
uint16_t k59_lamp_y(uint8_t at) { return k59_lamps_y[at]; }

DataRef k63_probes(void) { return k63_probe_list; }
DataRef k63_pictures(void) { return k63_picture_list; }
uint16_t k63_reach_y(uint8_t at) { return k63_reaches_y[at]; }
uint8_t k63_aim_near(uint8_t at) { return k63_aims_near[at]; }
uint8_t k63_aim_mid(uint8_t at) { return k63_aims_mid[at]; }

DataRef k6b_probes(void) { return k6b_probe_list; }

DataRef k83_probes(void) { return k83_probe_list; }
uint8_t k83_delay(uint8_t variant) { return k83_delays[variant]; }
uint8_t k83_top_speed(uint8_t variant) { return k83_top_speeds[variant]; }
uint8_t k83_preset(uint8_t variant) { return k83_presets[variant]; }

int16_t k3a_hold_x(uint8_t picture) { return k3a_holds_x[picture]; }
int16_t k3a_hold_y(uint8_t picture) { return k3a_holds_y[picture]; }
uint8_t k3a_frame(uint8_t frame, int facing_left) { return k3a_frames[facing_left != 0][frame]; }

uint16_t k23_x(uint8_t part) { return k23_xs[part]; }
uint8_t k23_next_byte07(uint8_t part) { return k23_next_byte07s[part]; }

DataRef k8d_pictures(void) { return k8d_picture_list; }

DataRef k41_probes(void) { return k41_probe_list; }
uint8_t k41_pause(uint8_t n) { return k41_pauses[n]; }
uint8_t k41_spawn_at(uint8_t n) { return k41_spawns_at[n]; }

uint8_t k3d_records_needed(uint8_t set) { return k3d_records[set]; }
int16_t k3d_bob_step(uint8_t entry) { return k3d_bob_steps[entry]; }

uint8_t k68_ways(uint8_t variant) { return k68_way_counts[variant]; }
uint8_t k68_pose(uint8_t shape) { return k68_poses[shape]; }
uint16_t k68_start_wait(uint8_t variant) { return k68_start_waits[variant]; }
uint16_t k68_block_x(uint8_t variant) { return k68_blocks_x[variant]; }
uint16_t k68_block_y(uint8_t variant) { return k68_blocks_y[variant]; }
uint8_t k68_leg_blocks(uint8_t variant) { return k68_leg_block_counts[variant]; }
uint8_t k68_pause(uint8_t back) { return k68_pauses[back]; }
uint8_t k68_move_list(uint8_t variant) { return k68_move_lists[variant]; }
uint8_t k68_move_at(uint8_t pick) { return k68_moves_at[pick]; }
uint32_t k68_move_x(uint8_t at) { return k68_moves_x[at]; }
uint32_t k68_move_y(uint8_t at) { return k68_moves_y[at]; }

int16_t k68_block_step_x(uint8_t alt, uint8_t pick)
{
    return alt < K68_ALTS ? k68_block_steps[alt][0][pick] : k68_block_step_read(alt, pick, 0);
}

int16_t k68_block_step_y(uint8_t alt, uint8_t pick)
{
    return alt < K68_ALTS ? k68_block_steps[alt][1][pick] : k68_block_step_read(alt, pick, 1);
}

uint16_t k68_tile(uint8_t shape, uint8_t pick, int second)
{
    return k68_tiles[second != 0][(uint8_t)(pick + k68_tile_firsts[shape])];
}

int16_t k68_spot_x(uint8_t at) { return k68_spots_x[at]; }
int16_t k68_spot_y(uint8_t at) { return k68_spots_y[at]; }
int16_t k68_box(uint8_t at, uint8_t n) { return k68_box_words[at + 2u * n]; }
uint16_t k68_dirs(uint8_t at) { return k68_dir_words[at]; }

uint16_t k7e_first_angle(uint8_t n) { return k7e_first_angles[n]; }
DataRef k7f_probes(void) { return k7f_probe_list; }

DataRef k90_probes(void) { return k90_probe_list; }
uint8_t k90_steps(uint8_t slot) { return k90_step_counts[slot]; }
uint8_t k90_preset(uint8_t slot) { return k90_presets[slot]; }
uint8_t k90_flights(uint8_t slot) { return k90_flight_counts[slot]; }
