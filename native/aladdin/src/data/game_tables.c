/*
 * game_tables.c: the screens' tables (game_tables.h), decoded once from the
 * cartridge (game_tables_decode, at data_load).
 *
 * A table the game indexes with a byte is decoded for every value a byte can
 * hold, so an index past the table's real entries gives the bytes that
 * follow it, as the original read them. A table indexed by a wider number is
 * decoded for the first 256 of it; a number past those (no caller gives one)
 * is read as the original read it.
 */
#include "data/data_internal.h"
#include "data/game_tables.h"

#define ENTRIES 256

static uint8_t at8(uint8_t bank, uint16_t addr) { return cart8(cart_offset(bank, addr)); }
static uint16_t at16(uint8_t bank, uint16_t addr) { return cart16(cart_offset(bank, addr)); }

/* ---- the opening story and the ending's story: each scene's frames, its
   graphics set, second-table copy and palette, and the actors placed (6
   bytes each in the cartridge: kind, the byte for $07, x word, y word).
   The opening's are in bank $80 at $DA9D, $DAA9, $DAAF, $DAB5 and $DABB,
   the ending's at $DB3F, $DB4B, $DB51, $DB57 and $DB5D. ---- */

typedef struct Story {
    uint16_t frames_addr, gfx_addr, copy_addr, palette_addr, actors_addr;
    uint16_t frames[ENTRIES];
    OpeningScene scenes[ENTRIES];
    OpeningActor actors[ENTRIES];
} Story;

static Story opening = { 0xDA9D, 0xDAA9, 0xDAAF, 0xDAB5, 0xDABB, { 0 }, { { 0 } }, { { 0 } } };
static Story ending = { 0xDB3F, 0xDB4B, 0xDB51, 0xDB57, 0xDB5D, { 0 }, { { 0 } }, { { 0 } } };

static uint16_t story_frames_at(const Story *s, unsigned scene)
{
    return at16(0x80, (uint16_t)(s->frames_addr + 2 * scene));
}

static OpeningScene story_scene_at(const Story *s, unsigned scene)
{
    OpeningScene c;

    c.gfx_set = at8(0x80, (uint16_t)(s->gfx_addr + scene));
    c.copy = (uint8_t)(at8(0x80, (uint16_t)(s->copy_addr + scene)) / 7);
    c.palette = at8(0x80, (uint16_t)(s->palette_addr + scene));
    return c;
}

static OpeningActor story_actor_at(const Story *s, unsigned entry)
{
    uint16_t at = (uint16_t)(s->actors_addr + 6 * entry);
    OpeningActor a;

    a.kind = at8(0x80, at);
    a.spawn_byte = at8(0x80, (uint16_t)(at + 1));
    a.x = at16(0x80, (uint16_t)(at + 2));
    a.y = at16(0x80, (uint16_t)(at + 4));
    return a;
}

static void story_decode(Story *s)
{
    for (unsigned i = 0; i < ENTRIES; i++) {
        s->frames[i] = story_frames_at(s, i);
        s->scenes[i] = story_scene_at(s, i);
        s->actors[i] = story_actor_at(s, i);
    }
}

/* ---- the scripted figures' pictures, in bank $80 (the traces read them as
   data there, never in $81 or $83), and kind $72's +$08 by the player's
   byte $41 ---- */

static DataRef kind93_picture_list, kind72_picture_list;
static uint8_t kind72_flag_table[ENTRIES];

/* ---- the ending's play-back (game/ending.c, stage_countdown.c), in bank
   $80: by step (4 bytes a step) the amount the window's edges close by (a
   long) and the scroll's change (a word); by stage the frames played and
   how many waits of 63 frames follow. Its text, in bank $A5: the pages
   (words by 2 * page + the page set's offset) and each page's lines'
   tilemap offsets ---- */

static uint32_t ending_wipe[ENTRIES];
static int16_t ending_scroll[ENTRIES];
static uint16_t ending_countdown[ENTRIES];
static uint8_t ending_hold[ENTRIES];
static DataRef ending_pages[ENTRIES], ending_places[ENTRIES];

/* ---- the Genie screen, in bank $80: the wheel's slots' starts ($DA64) and
   ends ($DA6B), the pointer's windows' ends ($DA8F), the prizes' bounds
   ($DA96), and the lamp's tables by phase ---- */

static uint8_t genie_slot_starts[ENTRIES], genie_slot_ends[ENTRIES], genie_pointer_ends[ENTRIES],
    genie_prize_bounds[ENTRIES];
