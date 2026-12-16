/*
 * video_tables.c: tables the picture code reads, decoded once from the
 * cartridge (video_tables_decode), and the one decoder of the original's
 * video addresses.
 */
#include <stdio.h>
#include <stdlib.h>

#include "data/data.h"
#include "data/video_tables.h"
#include "data/data_internal.h"

/* ---- the original's video memory, as the game's art lies in it ----

   The one place a video word address is read: the cartridge's upload tables name where their bytes go by it, and each
   is turned here into the tile set or map it lands in, by what the game keeps there:
     $0000-$3FFF  the layers' tiles (VIDEO_TILES_LOW), 16 words a tile
     $4000-$47FF  BG2's map (VIDEO_MAP_BACK), $4800-$4FFF BG1's (VIDEO_MAP_FRONT): each two screens of 32 x 32 cells
                  side by side, a word a cell
     $5000-$5BFF  the text layer's tiles (VIDEO_TILES_TEXT), 8 words a tile
     $5C00-$5FFF  the text layer's map (VIDEO_MAP_TEXT), 32 x 32
     $6000-$7FFF  the sprites' tiles: the high set's 256-767 (VIDEO_TILES_HIGH; its tile 0 is at $5000)
   and a block of the low or high bytes of map words alone, from $3800: level 7's backdrop picture (VIDEO_MAP_BACK_TALL),
   four screens, two across. The console let one word show in more than one of these (a screen that sets a layer's tiles
   or map elsewhere reads what was written for another); a screen that shows such a second place names it where it
   writes (game/title_task.c, game/genie_screen.c), as the picture gate measured. */

typedef struct VideoRegion {
    uint16_t lo, hi;            /* the words [lo, hi) */
    uint8_t kind, object;       /* VideoPlaceKind, VideoTiles or VideoMap */
    uint16_t base;              /* the word of tile 0 or of the map's first cell */
    uint8_t unit;               /* words a tile; 0 for a map */
    uint8_t across;             /* a map's screens across */
} VideoRegion;

static const VideoRegion word_regions[] = {
    { 0x0000, 0x4000, PLACE_TILES, VIDEO_TILES_LOW, 0x0000, 16, 0 },
    { 0x4000, 0x4800, PLACE_MAP, VIDEO_MAP_BACK, 0x4000, 0, 2 },
    { 0x4800, 0x5000, PLACE_MAP, VIDEO_MAP_FRONT, 0x4800, 0, 2 },
    { 0x5000, 0x5C00, PLACE_TILES, VIDEO_TILES_TEXT, 0x5000, 8, 0 },
    { 0x5C00, 0x6000, PLACE_MAP, VIDEO_MAP_TEXT, 0x5C00, 0, 1 },
    { 0x6000, 0x8000, PLACE_TILES, VIDEO_TILES_HIGH, 0x5000, 16, 0 },
};

static void place_not_made(uint16_t address, uint32_t words, const char *why)
{
    static int told;

    if (!told) {
        told = 1;
        fprintf(stderr, "data: an upload of %u to video address %04X is %s; left out\n", words, address, why);
    }
}

VideoPlaces video_places_of(uint16_t address, uint32_t words, int halves)
{
    VideoPlaces out;
    VideoRegion half_region = { 0x3800, 0x4800, 0, VIDEO_MAP_BACK_TALL, 0x3800, 0, 2 };
    uint32_t at = address, end = (uint32_t)address + words, skip = 0;
    unsigned per = halves ? 1u : 2u;    /* the upload's bytes a word */

    out.count = 0;
    half_region.kind = (uint8_t)(halves == 2 ? PLACE_MAP_HIGH_BYTES : PLACE_MAP_LOW_BYTES);
    while (at < end) {
        const VideoRegion *r = NULL;
        VideoPlace *p;
        uint32_t run;

        if (halves) {
            if (at >= half_region.lo && at < half_region.hi)
                r = &half_region;
        } else {
            for (unsigned i = 0; i < sizeof word_regions / sizeof word_regions[0]; i++)
                if (at >= word_regions[i].lo && at < word_regions[i].hi)
                    r = &word_regions[i];
        }
        if (!r) {
            place_not_made(address, words, "outside the art's places");
            break;
        }
        if (out.count == VIDEO_PLACES_MAX) {
            place_not_made(address, words, "in more places than an upload takes");
            break;
        }
        run = (end < r->hi ? end : r->hi) - at;
        p = &out.at[out.count];
        p->kind = r->kind;
        p->object = r->object;
        p->skip = (uint16_t)skip;
        p->first = p->count = 0;
        p->x = p->y = p->w = p->h = 0;
        if (r->unit) {
            if ((at - r->base) % r->unit || run % r->unit) {
                place_not_made(address, words, "not whole tiles");
                break;
            }
            p->first = (uint16_t)((at - r->base) / r->unit);
            p->count = (uint16_t)(run / r->unit);
        } else {
            uint32_t screen = (at - r->base) >> 10, cell = (at - r->base) & 0x3FF;
            uint32_t screen_left = 0x400 - cell;

            if (run > screen_left)
                run = screen_left;      /* a map's run stops at its screen's end */
            p->x = (uint8_t)(screen % r->across * 32 + (cell & 31));
            p->y = (uint8_t)(screen / r->across * 32 + (cell >> 5));
            if ((cell & 31) || run < 32) {
                p->w = (uint8_t)(run < 32 - (cell & 31) ? run : 32 - (cell & 31));
                p->h = 1;
            } else {
                p->w = 32;
                p->h = (uint8_t)(run / 32);
            }
            run = (uint32_t)p->w * p->h;
        }
        out.count++;
        at += run;
        skip += run * per;
    }
    return out;
}

