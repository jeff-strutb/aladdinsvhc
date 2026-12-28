/*
 * data.c: game.dat, loaded once: the game's tables and streams, made from the player's own ROM on the first launch
 * (native/setup) and put here into data/'s tables.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "data/data.h"
#include "data/store.h"

static const uint8_t *file;
static size_t file_bytes;

void data_give(const void *game_dat, size_t bytes)
{
    file = game_dat;
    file_bytes = bytes;
}

static void fail(const char *why)
{
    fprintf(stderr, "game.dat %s\n", why);
    exit(1);
}

void data_load(void)
{
    static const struct { const char *name; void (*store)(Store *); } tables[] = {
#define SECTION(n) { #n, n##_store },
#include "data/sections.def"
#undef SECTION
    };
    GameDataHead head;

    if (file_bytes < sizeof head)
        fail("is not there");
    memcpy(&head, file, sizeof head);
    if (head.magic != GAME_DATA_MAGIC || head.version != GAME_DATA_VERSION || head.bytes != file_bytes ||
        head.sections > (head.bytes - sizeof head) / sizeof(GameDataEntry))
        fail("is not this game's");
    for (size_t i = 0; i < sizeof tables / sizeof tables[0]; i++) {
        Store s = { 0, 0, 0, 0 };

        for (uint32_t k = 0; k < head.sections; k++) {
            GameDataEntry e;

            memcpy(&e, file + sizeof head + k * sizeof e, sizeof e);
            if (strncmp(e.name, tables[i].name, SECTION_NAME) == 0 && e.offset <= head.bytes &&
                e.bytes <= head.bytes - e.offset) {
                s.bytes = (uint8_t *)file + e.offset;     /* (only read) */
                s.cap = e.bytes;
            }
        }
        if (!s.bytes)
            fail("lacks a section");
        tables[i].store(&s);
        if (s.len != s.cap)
            fail("has a section of another size");
    }
}
