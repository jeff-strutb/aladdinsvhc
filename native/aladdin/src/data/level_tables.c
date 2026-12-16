/*
 * level_tables.c: the tables level_tables.h reads, all in bank $80 (each
 * reading routine runs with DB = $80), decoded once. The demos' scripts'
 * starts at $B724 (words, offsets in the demo scripts input_tables reads),
 * their sequences, stages and restart points at $B6FD, $B70A, $B717; the
 * progress table at $B73E (a sequence's first entry, then the levels); by
 * level: the player's $06 and $07 at $B764, $B781, the companion at $B7BB,
 * the song at $B8EF, the exits by the view at $B96B; the next sequence at
 * $B988; the control options' masks at $B9E2 (four tables of 8 bytes, a
 * word an option); the view's edge limits at $C9B9; the spot lists at
 * $EC1E (a word a level: its list's offset from there; at it the count,
 * then 6 bytes a spot: x, y, a byte, where it leads); the restart points'
 * x at $F015 (a word a level); the switch flags' masks by stage at $D27E
 * and the eight bits at $BCA1; the flagged spots by level from $0E at
 * $D24A (a byte a level: the offset of its list from $D24A; there the
 * count, then 4 bytes a spot: x, y); each level's progress sequence and
 * stage at $B933 (2 bytes a level; the record says $81, the routine runs
 * with DB = $80); level 6's bands' speeds at $C5D6, steps at $C5C0 and
 * most at $C5EC (11 words each); the password screen's tables from $FDD1:
 * the start pictures at $FDD1, the passwords at $FDD5 (4 pictures each,
 * eight of them), the parts at $FE36, the health at $FE3C, the pictures'
 * map bits at $FE22 and the slots' addresses at $FE2E (words). (The
 * level-end screen's tables, from $FDC5, went with that screen.)
 *
 * A table read by a byte is decoded for all 256 of its values, so an index
 * past its end gives the bytes after it, as the original's did. A table read
 * by a wider index is decoded for its first 256 (the game uses far fewer);
 * past them the bytes are read as the original's.
 */
#include "data/data_internal.h"
#include "data/level_tables.h"

#define BANK 0x80
#define DEMO_INPUTS 0xB724
#define DEMO_SEQUENCES 0xB6FD
#define DEMO_STAGES 0xB70A
#define DEMO_RESTARTS 0xB717
#define PROGRESS 0xB73E
#define PLAYER_KINDS 0xB764
#define PLAYER_BYTES 0xB781
#define COMPANIONS 0xB7BB
#define SONGS 0xB8EF
#define EXIT_BY_VIEW 0xB96B
#define NEXT_SEQUENCE 0xB988
#define CONTROL_MASKS 0xB9E2
#define CONTROL_TABLE_BYTES 8
#define VIEW_EDGE_LIMITS 0xC9B9
#define SPOT_TABLE 0xEC1E
#define SPOT_BYTES 6
#define RESTART_X 0xF015
#define FLAG_MASKS 0xD27E
#define FLAG_BITS 0xBCA1
#define FLAG_SPOTS 0xD24A
#define LEVEL_PROGRESS 0xB933
#define BAND_STARTS 0xC5D6
#define BAND_STEPS 0xC5C0
#define BAND_MOST 0xC5EC
#define PASSWORD_START 0xFDD1
#define PASSWORD_LIST 0xFDD5
#define PASSWORD_PARTS 0xFE36
#define PASSWORD_HEALTH 0xFE3C
#define PASSWORD_ROW_BITS 0xFE22
#define PASSWORD_SLOT_VRAM 0xFE2E     /* the slots' video addresses */
#define LEVEL6_BANDS 0xB991

#define N 256                   /* the values of a byte; the decoded part of a wider index */

static uint8_t at8(uint16_t addr) { return cart8(cart_offset(BANK, addr)); }
static uint16_t at16(uint16_t addr) { return cart16(cart_offset(BANK, addr)); }

