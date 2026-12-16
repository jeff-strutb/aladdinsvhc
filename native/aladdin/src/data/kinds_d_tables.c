/*
 * kinds_d_tables.c: the tables kinds session D's actor kinds read
 * (kinds_d_tables.h), decoded once from the cartridge (kinds_d_tables_decode,
 * at data_load). All of them are in bank $80, the data bank each routine
 * runs with (the record's comments).
 *
 * A table the game indexes with a byte is decoded for every value a byte can
 * hold, so an index past the table's real entries gives the bytes that
 * follow it, as the original read them.
 */
#include "data/kinds_d_tables.h"
#include "data/data_internal.h"

static uint8_t at8(uint16_t addr) { return cart8(cart_offset(0x80, addr)); }
static uint16_t at16(uint16_t addr) { return cart16(cart_offset(0x80, addr)); }
static DataRef ref(uint16_t addr)
{
    DataRef r;

    r.at = cart_offset(0x80, addr);
    return r;
}

/* the probe and picture lists the kinds store in their records */
static DataRef k30_probe_list, k20_probe_list, k20_picture_list, k5c_picture_list, k87_probe_list, k87_child_probe_list,
    k08_probe_list, k08_picture_list, k53_probe_list, k69_probe_list, ka5_probe_list;

/* kind $30: the progress sequences' bits (01 02 04 08 10 20) and the spawn points' first drops ($27 $72 $73) */
static uint8_t k30_mark_bits[256], k30_fall_motions[256];

/* kind $20: by facing times 2 plus an entry's offset, the x of its point ahead (entry 0 11 and -11, entry 4 7 and -7) */
static int16_t k20_ahead[256];

/* kind $5C: its three paths' places, and on each path, by a point's byte offset (4 bytes a point), the point's x, the
   kind of the child made there and whether it ends the path (its first byte $FF); then its speed limit and step by
   distance */
#define K5C_PATHS 3
static uint16_t k5c_paths[256];
static struct {
    uint16_t x[256];
    uint8_t kind[256];
    bool end[256];
} k5c_points[K5C_PATHS];
static uint16_t k5c_speed_limits[256];
static uint8_t k5c_speed_steps[256];

/* kind $5D: each path's heights' offset, and the heights by offset */
static uint8_t k5d_heights_offsets[256];
static uint16_t k5d_heights[256];

/* kind $87: its shake's move across by step (1, 2, -2) and its children's waits (0, 6, 12, 6, 12 for 1-5) */
static int16_t k87_shake[256];
static uint8_t k87_child_waits[256];

/* kind $08: its look ahead's x and y offsets and its jump's motion preset (read in bank $80: the same offsets in
   bank $A5 are not these tables, its speeds and points there make no sense) */
static uint16_t k08_steps_x[256], k08_steps_y[256];
static uint8_t k08_jump_motions[256];

/* kind $A4: way 2's shake (2, 2, 1, 1, 0, -1, -1, -2, -2 for entries 0-8) */
static uint16_t ka4_shakes[256];

/* kind $53: where it is held by its holder's frame */
static int16_t k53_held_xs[256], k53_held_ys[256];

/* kind $6A: its spawners' pauses */
static uint8_t k6a_pauses[256];

/* kind $A7: its places by $07 */
static uint16_t ka7_places_x[256], ka7_places_y[256];

/* kind $A5: the column's x and the pieces' heights */
static uint16_t ka5_places_x[256];
static uint8_t ka5_heights[256];

/* kind $47: the platform's boxes, its course's turn zones, its dip's two rates and its two directions' steps */
#define K47_ZONES 256
#define K47_WAYS 2
static PlatformBox k47_boxes[256];
static unsigned k47_zone_count;
static uint16_t k47_zones_from[K47_ZONES], k47_zones_to[K47_ZONES];
static uint32_t k47_dip_rates[K47_WAYS];
static uint8_t k47_steps_x[K47_WAYS][3], k47_steps_y[K47_WAYS][3];

static uint16_t k5c_path_x_at(uint16_t path, uint8_t at) { return at16((uint16_t)(path + at)); }
static uint8_t k5c_path_kind_at(uint16_t path, uint8_t at) { return at8((uint16_t)(path + at + 2u)); }
static bool k5c_path_end_at(uint16_t path, uint8_t at) { return at8((uint16_t)(path + at)) == 0xFF; }

static uint16_t k47_turn_from_at(unsigned zone) { return at16((uint16_t)(0xD2F8 + 6 * zone)); }
static uint16_t k47_turn_to_at(unsigned zone) { return at16((uint16_t)(0xD2FA + 6 * zone)); }

static uint32_t k47_dip_rate_at(unsigned rising)
{
    uint16_t at = (uint16_t)(0xD2ED + 3 * rising);

    return (uint32_t)at8(at) | (uint32_t)at8((uint16_t)(at + 1)) << 8 | (uint32_t)at8((uint16_t)(at + 2)) << 16;
}