static uint8_t genie_lamps[GENIE_LAMP_FIELDS][ENTRIES];

static const uint16_t genie_lamp_addr[GENIE_LAMP_FIELDS] = {
    0xDA73, 0xDA77, 0xDA79, 0xDA7B, 0xDA7D, 0xDA7F, 0xDA83, 0xDA87, 0xDA8B
};

static uint8_t genie_slot_start_at(unsigned slot) { return at8(0x80, (uint16_t)(0xDA64 + slot)); }
static uint8_t genie_slot_end_at(unsigned slot) { return at8(0x80, (uint16_t)(0xDA6B + slot)); }
static uint8_t genie_pointer_end_at(unsigned slot) { return at8(0x80, (uint16_t)(0xDA8F + slot)); }
static uint8_t genie_prize_bound_at(unsigned i) { return at8(0x80, (uint16_t)(0xDA96 + i)); }
static uint8_t genie_lamp_at(unsigned phase, GenieLamp field)
{
    return at8(0x80, (uint16_t)(genie_lamp_addr[field] + phase));
}

/* ---- the title menu: its line layouts at $80:CE25 (3 bytes) and its
   mark's places at $80:CE28 (3 words, byte offsets in the text map, kept as
   word indexes); the record's comment puts the layouts in bank $81, but the
   menu runs with DB = $80 and $80:CE25 holds the title's layouts $0E, $10,
   $12. The level select's last stage of each part at $80:CE2E. ---- */

static uint8_t menu_layouts[ENTRIES];
static uint16_t menu_places[ENTRIES];
static uint8_t last_stages[ENTRIES];

static uint8_t menu_line_layout_at(unsigned choice) { return at8(0x80, (uint16_t)(0xCE25 + choice)); }
static uint16_t menu_mark_place_at(unsigned choice) { return (uint16_t)(at16(0x80, (uint16_t)(0xCE28 + 2 * choice)) / 2); }

/* ---- the story's texts: at $80:FD8D a byte by set, its list's offset from
   there, and the words by offset (an 8-bit index, as the original's) of
   where each text starts in bank $A5. A text is a byte stream the caller
   parses; a place is the original's address in the text's bank, its low 15
   bits the offset in the bank's bytes ---- */

static uint8_t story_lists[ENTRIES];
static uint16_t story_starts[ENTRIES];
static const uint8_t *story_text_bank;

static uint8_t story_list_at(unsigned set) { return at8(0x80, (uint16_t)(0xFD8D + set)); }

/* ---- the level's value sequences: by number (3 bytes an entry, at $80:CA17)
   a length and the list's place; a list's words name VRAM lists in the same
   bank ---- */

static SequenceList sequence_lists[ENTRIES];
static uint32_t sequences_bank_at;

static DataRef sequences_ref(uint16_t addr)
{
    DataRef r;

    r.at = sequences_bank_at + (addr & 0x7FFFu);
    return r;
}

/* ---- the map's tile quarters at $80:BA46 (TileChangeQueueQuarter, read
   with DB = $80; the record's comment names bank $81, where the bytes are
   code): per quarter, 8 bytes apart, the VRAM offset (word) and the
   quarter's byte offset in the metatile (word, kept as a word index). The
   other four bytes of each 8 are another table's. ---- */

static TileQuarter tile_quarters[ENTRIES];

static TileQuarter tile_quarter_at(unsigned quarter)
{
    uint16_t at = (uint16_t)(0xBA46 + 8u * quarter);
    TileQuarter q;

    q.vram_offset = (int16_t)at16(0x80, at);
    q.place = (uint8_t)(at16(0x80, (uint16_t)(at + 2)) / 2);
    return q;
}

/* ---- the map's collision tests: four tables of 8 bytes in bank $80 (the
   record's comments say $81; the routines run with DB = $80, and $81:BF0A
   on is code) by a behaviour's low 3 bits, and the tile behaviour tables in
   bank $82: $E000 for the map whose metatiles are in bank $9C, the last 4 KB
   of $E000-$FFFF for the others (TileBehaviourLoad) ---- */

#define BEHAVIOURS 0x1000
static bool tile_walls[8], tile_floors[8], tile_softs[8];
static uint8_t tile_kinds[8];
static uint8_t behaviour_first[BEHAVIOURS], behaviour_others[BEHAVIOURS];
static uint32_t behaviour_first_metatiles;

/* ---- the story card: its lists by part at $80:D9F3 (a word a part), its
   texts by number at $80:F3BB (a word each); both and the byte streams they
   point to are in bank $80 (the task runs with DB = $80), a place its
   address there ---- */