/* the demos */
static uint16_t demo_inputs[N];
static uint8_t demo_sequences[N], demo_stages[N], demo_restarts[N];

/* the progress table, by entry (a sequence's first entry is the entry at the sequence) */
static uint8_t progress[N];
static uint8_t next_sequences[N];

/* by level */
static uint8_t player_kinds[N], player_bytes[N], companions[N], songs[N];
static uint16_t restart_xs[N];
static uint8_t exits_by_view[N];
static uint8_t progress_sequences[N], progress_stages[N];

/* the control options' masks: by option, action 0-3 */
static uint16_t control_masks[N][4];

/* the exit spots, by level: how many, and where the list is */
static uint8_t spot_counts[N];
static DataRef spot_lists[N];

static uint16_t view_edge_limits[N];

/* the switch flags: the mask by stage, each flag's bit */
static uint8_t flag_masks[N];
static uint8_t flag_bits[8];

/* the flagged spots: by level, its list's place in the table (a byte, so
   a list's spots wrap within it); by that place, its count and the x and y
   of a spot there */
static uint8_t flag_spot_lists[N];
static uint8_t flag_spot_counts[N];
static uint16_t flag_spot_xs[N], flag_spot_ys[N];

/* level 6's bands */
static uint16_t band_starts[N], band_steps[N], band_most[N];
static uint8_t level6_bands;
static uint8_t level6_lines[N];

/* the password screen */
static uint8_t password_starts[N];
static uint8_t passwords[PASSWORDS][PASSWORD_SLOTS];
static uint8_t password_parts[N];
static uint8_t password_healths[N];
static uint16_t password_rows[N];
typedef struct SlotCell {
    int shown;                  /* the slot's picture is in a map */
    VideoMap map;
    unsigned x, y;
} SlotCell;
static SlotCell slot_cells[PASSWORD_SLOTS];

/* the record's order: action 1's table first ($B9E2), then 0's, 2's, 3's */
static const uint8_t table_of_action[4] = { 1, 0, 2, 3 };

static uint16_t control_mask_read(uint8_t option, unsigned action)
{
    return at16((uint16_t)(CONTROL_MASKS + CONTROL_TABLE_BYTES * table_of_action[action & 3] + 2 * option));
}

static uint16_t spot_offset(uint16_t level) { return at16((uint16_t)(SPOT_TABLE + 2 * level)); }
static uint8_t spot_count_read(uint16_t level) { return at8((uint16_t)(SPOT_TABLE + spot_offset(level))); }

static DataRef spot_list_read(uint16_t level)
{
    DataRef r;

    r.at = cart_offset(BANK, (uint16_t)(SPOT_TABLE + 1 + spot_offset(level)));
    return r;
}

static SlotCell slot_cell_read(unsigned slot)
{
    VideoPlaces p = video_places_of(at16((uint16_t)(PASSWORD_SLOT_VRAM + 2 * slot)), 1, 0);
    SlotCell c = { 0, (VideoMap)0, 0, 0 };

    if (!p.count || p.at[0].kind != PLACE_MAP)
        return c;
    c.shown = 1;
    c.map = (VideoMap)p.at[0].object;
    c.x = p.at[0].x;
    c.y = p.at[0].y;
    return c;
}