static void k47_course_step_at(unsigned direction, uint8_t x[3], uint8_t y[3])
{
    uint16_t at = (uint16_t)(0xD304 + 8 * direction);

    for (unsigned i = 0; i < 3; i++) {
        x[i] = at8((uint16_t)(at + i));
        y[i] = at8((uint16_t)(at + 3 + i));
    }
}

void kinds_d_tables_decode(void)
{
    k30_probe_list = ref(0xD17A);
    k20_probe_list = ref(0xD05A);
    k20_picture_list = ref(0x890F);
    k5c_picture_list = ref(0x890B);
    k87_probe_list = ref(0xD852);
    k87_child_probe_list = ref(0xD856);
    k08_probe_list = ref(0xCF8F);
    k08_picture_list = ref(0x8909);
    k53_probe_list = ref(0xD38C);
    k69_probe_list = ref(0xD657);
    ka5_probe_list = ref(0xD984);

    for (unsigned i = 0; i < 256; i++) {
        PlatformBox b;
        uint16_t box = (uint16_t)(0xD2D9 + i);

        k30_mark_bits[i] = at8((uint16_t)(0xD182 + i));
        k30_fall_motions[i] = at8((uint16_t)(0xD188 + i));
        k20_ahead[i] = (int16_t)at16((uint16_t)(0xD062 + i));
        k5c_paths[i] = at16((uint16_t)(0xD428 + 2u * i));
        k5c_speed_limits[i] = at16((uint16_t)(0xD408 + i));
        k5c_speed_steps[i] = at8((uint16_t)(0xD408 + i + 2u));
        k5d_heights_offsets[i] = at8((uint16_t)(0xD4A8 + i));
        k5d_heights[i] = at16((uint16_t)(0xD4A8 + i));
        k87_shake[i] = (int16_t)at16((uint16_t)(0xD84C + at8((uint16_t)(0xD843 + i))));
        k87_child_waits[i] = at8((uint16_t)(0xD859 + i));
        k08_steps_x[i] = at16((uint16_t)(0xCFF4 + i));
        k08_steps_y[i] = at16((uint16_t)(0xD010 + i));
        k08_jump_motions[i] = at8((uint16_t)(0xD054 + i));
        ka4_shakes[i] = at16((uint16_t)(0xD972 + 2u * i));
        k53_held_xs[i] = (int16_t)at16((uint16_t)(0xD394 + 4u * i));
        k53_held_ys[i] = (int16_t)at16((uint16_t)(0xD396 + 4u * i));
        k6a_pauses[i] = at8((uint16_t)(0xD65B + i));
        ka7_places_x[i] = at16((uint16_t)(0xD99E + 4u * i));
        ka7_places_y[i] = at16((uint16_t)(0xD9A0 + 4u * i));
        ka5_places_x[i] = at16((uint16_t)(0xD988 + 2u * i));
        ka5_heights[i] = at8((uint16_t)(0xD98E + i));
        b.x_off = at16(box);
        b.width = at16((uint16_t)(box + 2));
        b.y_off = at16((uint16_t)(box + 4));
        b.height = at16((uint16_t)(box + 6));
        b.top_off = at16((uint16_t)(box + 8));
        k47_boxes[i] = b;
    }
    for (unsigned p = 0; p < K5C_PATHS; p++)
        for (unsigned i = 0; i < 256; i++) {
            k5c_points[p].x[i] = k5c_path_x_at(k5c_paths[p], (uint8_t)i);
            k5c_points[p].kind[i] = k5c_path_kind_at(k5c_paths[p], (uint8_t)i);
            k5c_points[p].end[i] = k5c_path_end_at(k5c_paths[p], (uint8_t)i);
        }
    k47_zone_count = at8(0xD2F7);
    for (unsigned z = 0; z < K47_ZONES; z++) {
        k47_zones_from[z] = k47_turn_from_at(z);
        k47_zones_to[z] = k47_turn_to_at(z);
    }
    for (unsigned w = 0; w < K47_WAYS; w++) {
        k47_dip_rates[w] = k47_dip_rate_at(w);
        k47_course_step_at(w, k47_steps_x[w], k47_steps_y[w]);
    }
}

/* ---- kind $30 (83:B684 Kind30Start) ---- */

DataRef k30_probes(void) { return k30_probe_list; }
uint8_t k30_level_mark_bit(uint8_t sequence) { return k30_mark_bits[sequence]; }
uint8_t k30_fall_motion(uint8_t spawn_at) { return k30_fall_motions[spawn_at]; }

/* ---- kind $20 (83:97AF Kind20Start, 83:9A15 ActorMapAtOffset) ---- */

DataRef k20_probes(void) { return k20_probe_list; }
DataRef k20_pictures(void) { return k20_picture_list; }
int16_t k20_ahead_x(uint8_t at) { return k20_ahead[at]; }

/* ---- kind $5C (83:E000 Kind5CStart, 83:E13F Kind5CSpeedPick) ---- */