static uint16_t card_lists[ENTRIES], card_texts[ENTRIES];
static const uint8_t *card_bank;

void game_tables_decode(void)
{
    story_decode(&opening);
    story_decode(&ending);
    kind93_picture_list.at = cart_offset(0x80, 0x891F);
    kind72_picture_list.at = cart_offset(0x80, 0x890D);
    story_text_bank = cart_at(cart_offset(0xA5, 0x8000));
    sequences_bank_at = cart_offset(0x80, 0x8000);
    card_bank = cart_at(cart_offset(0x80, 0x8000));
    behaviour_first_metatiles = cart_offset(0x9C, 0x8000);

    for (unsigned i = 0; i < ENTRIES; i++) {
        uint32_t wipe = cart_offset(0x80, (uint16_t)(0xDB91 + i));
        uint16_t seq = (uint16_t)(0xCA17 + i);

        kind72_flag_table[i] = at8(0x80, (uint16_t)(0xD6B3 + i));
        ending_wipe[i] = (uint32_t)cart16(wipe) | (uint32_t)cart16(wipe + 2) << 16;
        ending_scroll[i] = (int16_t)at16(0x80, (uint16_t)(0xDB92 + i));
        ending_countdown[i] = at16(0x80, (uint16_t)(0xDB99 + 2 * i));
        ending_hold[i] = at8(0x80, (uint16_t)(0xDBB3 + i));
        ending_pages[i].at = cart_offset(0xA5, at16(0xA5, (uint16_t)(0xE0AE + i)));
        ending_places[i].at = cart_offset(0xA5, at16(0xA5, (uint16_t)(0xE433 + i)));
        genie_slot_starts[i] = genie_slot_start_at(i);
        genie_slot_ends[i] = genie_slot_end_at(i);
        genie_pointer_ends[i] = genie_pointer_end_at(i);
        genie_prize_bounds[i] = genie_prize_bound_at(i);
        for (unsigned f = 0; f < GENIE_LAMP_FIELDS; f++)
            genie_lamps[f][i] = genie_lamp_at(i, (GenieLamp)f);
        menu_layouts[i] = menu_line_layout_at(i);
        menu_places[i] = menu_mark_place_at(i);
        last_stages[i] = at8(0x80, (uint16_t)(0xCE2E + i));
        story_lists[i] = story_list_at(i);
        story_starts[i] = at16(0x80, (uint16_t)(0xFD8D + i));
        sequence_lists[i].length = at8(0x80, seq);
        sequence_lists[i].list = sequences_ref(at16(0x80, (uint16_t)(seq + 1)));
        tile_quarters[i] = tile_quarter_at(i);
        card_lists[i] = at16(0x80, (uint16_t)(0xD9F3 + 2u * i));
        card_texts[i] = at16(0x80, (uint16_t)(0xF3BB + 2u * i));
    }
    for (unsigned i = 0; i < 8; i++) {
        tile_walls[i] = at8(0x80, (uint16_t)(0xBF0A + i)) != 0;
        tile_floors[i] = at8(0x80, (uint16_t)(0xBF12 + i)) != 0;
        tile_softs[i] = at8(0x80, (uint16_t)(0xBF1A + i)) != 0;
        tile_kinds[i] = at8(0x80, (uint16_t)(0xBF22 + i));
    }
    for (unsigned i = 0; i < BEHAVIOURS; i++) {
        behaviour_first[i] = at8(0x82, (uint16_t)(0xE000 + i));
        behaviour_others[i] = at8(0x82, (uint16_t)(0xF000 + i));
    }
}

/* ---- the opening story and the ending's story ---- */

uint16_t opening_scene_frames(unsigned scene)
{
    return scene < ENTRIES ? opening.frames[scene] : story_frames_at(&opening, scene);
}

OpeningScene opening_scene(unsigned scene)
{
    return scene < ENTRIES ? opening.scenes[scene] : story_scene_at(&opening, scene);
}

OpeningActor opening_actor(unsigned entry)
{
    return entry < ENTRIES ? opening.actors[entry] : story_actor_at(&opening, entry);
}

uint16_t ending_scene_frames(unsigned scene)
{
    return scene < ENTRIES ? ending.frames[scene] : story_frames_at(&ending, scene);
}

OpeningScene ending_scene(unsigned scene)
{
    return scene < ENTRIES ? ending.scenes[scene] : story_scene_at(&ending, scene);
}

OpeningActor ending_actor(unsigned entry)
{
    return entry < ENTRIES ? ending.actors[entry] : story_actor_at(&ending, entry);
}

