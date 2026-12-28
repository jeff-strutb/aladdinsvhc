/*
 * level_pictures.c: takes in level_pictures.dat, the file of every level's picture (video/level_picture.c makes it on the first
 * launch; the format is there). The whole file is refused when its size, format, picture size or hash is not right.
 */
#include <stdlib.h>
#include <string.h>

#include "game/beaten.h"
#include "video/level_picture.h"

#define PIXELS (LEVEL_PICTURE_W * LEVEL_PICTURE_H)

static uint32_t fnv(uint32_t h, const uint8_t *p, size_t n)
{
    while (n--)
        h = (h ^ *p++) * 16777619u;
    return h;
}

static uint32_t get32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static uint32_t *pictures;      /* BEATEN_LEVELS pictures in the list's order */
static unsigned pictured[BEATEN_LEVELS];

int LevelPicturesGive(const uint8_t *raw, size_t bytes)
{
    if (bytes != LEVEL_PICTURES_BYTES || memcmp(raw, "LPIC", 4) || get32(raw + 4) != LEVEL_PICTURES_VERSION || get32(raw + 8) != BEATEN_LEVELS ||
        get32(raw + 12) != LEVEL_PICTURE_W || get32(raw + 16) != LEVEL_PICTURE_H || get32(raw + bytes - 4) != fnv(2166136261u, raw, bytes - 4))
        return 0;
    if (!pictures)
        pictures = malloc((size_t)BEATEN_LEVELS * PIXELS * sizeof *pictures);
    if (!pictures)
        return 0;
    for (unsigned i = 0; i < BEATEN_LEVELS; i++) {
        const uint8_t *at = raw + 20 + (size_t)i * (4 + 4 * PIXELS);

        pictured[i] = get32(at);
        for (unsigned k = 0; k < PIXELS; k++)
            pictures[(size_t)i * PIXELS + k] = get32(at + 4 + 4 * k);
    }
    return 1;
}

const uint32_t *LevelPictureOf(unsigned level)
{
    if (pictures)
        for (unsigned i = 0; i < BEATEN_LEVELS; i++)
            if (pictured[i] == level)
                return pictures + (size_t)i * PIXELS;
    return NULL;
}