DataRef k5c_pictures(void) { return k5c_picture_list; }
uint16_t k5c_path(uint8_t n) { return k5c_paths[n]; }

/* the path a record holds: one of the three decoded, or (no caller makes one) -1 */
static int k5c_path_index(uint16_t path)
{
    for (int p = 0; p < K5C_PATHS; p++)
        if (k5c_paths[p] == path)
            return p;
    return -1;
}

uint16_t k5c_path_x(uint16_t path, uint8_t at)
{
    int p = k5c_path_index(path);

    return p >= 0 ? k5c_points[p].x[at] : k5c_path_x_at(path, at);
}

uint8_t k5c_path_kind(uint16_t path, uint8_t at)
{
    int p = k5c_path_index(path);

    return p >= 0 ? k5c_points[p].kind[at] : k5c_path_kind_at(path, at);
}

bool k5c_path_end(uint16_t path, uint8_t at)
{
    int p = k5c_path_index(path);

    return p >= 0 ? k5c_points[p].end[at] : k5c_path_end_at(path, at);
}

uint16_t k5c_speed_limit(uint8_t at) { return k5c_speed_limits[at]; }
uint8_t k5c_speed_step(uint8_t at) { return k5c_speed_steps[at]; }

/* ---- kind $5D (83:E3CB Kind5DRise) ---- */

uint8_t k5d_heights_at(uint8_t path) { return k5d_heights_offsets[path]; }
uint16_t k5d_height(uint8_t at) { return k5d_heights[at]; }

/* ---- kind $87 (83:F77F Kind87Start) ---- */

DataRef k87_probes(void) { return k87_probe_list; }
DataRef k87_child_probes(void) { return k87_child_probe_list; }
int16_t k87_shake_x(uint8_t step) { return k87_shake[step]; }
uint8_t k87_child_wait(uint8_t n) { return k87_child_waits[n]; }

/* ---- kind $08 (A5:E515 GuardStart, A5:EAE6 GuardStepAhead, A5:F19D GuardLedgeJump) ---- */

DataRef k08_probes(void) { return k08_probe_list; }
DataRef k08_pictures(void) { return k08_picture_list; }
uint16_t k08_step_x(uint8_t at) { return k08_steps_x[at]; }
uint16_t k08_step_y(uint8_t at) { return k08_steps_y[at]; }
uint8_t k08_jump_motion(uint8_t left) { return k08_jump_motions[left]; }

/* ---- kind $A4 (84:AA24 KindA4Start) ---- */

uint16_t ka4_shake(uint8_t entry) { return ka4_shakes[entry]; }

/* ---- kind $53 (83:D566 Kind53Held) ---- */

DataRef k53_probes(void) { return k53_probe_list; }
int16_t k53_held_x(uint8_t frame) { return k53_held_xs[frame]; }
int16_t k53_held_y(uint8_t frame) { return k53_held_ys[frame]; }

/* ---- kind $6A (83:EB5E Kind6AStart) ---- */

uint8_t k6a_pause(uint8_t spawner) { return k6a_pauses[spawner]; }

/* ---- kind $69 (83:E9F7 Kind69Start) ---- */

DataRef k69_probes(void) { return k69_probe_list; }

/* ---- kind $A7 (84:AC66 KindA7Start) ---- */

uint16_t ka7_place_x(uint8_t v07) { return ka7_places_x[v07]; }
uint16_t ka7_place_y(uint8_t v07) { return ka7_places_y[v07]; }

/* ---- kind $A5 (84:AB9C KindA5Start) ---- */

DataRef ka5_probes(void) { return ka5_probe_list; }
uint16_t ka5_place_x(uint8_t n) { return ka5_places_x[n]; }
uint8_t ka5_height(uint8_t n) { return ka5_heights[n]; }

/* ---- kind $47 (83:C96E PlatformCourseStart and its pieces). A zone, rate or
   direction past the decoded ones (no caller asks for one) is read as the
   original read it. ---- */

PlatformBox k47_box(uint8_t box) { return k47_boxes[box]; }
unsigned k47_turn_zones(void) { return k47_zone_count; }
uint16_t k47_turn_from(unsigned zone) { return zone < K47_ZONES ? k47_zones_from[zone] : k47_turn_from_at(zone); }
uint16_t k47_turn_to(unsigned zone) { return zone < K47_ZONES ? k47_zones_to[zone] : k47_turn_to_at(zone); }
uint32_t k47_dip_rate(unsigned rising) { return rising < K47_WAYS ? k47_dip_rates[rising] : k47_dip_rate_at(rising); }

void k47_course_step(unsigned direction, uint8_t x[3], uint8_t y[3])
{
    if (direction >= K47_WAYS) {
        k47_course_step_at(direction, x, y);
        return;
    }
    for (unsigned i = 0; i < 3; i++) {
        x[i] = k47_steps_x[direction][i];
        y[i] = k47_steps_y[direction][i];
    }
}