/* ---- the scripted figures ---- */

DataRef kind93_pictures(void) { return kind93_picture_list; }
DataRef kind72_pictures(void) { return kind72_picture_list; }
uint8_t kind72_flags(uint8_t player_41) { return kind72_flag_table[player_41]; }

/* ---- the ending's play-back and text ---- */

uint32_t ending_wipe_step(uint8_t x) { return ending_wipe[x]; }
int16_t ending_scroll_step(uint8_t x) { return ending_scroll[x]; }
uint16_t ending_stage_frames(uint8_t stage) { return ending_countdown[stage]; }
uint8_t ending_stage_hold(uint8_t stage) { return ending_hold[stage]; }
DataRef ending_text_page(uint8_t x) { return ending_pages[x]; }
DataRef ending_text_places(uint8_t x) { return ending_places[x]; }

/* ---- the Genie screen ---- */

uint8_t genie_slot_start(unsigned slot) { return slot < ENTRIES ? genie_slot_starts[slot] : genie_slot_start_at(slot); }
uint8_t genie_slot_end(unsigned slot) { return slot < ENTRIES ? genie_slot_ends[slot] : genie_slot_end_at(slot); }
uint8_t genie_pointer_end(unsigned slot) { return slot < ENTRIES ? genie_pointer_ends[slot] : genie_pointer_end_at(slot); }
uint8_t genie_prize_bound(unsigned i) { return i < ENTRIES ? genie_prize_bounds[i] : genie_prize_bound_at(i); }

uint8_t genie_lamp(unsigned phase, GenieLamp field)
{
    return phase < ENTRIES ? genie_lamps[field][phase] : genie_lamp_at(phase, field);
}

/* ---- the title menu and the level select ---- */

uint8_t menu_line_layout(unsigned choice) { return choice < ENTRIES ? menu_layouts[choice] : menu_line_layout_at(choice); }
uint16_t menu_mark_place(unsigned choice) { return choice < ENTRIES ? menu_places[choice] : menu_mark_place_at(choice); }
uint8_t level_select_last_stage(uint8_t part) { return last_stages[part]; }

/* ---- the story's texts ---- */

uint16_t story_text_start(unsigned set, uint8_t text)
{
    uint8_t list = set < ENTRIES ? story_lists[set] : story_list_at(set);

    return story_starts[(uint8_t)(list + 2 * text)];
}

uint8_t story_text_byte(uint16_t at) { return story_text_bank[at & 0x7FFFu]; }

/* ---- the level's value sequences ---- */

SequenceList sequence_list(uint8_t number) { return sequence_lists[number]; }

SequenceEntry sequence_entry(DataRef list, uint8_t index)
{
    SequenceEntry e;

    e.frames = cart8(list.at + index);
    e.vram_list = sequences_ref(cart16(list.at + index + 1u));
    return e;
}

/* ---- the map's tile changes ---- */

TileQuarter tile_quarter(unsigned quarter) { return quarter < ENTRIES ? tile_quarters[quarter] : tile_quarter_at(quarter); }

uint16_t metatile_word(DataRef metatiles, uint16_t offset)
{
    return cart16(metatiles.at + offset);
}

/* ---- the map's collision tests ---- */

bool tile_is_wall(uint8_t low3) { return tile_walls[low3 & 7]; }
bool tile_is_floor(uint8_t low3) { return tile_floors[low3 & 7]; }
bool tile_is_soft(uint8_t low3) { return tile_softs[low3 & 7]; }
uint8_t tile_kind(uint8_t low3) { return tile_kinds[low3 & 7]; }

uint16_t probe_word(DataRef list, uint16_t at)
{
    return cart16(list.at + at);
}

uint8_t tile_behaviour_byte(DataRef metatiles, uint16_t i)
{
    const uint8_t *table = metatiles.at == behaviour_first_metatiles ? behaviour_first : behaviour_others;

    return table[i & (BEHAVIOURS - 1)];
}

/* ---- the story card ---- */

uint16_t story_card_list_start(uint8_t part) { return card_lists[part]; }
uint8_t story_card_list_byte(uint16_t at) { return card_bank[at & 0x7FFFu]; }
uint16_t story_card_text_start(uint8_t text) { return card_texts[text]; }
uint8_t story_card_text_byte(uint16_t at) { return card_bank[at & 0x7FFFu]; }
uint16_t story_card_text_word(uint16_t at)
{
    return (uint16_t)(card_bank[at & 0x7FFFu] | card_bank[(at & 0x7FFFu) + 1u] << 8);
}