/* ---- native-video's tables ----

   Each is decoded once (video_tables_decode). A table read by a byte is decoded for all 256 of its values, so an index
   past its end gives the bytes after it, as the original's did; a table read by a wider index is decoded for the part
   the game reads, and past it is read as the original's. */

#define N 256                   /* the values of a byte */

static void *alloc_or_die(size_t bytes)
{
    void *p = malloc(bytes ? bytes : 1);

    if (!p) {
        fprintf(stderr, "data: no memory for the video tables\n");
        exit(1);
    }
    return p;
}

static UploadSource source_at(uint8_t bank, uint16_t addr)
{
    UploadSource s;

    s.cart = 0;
    if (bank == 0x7F) {
        s.from = FROM_UNPACKED;
        s.at = addr;
    } else if (bank == 0x7E && addr >= 0xD800 && addr < 0xE000) {
        s.from = FROM_TEXT_MAP;
        s.at = (uint16_t)(addr - 0xD800);
    } else {
        s.from = FROM_CART;
        s.at = 0;
        s.cart = cart_at(cart_offset(bank, addr));
    }
    return s;
}

/* HalfSineBuild reads every other byte from $82:87D4: a quarter turn's 64 steps */
#define QUARTER_SINE_BANK 0x82
#define QUARTER_SINE_ADDR 0x87D4
#define QUARTER_SINE_STEPS 64

static uint8_t quarter_sines[QUARTER_SINE_STEPS];

uint8_t quarter_sine_step(unsigned step) { return quarter_sines[step & 0x3F]; }

/* VramCopy's table at $80:F197; VramCopy2's starts $103 bytes on */
#define VRAM_COPY_BANK 0x80
#define VRAM_COPY_ADDR 0xF197

static VramCopyEntry copies[VRAM_COPIES];

static VramCopyEntry copy_read(unsigned at)
{
    uint32_t e = cart_offset(VRAM_COPY_BANK, (uint16_t)(VRAM_COPY_ADDR + 7u * at));
    VramCopyEntry c;
    uint16_t words = cart16(e + 5);

    c.from = cart16(e);
    c.bytes = (uint16_t)(2u * words);
    c.to = video_places_of(cart16(e + 3), words, 0);
    return c;
}

VramCopyEntry vram_copy_entry(unsigned table, unsigned entry)
{
    unsigned at = entry + 37u * table;

    return at < VRAM_COPIES ? copies[at] : copy_read(at);
}

/* PaletteSequenceTask reads them through the data bank, which a task runs
   with as $80 (the record's comment says $81, where these bytes are code) */
#define PALETTE_SEQUENCE_BANK 0x80
#define PALETTE_SEQUENCE_SETS 0xBA6A
#define PALETTE_SEQUENCE_FRAMES 0xBA70
#define VIDEO_BANK_81 0x81
#define MODE7_ROWS 0xB407
#define MODE7_SINE 0xB3E5

static uint8_t palette_sequence_sets[N], palette_sequence_frame_counts[N];
static uint8_t mode7_rows[N];
static int16_t mode7_sines[N];

static uint8_t palette_sequence_read(uint16_t addr, unsigned step) { return cart8(cart_offset(PALETTE_SEQUENCE_BANK, (uint16_t)(addr + step))); }
static int16_t mode7_sine_read(unsigned step) { return (int16_t)cart16(cart_offset(VIDEO_BANK_81, (uint16_t)(MODE7_SINE + 2u * step))); }

uint8_t palette_sequence_set(unsigned step)
{
    return step < N ? palette_sequence_sets[step] : palette_sequence_read(PALETTE_SEQUENCE_SETS, step);
}

uint8_t palette_sequence_frames(unsigned step)
{
    return step < N ? palette_sequence_frame_counts[step] : palette_sequence_read(PALETTE_SEQUENCE_FRAMES, step);
}

uint8_t mode7_palette_row(uint8_t at) { return mode7_rows[at]; }
int16_t mode7_quarter_sine(unsigned step) { return step < N ? mode7_sines[step] : mode7_sine_read(step); }

