/*
 * actor_a_tables.c: the tables the actors' shared routines read
 * (actor_a_tables.h), decoded once at load (actor_a_tables_decode).
 *
 * Almost all of them are bank $80's, read in the data bank the actor code
 * runs with. A reader's argument is the original's index (an entry number
 * or a byte offset into the table); every value a byte can hold is decoded,
 * so an index past a table's end gives the bytes after it, as the
 * original's read did.
 */
#include "data/actor_a_tables.h"
#include "data/data_internal.h"
#include "video/view.h"

static uint8_t at8(uint8_t bank, uint16_t addr) { return cart8(cart_offset(bank, addr)); }
static uint16_t at16(uint8_t bank, uint16_t addr) { return cart16(cart_offset(bank, addr)); }

/* three bytes as the original read them, each address wrapping in its bank */
static uint32_t at24(uint8_t bank, uint16_t addr)
{
    return (uint32_t)at8(bank, addr) | (uint32_t)at8(bank, (uint16_t)(addr + 1)) << 8
           | (uint32_t)at8(bank, (uint16_t)(addr + 2)) << 16;
}

/* ---- boxes and directions: the range boxes ($80:CE73, 8 bytes a box),
   the kinds' hit boxes ($80:C29A, by kind), the player-proximity boxes and
   spans ($80:BC43, $80:BC7B, $80:BC85), the boxes in front of an actor
   ($80:BC8F), the direction by band and by step ($80:BBE3, $80:BC03), the
   second pool's boxes ($80:C580), the zones ($80:BDA6), the ring's steps
   ($80:D36E) and the solid actors' boxes ($80:BD66) ---- */
static ViewBox range_boxes[256];
static HitBox hit_boxes[256], near_boxes[256], second_pool_boxes[256], solid_boxes[256];
static uint16_t near_spans_x[256], near_spans_y[256];
static FrontBox front_boxes[256];
static uint8_t directions_by_band[256], directions_by_step[256];
static Zone zones[256];
static RingStep ring_steps[256];

/* ---- the child sorts FlagDropMaybe and FlagDropAlways pick by chance
   ($80:D31E and $80:D33E, 32 bytes each) ---- */
static uint8_t drop_sorts_maybe[32], drop_sorts_always[32];

/* ---- steps by frame or facing: ActorYByFrame47's ($80:D1CE), 5 pixels
   ahead ($80:D176), ActorYByFrame's ($80:D673) ---- */
static uint16_t frame_y_steps[256], aheads_5[256], frame_y_steps_83[256];

/* ---- A5:EA93 ActorSpeedXFromA5, A5:EAA3 ActorSpeedYFromA5 (written by
   n5-kinds-d for the demo's guard; the guard runs them with the data bank
   $80: at $A5 the same offsets are other data): $80:CFB7, $80:CFCF ---- */
static uint32_t a5_speeds_x[256], a5_speeds_y[256];

/* ---- the spots A5:EB1E ActorPlaceAtSpot puts an actor at ($80:D02C) ---- */
static uint16_t a5_spots_x[256], a5_spots_y[256];

/* ---- the reach and hop tables of 83:FCA5 and 83:FD2C: the traces read
   $80:D9B0-D9B4 and $80:D9BF-D9E7 as data; the same offsets in banks $81
   and $83 are code ---- */
static ReachEntry reach_entries[256];
static HopEntry hop_entries[256];

/* ---- 84:8F3C ActorClampAboveFloor's clearance ($80:D7C4) ---- */
static uint16_t floor_clearance_word;

/* ---- 81:A73D ActorMoveAlong's direction table: the six vector tables of
   bank $82 (as the record names it), from vector $01B6. Directions 0 to
   DIRECTIONS - 1 lie in the tables and are decoded; one past them (no
   caller has one) reads on into the next table's bytes, as the original's
   did ---- */
#define DIRECTION_FIRST 0x01B6
#define DIRECTIONS (0x409 - DIRECTION_FIRST)
static DirectionStep direction_steps[DIRECTIONS];

static DirectionStep direction_step_read(uint16_t direction)
{
    DirectionStep s;
    uint16_t at = (uint16_t)(direction + DIRECTION_FIRST);

    s.x[0] = at8(0x82, (uint16_t)(0xC000 + at));
    s.x[1] = at8(0x82, (uint16_t)(0xC409 + at));
    s.x[2] = at8(0x82, (uint16_t)(0xC812 + at));
    s.y[0] = at8(0x82, (uint16_t)(0xCC1B + at));
    s.y[1] = at8(0x82, (uint16_t)(0xD024 + at));
    s.y[2] = at8(0x82, (uint16_t)(0xD42D + at));
    return s;
}