void level_tables_decode(void)
{
    for (unsigned i = 0; i < N; i++) {
        uint8_t b = (uint8_t)i;

        demo_inputs[i] = at16((uint16_t)(DEMO_INPUTS + 2 * b));
        demo_sequences[i] = at8((uint16_t)(DEMO_SEQUENCES + b));
        demo_stages[i] = at8((uint16_t)(DEMO_STAGES + b));
        demo_restarts[i] = at8((uint16_t)(DEMO_RESTARTS + b));
        progress[i] = at8((uint16_t)(PROGRESS + b));
        next_sequences[i] = at8((uint16_t)(NEXT_SEQUENCE + b));
        player_kinds[i] = at8((uint16_t)(PLAYER_KINDS + b));
        player_bytes[i] = at8((uint16_t)(PLAYER_BYTES + b));
        companions[i] = at8((uint16_t)(COMPANIONS + b));
        songs[i] = at8((uint16_t)(SONGS + b));
        restart_xs[i] = at16((uint16_t)(RESTART_X + 2 * b));
        exits_by_view[i] = at8((uint16_t)(EXIT_BY_VIEW + b)) != 0;
        progress_sequences[i] = at8((uint16_t)(LEVEL_PROGRESS + (uint8_t)(b << 1)));
        progress_stages[i] = at8((uint16_t)(LEVEL_PROGRESS + 1 + (uint8_t)(b << 1)));
        for (unsigned action = 0; action < 4; action++)
            control_masks[i][action] = control_mask_read(b, action);
        spot_counts[i] = spot_count_read((uint16_t)i);
        spot_lists[i] = spot_list_read((uint16_t)i);
        view_edge_limits[i] = at16((uint16_t)(VIEW_EDGE_LIMITS + 2 * i));
        flag_masks[i] = at8((uint16_t)(FLAG_MASKS + b));
        flag_spot_lists[i] = at8((uint16_t)(FLAG_SPOTS + (uint8_t)((uint8_t)(b - 0x0E) << 1)));
        flag_spot_counts[i] = at8((uint16_t)(FLAG_SPOTS + b));
        flag_spot_xs[i] = at16((uint16_t)(FLAG_SPOTS + 1 + b));
        flag_spot_ys[i] = at16((uint16_t)(FLAG_SPOTS + 3 + b));
        band_starts[i] = at16((uint16_t)(BAND_STARTS + 2 * i));
        band_steps[i] = at16((uint16_t)(BAND_STEPS + 2 * i));
        band_most[i] = at16((uint16_t)(BAND_MOST + 2 * i));
        level6_lines[i] = at8((uint16_t)(LEVEL6_BANDS + 1 + i));
        password_starts[i] = at8((uint16_t)(PASSWORD_START + i));
        password_parts[i] = at8((uint16_t)(PASSWORD_PARTS + i));
        password_healths[i] = at8((uint16_t)(PASSWORD_HEALTH + b));
        password_rows[i] = at16((uint16_t)(PASSWORD_ROW_BITS + 2 * i));
    }
    for (unsigned f = 0; f < 8; f++)
        flag_bits[f] = at8((uint16_t)(FLAG_BITS + f));
    level6_bands = at8(LEVEL6_BANDS);
    for (unsigned p = 0; p < PASSWORDS; p++)
        for (unsigned slot = 0; slot < PASSWORD_SLOTS; slot++)
            passwords[p][slot] = at8((uint16_t)(PASSWORD_LIST + 4 * p + slot));
    for (unsigned slot = 0; slot < PASSWORD_SLOTS; slot++)
        slot_cells[slot] = slot_cell_read(slot);
}

uint16_t demo_input_start(uint8_t demo) { return demo_inputs[demo]; }
uint8_t demo_sequence(uint8_t demo) { return demo_sequences[demo]; }
uint8_t demo_stage(uint8_t demo) { return demo_stages[demo]; }
uint8_t demo_restart(uint8_t demo) { return demo_restarts[demo]; }

uint8_t progress_first(uint8_t sequence) { return progress[sequence]; }
uint8_t progress_level(uint8_t entry) { return progress[entry]; }

uint8_t level_player_kind(uint8_t level) { return player_kinds[level]; }
uint8_t level_player_byte(uint8_t level) { return player_bytes[level]; }
uint8_t level_companion(uint8_t level) { return companions[level]; }
uint8_t level_song(uint8_t level) { return songs[level]; }