/* LevelPalettesLoad's lists: by level (its low byte) the count and the sets */
#define LEVEL_PALETTES_BANK 0x80
#define LEVEL_PALETTES_ADDR 0xB812

static uint8_t level_palette_counts[N];
static uint8_t level_palette_sets[N][N];

static uint8_t lp8(uint16_t at) { return cart8(cart_offset(LEVEL_PALETTES_BANK, (uint16_t)(LEVEL_PALETTES_ADDR + at))); }

unsigned level_palette_count(uint16_t level) { return level_palette_counts[level & 0xFF]; }

uint8_t level_palette_set(uint16_t level, unsigned i)
{
    return i < N ? level_palette_sets[level & 0xFF][i] : lp8((uint16_t)(lp8((uint16_t)(level & 0xFF)) + 1u + i));
}

#define NMI_TABLES_BANK 0x80
#define TEXT_PARTS_ADDR 0xB61B
#define NUMBERED_INDEX_ADDR 0xB62F
#define NUMBERED_ADDR 0xB630

#define TEXT_PARTS 3

static TextPart text_parts[TEXT_PARTS];

TextPart text_part(unsigned part) { return text_parts[part % TEXT_PARTS]; }

/* the numbered uploads: the record's step byte (its first) is unused, each
   going a word at a time; whole words (the transfer's mode 1), or bytes to
   the low half alone or the high half alone (its target $18 or $19) */
static NumberedUpload numbered_uploads[NUMBERED_UPLOADS + 1];

NumberedUpload numbered_upload(unsigned number) { return numbered_uploads[number <= NUMBERED_UPLOADS ? number : 0]; }

DataRef vram_list_at(uint16_t word)
{
    DataRef r;

    r.at = cart_offset(NMI_TABLES_BANK, word);
    return r;
}

VramListRecord vram_list_record(DataRef list, unsigned record)
{
    uint32_t e = list.at + 8u * record;
    VramListRecord r;

    r.source = source_at(cart8(e + 4), cart16(e + 2));
    r.bytes = cart16(e + 5);
    r.to = video_places_of(cart16(e), r.bytes / 2u, 0);
    r.more = cart8(e + 7);
    return r;
}

/* the text layouts, by the layout's low 7 bits */
#define TEXT_LAYOUTS_BANK 0x82
#define TEXT_LAYOUTS_ADDR 0xB575
#define TEXT_LAYOUTS 0x80

static DataRef text_layouts[TEXT_LAYOUTS];

DataRef text_layout(uint8_t layout) { return text_layouts[layout & 0x7F]; }

/* within the layout's bank, as the original's 16-bit index keeps it */
static uint32_t layout_at(DataRef at, unsigned i)
{
    uint32_t bank_start = at.at & ~0x7FFFu;

    return bank_start | ((at.at + i) & 0x7FFFu);
}

uint8_t text_layout_byte(DataRef at, unsigned i) { return cart8(layout_at(at, i)); }
uint16_t text_layout_word(DataRef at, unsigned i) { return (uint16_t)(cart8(layout_at(at, i)) | cart8(layout_at(at, i + 1)) << 8); }

/* the palette cycles, by the byte offsets their scripts keep: the table's
   words from $84:E000 and the frames' bytes and words from $84:E004, each to
   the bank's end */
#define PALETTE_CYCLES_BANK 0x84
#define PALETTE_CYCLES_ADDR 0xE000
#define PALETTE_FRAMES_ADDR 0xE004
#define PALETTE_CYCLE_BYTES (0x10000 - PALETTE_CYCLES_ADDR)
#define PALETTE_FRAME_BYTES (0x10000 - PALETTE_FRAMES_ADDR)

static uint16_t palette_cycle_words[PALETTE_CYCLE_BYTES];
static uint8_t palette_frame_bytes[PALETTE_FRAME_BYTES];
static uint16_t palette_frame_words[PALETTE_FRAME_BYTES];

static uint32_t palette_cycle_place(uint16_t addr, uint16_t at) { return cart_offset(PALETTE_CYCLES_BANK, (uint16_t)(addr + at)); }

uint16_t palette_cycle_script(uint8_t cycle) { return palette_cycle_table16((uint16_t)(cycle * 2u)); }

uint16_t palette_cycle_table16(uint16_t at)
{
    return at < PALETTE_CYCLE_BYTES ? palette_cycle_words[at] : cart16(palette_cycle_place(PALETTE_CYCLES_ADDR, at));
}

uint8_t palette_cycle_frame8(uint16_t at)
{
    return at < PALETTE_FRAME_BYTES ? palette_frame_bytes[at] : cart8(palette_cycle_place(PALETTE_FRAMES_ADDR, at));
}

uint16_t palette_cycle_frame16(uint16_t at)
{
    return at < PALETTE_FRAME_BYTES ? palette_frame_words[at] : cart16(palette_cycle_place(PALETTE_FRAMES_ADDR, at));
}