/* ---- the by-$40 tables (84:8A48 ActorAnimBy40, 84:8D8F ActorStartBy40) and 84:8CD2's: read in
   the data bank $80 the actor code runs with (the traces read $80:D714-D723, $80:D6EB-D70A,
   $80:D70B-D713 and $80:D6B9-D6BA as data; the same bytes in $81 and $83 are code, and
   $84:D6EB-D70A are never read) ---- */
static uint8_t anims_by_40[256], start_by_40_bytes[256], parities[256];
static uint16_t start_by_40_words[256];

/* ---- probe lists: the shots' ($80:C9FF), kind $3C's ($80:D282, which the
   map's tests read in the data bank $80) and kind $7D's ($80:D820) ---- */
static DataRef shot_probe_list, k3c_probe_list, k7d_probe_list;

/* ---- kinds $7D, $88, $89: read in the data bank $80 the actor loop leaves (the traces read all of these at $80:; the
   record's comments say DB = $84, as for kinds $95 and $96): kind $7D's heights ($80:D7D2), the risers' steps up and
   down ($80:D7BE, $80:D7C1), kind $89's priority by side ($80:D7C8) ---- */
static uint16_t k7d_heights[256];
static uint8_t risers_up[256], risers_down[256], k89_priorities[256];

/* ---- the grabber's shake (83:C763): by step an offset ($80:D2CA) to its
   word ($80:D2D3 on); the traces read both as data ---- */
static int16_t grabber_shakes[256];

/* ---- kind $6E (83:F049): the traces read these in the data bank $80: its
   spawns ($80:D687), motions ($80:D69C), pairs ($80:D69F), frames
   ($80:D67B) and touch offsets ($80:D6AB) ---- */
static K6ESpawn k6e_spawns[256];
static uint8_t k6e_motions[256], k6e_pairs[256], k6e_frames[256];
static uint16_t k6e_touch_dxs[256];

/* ---- kinds $7C and $A3 (84:9044, 84:8349): the traces read $80:D7CA-D7D1 and $80:D507-D50C as data: the
   backdrop's step by facing (two words), kind $A3's animation and step by +$07 ---- */
static uint32_t backdrop_steps[2];
static uint8_t ka3_anims[256];
static int16_t ka3_steps[256];

