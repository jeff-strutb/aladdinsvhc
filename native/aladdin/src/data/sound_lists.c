/*
 * sound_lists.c: the sound upload lists (a shared format, data.h): each list's blocks, the ending block (length 0, its
 * address the driver's start) kept last; a block's bytes are in the pool.
 */
#include "data/data.h"
#include "data/pool.h"
#include "data/store.h"

#define LIST_ENTRIES 55

typedef struct ListBlock { uint16_t to, length; uint32_t bytes; } ListBlock;
typedef struct SoundList {
    int blocks;                 /* its blocks before the end; -1 for an entry the cartridge leaves empty */
    uint32_t count;             /* blocks + 1, or 0 */
    ListBlock *block;
} SoundList;

static SoundList lists[LIST_ENTRIES];

void sound_lists_store(Store *s)
{
    for (unsigned i = 0; i < LIST_ENTRIES; i++) {
        STORE(s, lists[i].blocks);
        store_list(s, &lists[i].block, sizeof(ListBlock), &lists[i].count);
    }
}

int sound_list_blocks(unsigned list)
{
    return list < LIST_ENTRIES ? lists[list].blocks : -1;
}

/* past the list's blocks, its end, as the original's walk stopped there */
SoundBlock sound_list_block(unsigned list, unsigned block)
{
    SoundBlock out = {0, 0, 0};
    const ListBlock *b;

    if (list >= LIST_ENTRIES || lists[list].blocks < 0)
        return out;
    b = &lists[list].block[block < (unsigned)lists[list].blocks ? block : (unsigned)lists[list].blocks];
    out.to = b->to;
    out.length = b->length;
    out.bytes = pool_ptr(b->bytes);
    return out;
}

uint16_t sound_list_start(unsigned list)
{
    if (list >= LIST_ENTRIES || lists[list].blocks < 0)
        return 0;
    return lists[list].block[lists[list].blocks].to;
}