/* Mode7Rotate's sines, by their byte offset */
#define ROTATE_SINES_BANK 0x82
#define ROTATE_SINES_ADDR 0x87D3

static uint16_t rotate_sines[N];

static uint16_t rotate_sine_read(unsigned at) { return cart16(cart_offset(ROTATE_SINES_BANK, (uint16_t)(ROTATE_SINES_ADDR + at))); }

uint16_t rotate_sine_word(unsigned at) { return at < N ? rotate_sines[at] : rotate_sine_read(at); }

/* the palettes of 16 colours, by palette */
#define ACTOR_PALETTES_BANK 0x84
#define ACTOR_PALETTES_ADDR 0xB000
#define ROM_PALETTES_BANK 0x87
#define ROM_PALETTES_ADDR 0xFF40
#define PALETTE_COLOURS 16

static uint16_t actor_palettes[N][PALETTE_COLOURS], rom_palettes[N][PALETTE_COLOURS];

static uint16_t palette16_read(uint8_t bank, uint16_t addr, uint8_t n, unsigned i)
{
    return cart16(cart_offset(bank, (uint16_t)(addr + 32u * n + 2u * i)));
}

uint16_t actor_palette_colour(uint8_t n, unsigned i)
{
    return i < PALETTE_COLOURS ? actor_palettes[n][i] : palette16_read(ACTOR_PALETTES_BANK, ACTOR_PALETTES_ADDR, n, i);
}

uint16_t rom_palette_colour(uint8_t n, unsigned i)
{
    return i < PALETTE_COLOURS ? rom_palettes[n][i] : palette16_read(ROM_PALETTES_BANK, ROM_PALETTES_ADDR, n, i);
}

#define SHAKES_BANK 0x80
#define SHAKES_ADDR 0xBAA3
#define WOBBLES_ADDR 0xBA76

static ShakeEntry shakes[N];
static WobbleEntry wobbles[N];

ShakeEntry shake_entry(uint8_t at) { return shakes[at]; }
WobbleEntry wobble_entry(uint8_t at) { return wobbles[at]; }

#define HEALTH_MARKS_BANK 0x81
#define HEALTH_MARKS_ADDR 0xF58D

static uint8_t health_marks[N];

uint8_t health_mark_place(uint8_t n) { return health_marks[n]; }

/* the window effects' table sets, by set: the entries to the first that ends
   it (a count of 0), that one kept; the window's shape: the offset of its
   last pair, then its bytes to just past that pair */
#define WINDOW_TABLES_BANK 0x80
#define WINDOW_TABLE_SETS 0xBCBB
#define WINDOW_SHAPE_BANK 0x82
#define WINDOW_SHAPE_ADDR 0xBBAE
#define WINDOW_SET_ENTRIES 256  /* the entries a set is decoded to, at most */

typedef struct WindowSet {
    unsigned count;             /* the entries decoded */
    WindowTableEntry *entry;
} WindowSet;

static WindowSet window_sets[N];
static uint16_t window_shape_end;
static unsigned window_shape_bytes;
static uint8_t *window_shape;

static WindowTableEntry window_entry_read(uint8_t set, unsigned i)
{
    uint16_t at = (uint16_t)(cart16(cart_offset(WINDOW_TABLES_BANK, (uint16_t)(WINDOW_TABLE_SETS + set))) + 3u * i);
    uint32_t e = cart_offset(WINDOW_TABLES_BANK, (uint16_t)(WINDOW_TABLE_SETS + at));
    WindowTableEntry w = { cart8(e), cart16(e + 1) };

    return w;
}

static uint8_t window_shape_read(uint16_t at) { return cart8(cart_offset(WINDOW_SHAPE_BANK, (uint16_t)(WINDOW_SHAPE_ADDR + at))); }

WindowTableEntry window_table_entry(uint8_t set, unsigned i)
{
    return i < window_sets[set].count ? window_sets[set].entry[i] : window_entry_read(set, i);
}

uint16_t window_shape_last(void) { return window_shape_end; }
uint8_t window_shape_byte(uint16_t at) { return at < window_shape_bytes ? window_shape[at] : window_shape_read(at); }

void window_set_edges(uint8_t set, uint8_t left[PICTURE_LINES], uint8_t right[PICTURE_LINES])
{
    unsigned line = 0;
    uint16_t held = 0;

    for (unsigned i = 0; line < PICTURE_LINES; i++) {
        WindowTableEntry e = window_table_entry(set, i);

        if (!e.count)
            break;
        if (e.count & 0x80)
            fprintf(stderr, "data: window table set %02X has a run of a value each line\n", set);
        held = e.word;
        for (unsigned n = 0; n < (e.count & 0x7Fu) && line < PICTURE_LINES; n++, line++) {
            left[line] = (uint8_t)held;
            right[line] = (uint8_t)(held >> 8);
        }
    }
    for (; line < PICTURE_LINES; line++) {
        left[line] = (uint8_t)held;
        right[line] = (uint8_t)(held >> 8);
    }
}