void actor_a_tables_decode(void)
{
    for (unsigned at = 0; at < 256; at++) {
        ViewBox v;
        HitBox h;
        FrontBox f;
        Zone z;
        RingStep r;
        ReachEntry e;
        HopEntry p;
        K6ESpawn k;

        v.x_off = at16(0x80, (uint16_t)(0xCE73 + at));
        v.x_span = at16(0x80, (uint16_t)(0xCE75 + at));
        v.y_off = at16(0x80, (uint16_t)(0xCE77 + at));
        v.y_span = at16(0x80, (uint16_t)(0xCE79 + at));
        range_boxes[at] = v;
        h.half_w = at16(0x80, (uint16_t)(0xC29A + 4u * at));
        h.half_h = at16(0x80, (uint16_t)(0xC29C + 4u * at));
        hit_boxes[at] = h;
        h.half_w = at16(0x80, (uint16_t)(0xBC43 + at));
        h.half_h = at16(0x80, (uint16_t)(0xBC45 + at));
        near_boxes[at] = h;
        near_spans_x[at] = at16(0x80, (uint16_t)(0xBC7B + at));
        near_spans_y[at] = at16(0x80, (uint16_t)(0xBC85 + at));
        f.half_h = at16(0x80, (uint16_t)(0xBC8F + at));
        f.off_right = at16(0x80, (uint16_t)(0xBC91 + at));
        f.off_left = at16(0x80, (uint16_t)(0xBC93 + at));
        front_boxes[at] = f;
        directions_by_band[at] = at8(0x80, (uint16_t)(0xBBE3 + at));
        directions_by_step[at] = at8(0x80, (uint16_t)(0xBC03 + at));
        h.half_w = at16(0x80, (uint16_t)(0xC580 + 4u * at));
        h.half_h = at16(0x80, (uint16_t)(0xC582 + 4u * at));
        second_pool_boxes[at] = h;
        z.half_w = at8(0x80, (uint16_t)(0xBDA6 + at));
        z.half_h = at8(0x80, (uint16_t)(0xBDA7 + at));
        z.ahead = (int8_t)at8(0x80, (uint16_t)(0xBDA8 + at));
        z.down = (int8_t)at8(0x80, (uint16_t)(0xBDA9 + at));
        zones[at] = z;
        r.dx = at16(0x80, (uint16_t)(0xD36E + at));
        r.dy = at16(0x80, (uint16_t)(0xD370 + at));
        ring_steps[at] = r;
        h.half_w = at16(0x80, (uint16_t)(0xBD66 + at));
        h.half_h = at16(0x80, (uint16_t)(0xBD68 + at));
        solid_boxes[at] = h;

        frame_y_steps[at] = at16(0x80, (uint16_t)(0xD1CE + 2u * at));
        aheads_5[at] = at16(0x80, (uint16_t)(0xD176 + 2u * at));
        frame_y_steps_83[at] = at16(0x80, (uint16_t)(0xD673 + 2u * at));
        a5_speeds_x[at] = at24(0x80, (uint16_t)(0xCFB7 + at));
        a5_speeds_y[at] = at24(0x80, (uint16_t)(0xCFCF + at));
        a5_spots_x[at] = at16(0x80, (uint16_t)(0xD02C + at));
        a5_spots_y[at] = at16(0x80, (uint16_t)(0xD02E + at));

        e.across = at8(0x80, (uint16_t)(0xD9B0 + at));
        e.down = at8(0x80, (uint16_t)(0xD9B1 + at));
        e.speed = at8(0x80, (uint16_t)(0xD9B2 + at));
        e.step = at8(0x80, (uint16_t)(0xD9B3 + at));
        e.limit = at8(0x80, (uint16_t)(0xD9B4 + at));
        reach_entries[at] = e;
        p.gravity = at8(0x80, (uint16_t)(0xD9BF + at));
        p.up = at16(0x80, (uint16_t)(0xD9C0 + at));
        p.across = at16(0x80, (uint16_t)(0xD9C2 + at));
        hop_entries[at] = p;

        anims_by_40[at] = at8(0x80, (uint16_t)(0xD714 + at));
        start_by_40_words[at] = at16(0x80, (uint16_t)(0xD6EB + 2u * at));
        start_by_40_bytes[at] = at8(0x80, (uint16_t)(0xD70B + at));
        parities[at] = at8(0x80, (uint16_t)(0xD6B9 + at));

        k7d_heights[at] = at16(0x80, (uint16_t)(0xD7D2 + 2u * at));
        risers_up[at] = at8(0x80, (uint16_t)(0xD7BE + at));
        risers_down[at] = at8(0x80, (uint16_t)(0xD7C1 + at));
        k89_priorities[at] = at8(0x80, (uint16_t)(0xD7C8 + at));
        grabber_shakes[at] = (int16_t)at16(0x80, (uint16_t)(0xD2D3 + at8(0x80, (uint16_t)(0xD2CA + at))));

        k.scroll_x = at16(0x80, (uint16_t)(0xD687 + at));
        k.byte07 = at8(0x80, (uint16_t)(0xD689 + at));
        k.slot = at8(0x80, (uint16_t)(0xD68A + at));
        k6e_spawns[at] = k;
        k6e_motions[at] = at8(0x80, (uint16_t)(0xD69C + at));
        k6e_pairs[at] = at8(0x80, (uint16_t)(0xD69F + at));
        k6e_frames[at] = at8(0x80, (uint16_t)(0xD67B + at));
        k6e_touch_dxs[at] = at16(0x80, (uint16_t)(0xD6AB + 2u * at));

        ka3_anims[at] = at8(0x80, (uint16_t)(0xD507 + at));
        ka3_steps[at] = (int16_t)at16(0x80, (uint16_t)(0xD509 + 2u * at));
    }
    for (unsigned chance = 0; chance < 32; chance++) {
        drop_sorts_maybe[chance] = at8(0x80, (uint16_t)(0xD31E + chance));
        drop_sorts_always[chance] = at8(0x80, (uint16_t)(0xD33E + chance));
    }
    for (unsigned facing = 0; facing < 2; facing++) {
        uint16_t at = (uint16_t)(0xD7CA + 4u * facing);

        backdrop_steps[facing] = (uint32_t)at16(0x80, at) | (uint32_t)at16(0x80, (uint16_t)(at + 2)) << 16;
    }
    for (unsigned d = 0; d < DIRECTIONS; d++)
        direction_steps[d] = direction_step_read((uint16_t)d);
    floor_clearance_word = at16(0x80, 0xD7C4);
    shot_probe_list.at = cart_offset(0x80, 0xC9FF);
    k3c_probe_list.at = cart_offset(0x80, 0xD282);
    k7d_probe_list.at = cart_offset(0x80, 0xD820);
}

