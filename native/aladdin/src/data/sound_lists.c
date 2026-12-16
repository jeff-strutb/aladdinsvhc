/*
 * sound_lists.c: the sound upload lists (a shared format, data.h). The table at $85:8000 has 3 bytes
 * a list: the list's address (bit 15 dropped) and its bank (bit 7 set). A
 * list is blocks of a length word, a sound-memory address word and the
 * bytes; a length of 0 ends it, its address where the driver goes on. The
 * original reads a list straight on across a bank's end (its Y steps the
 * bank), so a list is contiguous in the image.
 *
 * Each list is decoded once into its blocks, the ending block (length 0, its
 * address the driver's start) kept last.
 */
#include <stdio.h>
#include <stdlib.h>

#include "data/data.h"
#include "data/data_internal.h"

#define LISTS_BANK 0x85
#define LISTS_ADDR 0x8000
#define LIST_ENTRIES 55         /* $85:8000 to $85:80A4: the driver's list starts at $85:80A5 */
#define IMAGE_BYTES 0x140000u   /* a list that runs this far without its end is not a list */

typedef struct SoundList {
    int blocks;                 /* its blocks before the end; -1 for an entry the cartridge leaves empty */
    SoundBlock *block;          /* blocks + 1 of them, the last its end */
} SoundList;

static SoundList lists[LIST_ENTRIES];

static int list_at(unsigned list, uint32_t *at)
{
    uint32_t e = cart_offset(LISTS_BANK, LISTS_ADDR) + 3 * list;
    uint16_t addr = cart16(e);
    uint8_t bank = cart8(e + 2);

    if (addr == 0 && bank == 0)
        return -1;
    *at = cart_offset((uint8_t)(bank | 0x80), (uint16_t)(addr | 0x8000));
    return 0;
}

void sound_lists_decode(void)
{
    for (unsigned list = 0; list < LIST_ENTRIES; list++) {
        SoundList *l = &lists[list];
        uint32_t start, at, walked = 0;
        int n = 0;
        uint16_t len;

        l->blocks = -1;
        l->block = NULL;
        if (list_at(list, &start))
            continue;
        at = start;
        while ((len = cart16(at)) != 0) {
            at += 4u + len;
            walked += 4u + len;
            if (walked > IMAGE_BYTES) {
                fprintf(stderr, "data: sound list %u has no end\n", list);
                exit(1);
            }
            n++;
        }
        l->block = malloc(((size_t)n + 1) * sizeof *l->block);
        if (!l->block) {
            fprintf(stderr, "data: no memory for sound list %u\n", list);
            exit(1);
        }
        at = start;
        for (int i = 0; i <= n; i++) {
            SoundBlock *b = &l->block[i];

            b->length = cart16(at);
            b->to = cart16(at + 2);
            b->bytes = cart_at(at + 4);
            at += 4u + b->length;
        }
        l->blocks = n;
    }
}

int sound_list_blocks(unsigned list)
{
    return list < LIST_ENTRIES ? lists[list].blocks : -1;
}

/* past the list's blocks, its end, as the original's walk stopped there */
SoundBlock sound_list_block(unsigned list, unsigned block)
{
    SoundBlock none = {0, 0, 0};
    const SoundList *l;

    if (list >= LIST_ENTRIES || lists[list].blocks < 0)
        return none;
    l = &lists[list];
    return l->block[block < (unsigned)l->blocks ? block : (unsigned)l->blocks];
}

uint16_t sound_list_start(unsigned list)
{
    if (list >= LIST_ENTRIES || lists[list].blocks < 0)
        return 0;
    return lists[list].block[lists[list].blocks].to;
}