#define WINDOW_FIRST_VALUE 0xF480   /* where the original kept a two-value set's first value ($7E), and its second after */

void window_set_second(uint8_t set, uint8_t second[PICTURE_LINES])
{
    unsigned line = 0;
    uint8_t held = 0;

    for (unsigned i = 0; line < PICTURE_LINES; i++) {
        WindowTableEntry e = window_table_entry(set, i);

        if (!e.count)
            break;
        if (e.count & 0x80 || (e.word & ~1u) != WINDOW_FIRST_VALUE)
            fprintf(stderr, "data: window table set %02X is not of two values\n", set);
        held = (uint8_t)(e.word & 1);
        for (unsigned n = 0; n < (e.count & 0x7Fu) && line < PICTURE_LINES; n++)
            second[line++] = held;
    }
    while (line < PICTURE_LINES)
        second[line++] = held;
}

/* the camera's windows, by the window's byte offset and the field's, and the
   scroll speeds, by their byte offset */
#define SCROLL_TABLES_BANK 0x80
#define CAMERA_WINDOWS_ADDR 0xC672
#define SCROLL_SPEEDS_ADDR 0xC6EA
#define CAMERA_WINDOW_FIELDS 16

static uint16_t camera_windows[N][CAMERA_WINDOW_FIELDS];
static uint32_t scroll_speeds[N];

static uint16_t camera_window_read(uint8_t w, unsigned field) { return cart16(cart_offset(SCROLL_TABLES_BANK, (uint16_t)(CAMERA_WINDOWS_ADDR + w + field))); }

uint16_t camera_window_word(uint8_t w, unsigned field)
{
    return field < CAMERA_WINDOW_FIELDS ? camera_windows[w][field] : camera_window_read(w, field);
}

uint32_t scroll_speed(uint8_t s) { return scroll_speeds[s]; }

/* the random lists, by list: the mask, then the entries (the mask's most, a
   byte, plus the entry's two bytes) */
#define RANDOM_LISTS_BANK 0x80
#define RANDOM_LISTS_ADDR 0xDCE7
#define RANDOM_LIST_BYTES (N + 2)

static uint8_t random_lists[N][RANDOM_LIST_BYTES];

static uint8_t random_list_read(uint8_t list, unsigned i)
{
    uint16_t at = cart16(cart_offset(RANDOM_LISTS_BANK, (uint16_t)(RANDOM_LISTS_ADDR + 2u * list)));

    return cart8(cart_offset(RANDOM_LISTS_BANK, (uint16_t)(RANDOM_LISTS_ADDR + at + i)));
}

uint8_t random_list_byte(uint8_t list, unsigned i) { return i < RANDOM_LIST_BYTES ? random_lists[list][i] : random_list_read(list, i); }

#define COLOUR_BANDS_BANK 0x80
#define COLOUR_BAND_COUNT_ADDR 0xBA7E
#define COLOUR_BAND_PAIRS_ADDR 0xBA7F

static uint8_t colour_bands_count;
static ColourBand colour_bands[N];

static ColourBand colour_band_read(unsigned i)
{
    uint32_t at = cart_offset(COLOUR_BANDS_BANK, (uint16_t)(COLOUR_BAND_PAIRS_ADDR + 2 * i));
    uint8_t value = cart8(at + 1);
    ColourBand b = { cart8(at), (uint8_t)(value & 0x1F), (uint8_t)(value >> 5) };

    return b;
}

uint8_t colour_band_count(void) { return colour_bands_count; }
ColourBand colour_band(unsigned i) { return i < N ? colour_bands[i] : colour_band_read(i); }

/* the picture lists: the list, its words and the parts are all read with the
   data bank $80 (the traces read $80:8909, $80:890F, $80:8911, $80:891B).
   Each list and picture is decoded the first time it is drawn, to its end
   (a part whose next byte is $FF) or PICTURE_PARTS_KEPT parts. */
#define PICTURE_LIST_BANK 0x80
#define PICTURE_PARTS_KEPT 32
#define PICTURE_SLOTS 8192      /* the pictures kept, a power of 2 */

typedef struct PictureParts {
    uint32_t key;               /* the list's word << 8 | the picture, plus 1; 0 an empty slot */
    uint8_t count;              /* parts decoded */
    uint8_t ended;              /* the picture ends after them */
    PicturePart *part;
} PictureParts;

static PictureParts pictures_kept[PICTURE_SLOTS];