ViewBox range_box(uint8_t at)
{
    ViewBox b = range_boxes[at];

    /* the box grows with the view: each side by dx across, dy down */
    b.x_off = (uint16_t)(b.x_off + view.dx);
    b.x_span = (uint16_t)(b.x_span + 2 * view.dx);
    b.y_off = (uint16_t)(b.y_off + view.dy);
    b.y_span = (uint16_t)(b.y_span + 2 * view.dy);
    return b;
}

HitBox hit_box(uint8_t kind) { return hit_boxes[kind]; }

/* the player-proximity wakes (a trigger): the original's distances, whatever the view */
HitBox near_box(uint8_t at) { return near_boxes[at]; }
uint16_t near_span_x(uint8_t at) { return near_spans_x[at]; }
uint16_t near_span_y(uint8_t at) { return near_spans_y[at]; }

FrontBox front_box(uint8_t at) { return front_boxes[at]; }
uint8_t direction_by_band(uint8_t i) { return directions_by_band[i]; }
uint8_t direction_by_step(uint8_t i) { return directions_by_step[i]; }
HitBox second_pool_box(uint8_t n) { return second_pool_boxes[n]; }
Zone zone_at(uint8_t at) { return zones[at]; }
DataRef shot_probes(void) { return shot_probe_list; }
RingStep ring_step(uint8_t at) { return ring_steps[at]; }

uint8_t drop_sort_maybe(uint8_t chance) { return drop_sorts_maybe[chance & 0x1F]; }
uint8_t drop_sort_always(uint8_t chance) { return drop_sorts_always[chance & 0x1F]; }

HitBox solid_box(uint8_t at) { return solid_boxes[at]; }
uint16_t frame_y_step(uint8_t frame) { return frame_y_steps[frame]; }
uint16_t ahead_5(uint8_t facing) { return aheads_5[facing]; }

uint32_t a5_speed_x(uint8_t at) { return a5_speeds_x[at]; }
uint32_t a5_speed_y(uint8_t at) { return a5_speeds_y[at]; }

ReachEntry reach_entry(uint8_t at) { return reach_entries[at]; }
HopEntry hop_entry(uint8_t at) { return hop_entries[at]; }

uint16_t frame_y_step_83(uint8_t frame) { return frame_y_steps_83[frame]; }
uint16_t floor_clearance(void) { return floor_clearance_word; }

DirectionStep direction_step(uint16_t direction)
{
    return direction < DIRECTIONS ? direction_steps[direction] : direction_step_read(direction);
}

uint16_t a5_spot_x(uint8_t spot) { return a5_spots_x[spot]; }
uint16_t a5_spot_y(uint8_t spot) { return a5_spots_y[spot]; }

uint8_t anim_by_40(uint8_t index) { return anims_by_40[index]; }
uint16_t start_by_40_word(uint8_t index) { return start_by_40_words[index]; }
uint8_t start_by_40_byte(uint8_t index) { return start_by_40_bytes[index]; }
uint8_t parity_bits(uint8_t parity) { return parities[parity]; }

DataRef k3c_probes(void) { return k3c_probe_list; }

DataRef k7d_probes(void) { return k7d_probe_list; }
uint16_t k7d_height(uint8_t spot) { return k7d_heights[spot]; }
uint8_t riser_up(uint8_t course) { return risers_up[course]; }
uint8_t riser_down(uint8_t course) { return risers_down[course]; }
uint8_t k89_priority(uint8_t side) { return k89_priorities[side]; }

int16_t grabber_shake(uint8_t step) { return grabber_shakes[step]; }

K6ESpawn k6e_spawn(uint8_t at) { return k6e_spawns[at]; }
uint8_t k6e_motion(uint8_t byte07) { return k6e_motions[byte07]; }
uint8_t k6e_pair(uint8_t at) { return k6e_pairs[at]; }
uint8_t k6e_frame(uint8_t at) { return k6e_frames[at]; }
uint16_t k6e_touch_dx(uint8_t byte07) { return k6e_touch_dxs[byte07]; }

uint32_t backdrop_step(uint8_t facing) { return backdrop_steps[facing & 1]; }
uint8_t ka3_anim(uint8_t byte07) { return ka3_anims[byte07]; }
int16_t ka3_step(uint8_t byte07) { return ka3_steps[byte07]; }
