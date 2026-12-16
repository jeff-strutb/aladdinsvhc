/* sound_lists.c: decodes data/sound_lists.c's lists (convert.h). The table at $85:8000 has 3 bytes a list: the
   list's address (bit 15 dropped) and its bank (bit 7 set). A list is blocks of a length word, a sound-memory address
   word and the bytes; a length of 0 ends it. A list is read straight on across a bank's end. */
#include "data/sound_lists.c"
#include <stdio.h>
#include <stdlib.h>
#include "convert.h"

#define LISTS_BANK 0x85
#define LISTS_ADDR 0x8000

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
        l->count = 0;
        l->block = NULL;
        if (list_at(list, &start))
            continue;
        at = start;
        while ((len = cart16(at)) != 0) {
            at += 4u + len;
            walked += 4u + len;
            if (walked > CART_SIZE) {
                fprintf(stderr, "convert: sound list %u has no end\n", list);
                exit(1);
            }
            n++;
        }
        l->count = (uint32_t)n + 1u;
        l->block = convert_alloc(l->count * sizeof *l->block);
        at = start;
        for (int i = 0; i <= n; i++) {
            ListBlock *b = &l->block[i];

            b->length = cart16(at);
            b->to = cart16(at + 2);
            b->bytes = pool_ref(at + 4, b->length);
            at += 4u + b->length;
        }
        l->blocks = n;
    }
}