/* the parts of the picture at `y`, up to `max` of them; returns how many, and whether its end was reached */
static unsigned picture_parts_read(uint16_t y, PicturePart *parts, unsigned max, int *ended)
{
    unsigned n = 0;
    uint16_t step = 0;

    *ended = 0;
    while (n < max) {
        uint32_t at = cart_offset(PICTURE_LIST_BANK, y);
        PicturePart *p = &parts[n++];

        p->address = cart16(at);
        p->source = source_at(cart8(cart_offset(PICTURE_LIST_BANK, (uint16_t)(y + 2))), cart16(at));
        p->bytes = cart16(cart_offset(PICTURE_LIST_BANK, (uint16_t)(y + 3)));
        if (step % 16) {
            static int told;

            if (!told++)
                fprintf(stderr, "data: a picture part %u video words after the one before is not whole tiles on\n", step);
        }
        p->tiles_on = (int16_t)((int16_t)step / 16);    /* the original's 16-bit address: a step past $7FFF goes back */
        y = (uint16_t)(y + 5);
        if (cart8(cart_offset(PICTURE_LIST_BANK, y)) == 0xFF) {
            *ended = 1;
            return n;
        }
        step = cart16(cart_offset(PICTURE_LIST_BANK, y));
        y = (uint16_t)(y + 2);
    }
    return n;
}

static uint16_t picture_at(uint16_t list, uint8_t picture)
{
    return cart16(cart_offset(PICTURE_LIST_BANK, (uint16_t)(list + 2u * picture)));
}

static const PictureParts *picture_kept(uint16_t list, uint8_t picture)
{
    uint32_t key = ((uint32_t)list << 8 | picture) + 1u;
    unsigned slot = (unsigned)((key * 2654435761u) >> 19) & (PICTURE_SLOTS - 1);

    for (unsigned tries = 0; tries < PICTURE_SLOTS; tries++, slot = (slot + 1) & (PICTURE_SLOTS - 1)) {
        PictureParts *k = &pictures_kept[slot];
        PicturePart parts[PICTURE_PARTS_KEPT];
        int ended;

        if (k->key == key)
            return k;
        if (k->key)
            continue;
        k->count = (uint8_t)picture_parts_read(picture_at(list, picture), parts, PICTURE_PARTS_KEPT, &ended);
        k->ended = (uint8_t)ended;
        k->part = alloc_or_die(k->count * sizeof *k->part);
        for (unsigned i = 0; i < k->count; i++)
            k->part[i] = parts[i];
        k->key = key;
        return k;
    }
    return NULL;
}

unsigned picture_parts(DataRef pictures, uint8_t picture, PicturePart *parts, unsigned max)
{
    uint16_t list = cart16(pictures.at);
    const PictureParts *k = picture_kept(list, picture);
    int ended;

    if (k && (k->ended || max <= k->count)) {
        unsigned n = max < k->count ? max : k->count;

        for (unsigned i = 0; i < n; i++)
            parts[i] = k->part[i];
        return n;
    }
    return picture_parts_read(picture_at(list, picture), parts, max, &ended);
}

/* IrisCloseTask (80:B263), through the data bank $80: the radius a closing
   iris starts at, by iris, at $80:DB87; its centre (x then y, words), by
   iris * 4, at $80:DB89 */
#define IRIS_BANK 0x80
#define IRIS_RADII_ADDR 0xDB87
#define IRIS_CENTRES_ADDR 0xDB89

static uint8_t iris_radii[N];
static uint16_t iris_centres[N][2];

uint8_t iris_radius(uint8_t iris) { return iris_radii[iris]; }

void iris_centre(uint8_t iris, uint16_t *x, uint16_t *y)
{
    *x = iris_centres[iris][0];
    *y = iris_centres[iris][1];
}

/* A per-line table's runs (each a count: its low 7 bits the lines, 0 meaning 128, bit 7 a value for each line, else
   one for them all; 0 ends) and their values, `bytes` each, low byte first: each line's value, the last held to the
   bottom */
static void table_lines(uint32_t at, unsigned bytes, uint16_t value[PICTURE_LINES])
{
    unsigned line = 0;
    uint16_t held = 0;

    while (line < PICTURE_LINES) {
        uint8_t count = cart8(at++);
        unsigned lines = count & 0x7F ? count & 0x7Fu : 0x80u;

        if (!count)
            break;
        for (unsigned n = 0; n < lines && line < PICTURE_LINES; n++) {
            if (n == 0 || count & 0x80) {
                held = bytes == 2 ? cart16(at) : cart8(at);
                at += bytes;
            }
            value[line++] = held;
        }
    }
    while (line < PICTURE_LINES)
        value[line++] = held;
}

#define LEVEL_LINES_BANK 0x80

static uint16_t level_lines[LEVEL_LINE_TABLES][PICTURE_LINES];

const uint16_t *level_line_values(LevelLineTable table) { return level_lines[table]; }

/* the text bands: their table and the band pairs' bytes */
#define TEXT_BANDS_BANK 0x80
#define TEXT_BANDS_TABLE 0xCEEF
#define TEXT_BANDS_BUFFER 0x1C9E    /* the original's first buffer of the bands' bytes, which the table's entries name */
#define TEXT_BAND_ROWS_A 0xCF87
#define TEXT_BAND_ROWS_B 0xCF8B