uint16_t control_option_mask(uint8_t option, unsigned action) { return control_masks[option][action & 3]; }

uint16_t level_restart_x(uint8_t level) { return restart_xs[level]; }
bool level_exit_by_view(uint8_t level) { return exits_by_view[level] != 0; }
uint8_t progress_next_sequence(uint8_t sequence) { return next_sequences[sequence]; }

uint8_t level_spot_count(uint16_t level) { return level < N ? spot_counts[level] : spot_count_read(level); }
DataRef level_spot_list(uint16_t level) { return level < N ? spot_lists[level] : spot_list_read(level); }

uint16_t spot_x(DataRef list, unsigned spot) { return cart16(list.at + SPOT_BYTES * spot); }
uint16_t spot_y(DataRef list, unsigned spot) { return cart16(list.at + SPOT_BYTES * spot + 2); }
uint8_t spot_leads_to(DataRef list, unsigned spot) { return cart8(list.at + SPOT_BYTES * spot + 5); }

uint16_t view_edge_limit(unsigned which)
{
    return which < N ? view_edge_limits[which] : at16((uint16_t)(VIEW_EDGE_LIMITS + 2 * which));
}

uint8_t level_flag_mask(uint8_t stage) { return flag_masks[stage]; }
uint8_t flag_bit(unsigned flag) { return flag_bits[flag & 7]; }

uint8_t flag_spot_count(uint8_t level) { return flag_spot_counts[flag_spot_lists[level]]; }
uint16_t flag_spot_x(uint8_t level, unsigned i) { return flag_spot_xs[(uint8_t)(flag_spot_lists[level] + 4 * i)]; }
uint16_t flag_spot_y(uint8_t level, unsigned i) { return flag_spot_ys[(uint8_t)(flag_spot_lists[level] + 4 * i)]; }

uint8_t level_progress_sequence(uint8_t level) { return progress_sequences[level]; }
uint8_t level_progress_stage(uint8_t level) { return progress_stages[level]; }

uint16_t band_start_speed(unsigned band) { return band < N ? band_starts[band] : at16((uint16_t)(BAND_STARTS + 2 * band)); }
uint16_t band_speed_step(unsigned band) { return band < N ? band_steps[band] : at16((uint16_t)(BAND_STEPS + 2 * band)); }
uint16_t band_most_speed(unsigned band) { return band < N ? band_most[band] : at16((uint16_t)(BAND_MOST + 2 * band)); }

uint8_t password_start_picture(unsigned slot) { return slot < N ? password_starts[slot] : at8((uint16_t)(PASSWORD_START + slot)); }

uint8_t password_entry(unsigned password, unsigned slot)
{
    if (password < PASSWORDS && slot < PASSWORD_SLOTS)
        return passwords[password][slot];
    return at8((uint16_t)(PASSWORD_LIST + 4 * password + slot));
}

uint8_t password_part(unsigned password) { return password < N ? password_parts[password] : at8((uint16_t)(PASSWORD_PARTS + password)); }
uint8_t password_health(uint8_t part) { return password_healths[part]; }
uint16_t password_row_bits(unsigned picture) { return picture < N ? password_rows[picture] : at16((uint16_t)(PASSWORD_ROW_BITS + 2 * picture)); }

/* the map and top left cell of the slot's picture: the table's word is its video address; 0 if it is not in a map */
int password_slot_cell(unsigned slot, VideoMap *map, unsigned *x, unsigned *y)
{
    SlotCell c = slot < PASSWORD_SLOTS ? slot_cells[slot] : slot_cell_read(slot);

    if (!c.shown)
        return 0;
    *map = c.map;
    *x = c.x;
    *y = c.y;
    return 1;
}

uint8_t level6_band_count(void) { return level6_bands; }
uint8_t level6_band_lines(unsigned band) { return band < N ? level6_lines[band] : at8((uint16_t)(LEVEL6_BANDS + 1 + band)); }