static uint8_t text_bands[PICTURE_LINES];
static uint8_t text_band_rows_a[N], text_band_rows_b[N];

const uint8_t *text_band_of_line(void) { return text_bands; }
uint8_t text_band_row_a(uint8_t step) { return text_band_rows_a[step]; }
uint8_t text_band_row_b(uint8_t step) { return text_band_rows_b[step]; }

/* a page of text: its first byte the lines, then per line the attribute, the
   length and the characters; each line's place the next word of the list */
unsigned text_page_begin(DataRef *page)
{
    unsigned lines = cart8(page->at);

    page->at++;
    return lines;
}

TextPageLine text_page_line(DataRef *page, DataRef *places)
{
    TextPageLine l;
    uint32_t at = page->at;

    l.at = cart16(places->at);
    places->at += 2;
    l.attribute = cart8(at);
    l.length = cart8(at + 1);
    l.chars = cart_at(at + 2);
    page->at = at + 2u + l.length;
    return l;
}

/* ---- the decoder ---- */

static void nmi_tables_decode(void)
{
    for (unsigned i = 0; i < TEXT_PARTS; i++) {
        uint8_t y = cart8(cart_offset(NMI_TABLES_BANK, (uint16_t)(TEXT_PARTS_ADDR + i)));
        uint32_t e = cart_offset(NMI_TABLES_BANK, (uint16_t)(TEXT_PARTS_ADDR + y));

        text_parts[i].from = (uint16_t)(cart16(e + 2) - 0xD800);    /* in bank $7E, from the text map's start */
        text_parts[i].bytes = cart16(e + 4);
        text_parts[i].to = video_places_of(cart16(e), text_parts[i].bytes / 2u, 0);
    }
    for (unsigned n = 1; n <= NUMBERED_UPLOADS; n++) {
        uint8_t x = cart8(cart_offset(NMI_TABLES_BANK, (uint16_t)(NUMBERED_INDEX_ADDR + n)));
        uint32_t e = cart_offset(NMI_TABLES_BANK, (uint16_t)(NUMBERED_ADDR + x));
        uint8_t mode = cart8(e + 3), reg = cart8(e + 4);
        NumberedUpload *u = &numbered_uploads[n];

        u->source = source_at(cart8(e + 7), cart16(e + 5));
        u->bytes = (uint16_t)(cart8(e + 8) | cart8(e + 9) << 8);
        u->to = video_places_of(cart16(e + 1), mode == 1 ? u->bytes / 2u : u->bytes, mode == 1 ? 0 : reg == 0x19 ? 2 : 1);
    }
}

static void window_tables_decode(void)
{
    for (unsigned set = 0; set < N; set++) {
        WindowTableEntry e[WINDOW_SET_ENTRIES];
        WindowSet *w = &window_sets[set];
        unsigned n = 0;

        while (n < WINDOW_SET_ENTRIES) {
            e[n] = window_entry_read((uint8_t)set, n);
            if (!e[n++].count)
                break;
        }
        w->entry = alloc_or_die(n * sizeof *w->entry);
        for (unsigned i = 0; i < n; i++)
            w->entry[i] = e[i];
        w->count = n;
    }
    window_shape_end = cart16(cart_offset(WINDOW_SHAPE_BANK, WINDOW_SHAPE_ADDR));
    window_shape_bytes = (unsigned)window_shape_end + 2u;
    window_shape = alloc_or_die(window_shape_bytes);
    for (unsigned at = 0; at < window_shape_bytes; at++)
        window_shape[at] = window_shape_read((uint16_t)at);
}

static void text_bands_decode(void)
{
    uint32_t at = cart_offset(TEXT_BANDS_BANK, TEXT_BANDS_TABLE);
    unsigned line = 0;
    uint8_t held = 0;

    /* runs of a count (bit 7: the next band each line) and the band's place in the buffer */
    while (line < PICTURE_LINES) {
        uint8_t count = cart8(at);
        unsigned lines = count & 0x7F ? count & 0x7Fu : 0x80u, first = (uint16_t)(cart16(at + 1) - TEXT_BANDS_BUFFER);

        if (!count)
            break;
        for (unsigned n = 0; n < lines && line < PICTURE_LINES; n++) {
            held = (uint8_t)(count & 0x80 ? first + n : first);
            text_bands[line++] = held;
        }
        at += 3;
    }
    while (line < PICTURE_LINES)
        text_bands[line++] = held;
}

void video_tables_decode(void)
{
    static const struct { uint16_t address; uint8_t bytes; } line_tables[LEVEL_LINE_TABLES] = {
        [LEVEL6_LAYERS_LINES] = { 0xB99E, 1 }, [LEVEL11_MODE_LINES] = { 0xB9C3, 1 },
        [LEVEL11_BG3_Y_LINES] = { 0xB9CA, 2 }, [LEVEL11_LAYERS_LINES] = { 0xB9D4, 1 },
    };

    for (unsigned step = 0; step < QUARTER_SINE_STEPS; step++)
        quarter_sines[step] = cart8(cart_offset(QUARTER_SINE_BANK, QUARTER_SINE_ADDR) + 2u * step);
    for (unsigned i = 0; i < VRAM_COPIES; i++)
        copies[i] = copy_read(i);
    nmi_tables_decode();
    for (unsigned l = 0; l < TEXT_LAYOUTS; l++)
        text_layouts[l].at = cart_offset(TEXT_LAYOUTS_BANK, cart16(cart_offset(TEXT_LAYOUTS_BANK, (uint16_t)(TEXT_LAYOUTS_ADDR + l))));
    for (unsigned at = 0; at < PALETTE_CYCLE_BYTES; at++)
        palette_cycle_words[at] = cart16(palette_cycle_place(PALETTE_CYCLES_ADDR, (uint16_t)at));
    for (unsigned at = 0; at < PALETTE_FRAME_BYTES; at++) {
        palette_frame_bytes[at] = cart8(palette_cycle_place(PALETTE_FRAMES_ADDR, (uint16_t)at));
        palette_frame_words[at] = cart16(palette_cycle_place(PALETTE_FRAMES_ADDR, (uint16_t)at));
    }
    for (unsigned i = 0; i < N; i++) {
        uint8_t b = (uint8_t)i;
        uint32_t e;

        palette_sequence_sets[i] = palette_sequence_read(PALETTE_SEQUENCE_SETS, i);
        palette_sequence_frame_counts[i] = palette_sequence_read(PALETTE_SEQUENCE_FRAMES, i);
        mode7_rows[i] = cart8(cart_offset(VIDEO_BANK_81, (uint16_t)(MODE7_ROWS + b)));
        mode7_sines[i] = mode7_sine_read(i);
        level_palette_counts[i] = lp8(lp8((uint16_t)i));
        for (unsigned s = 0; s < N; s++)
            level_palette_sets[i][s] = lp8((uint16_t)(lp8((uint16_t)i) + 1u + s));
        rotate_sines[i] = rotate_sine_read(i);
        for (unsigned c = 0; c < PALETTE_COLOURS; c++) {
            actor_palettes[i][c] = palette16_read(ACTOR_PALETTES_BANK, ACTOR_PALETTES_ADDR, b, c);
            rom_palettes[i][c] = palette16_read(ROM_PALETTES_BANK, ROM_PALETTES_ADDR, b, c);
        }
        e = cart_offset(SHAKES_BANK, (uint16_t)(SHAKES_ADDR + b));
        shakes[i] = (ShakeEntry){ cart8(e), cart8(e + 1), cart8(e + 2), cart8(e + 3) };
        e = cart_offset(SHAKES_BANK, (uint16_t)(WOBBLES_ADDR + b));
        wobbles[i] = (WobbleEntry){ cart8(e), cart8(e + 1), cart8(e + 2), cart8(e + 3) };
        health_marks[i] = cart8(cart_offset(HEALTH_MARKS_BANK, (uint16_t)(HEALTH_MARKS_ADDR + b)));
        for (unsigned f = 0; f < CAMERA_WINDOW_FIELDS; f++)
            camera_windows[i][f] = camera_window_read(b, f);
        e = cart_offset(SCROLL_TABLES_BANK, (uint16_t)(SCROLL_SPEEDS_ADDR + b));
        scroll_speeds[i] = (uint32_t)cart16(e) | (uint32_t)cart16(e + 2) << 16;
        for (unsigned r = 0; r < RANDOM_LIST_BYTES; r++)
            random_lists[i][r] = random_list_read(b, r);
        colour_bands[i] = colour_band_read(i);
        iris_radii[i] = cart8(cart_offset(IRIS_BANK, (uint16_t)(IRIS_RADII_ADDR + b)));
        e = cart_offset(IRIS_BANK, (uint16_t)(IRIS_CENTRES_ADDR + (uint8_t)(b << 2)));
        iris_centres[i][0] = cart16(e);
        iris_centres[i][1] = cart16(e + 2);
        text_band_rows_a[i] = cart8(cart_offset(TEXT_BANDS_BANK, (uint16_t)(TEXT_BAND_ROWS_A + b)));
        text_band_rows_b[i] = cart8(cart_offset(TEXT_BANDS_BANK, (uint16_t)(TEXT_BAND_ROWS_B + b)));
    }
    colour_bands_count = cart8(cart_offset(COLOUR_BANDS_BANK, COLOUR_BAND_COUNT_ADDR));
    window_tables_decode();
    for (unsigned t = 0; t < LEVEL_LINE_TABLES; t++)
        table_lines(cart_offset(LEVEL_LINES_BANK, line_tables[t].address), line_tables[t].bytes, level_lines[t]);
    text_bands_decode();
}
