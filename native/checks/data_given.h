/* data_given.h: the game's data given to a check's own program, as native/setup gives it to the game: game.dat and, where the
 * check takes them, level_pictures.dat, from the folder DATA_TEST_DIR (native/checks/data.sh makes one and names it). */
#include <stdio.h>
#include <stdlib.h>

#include "data/data.h"

static void *data_file(const char *name, size_t *n)
{
    const char *dir = getenv("DATA_TEST_DIR");
    char full[4096];
    FILE *f;
    void *p;

    snprintf(full, sizeof full, "%s/%s", dir ? dir : ".", name);
    if (!(f = fopen(full, "rb"))) {
        fprintf(stderr, "no %s (DATA_TEST_DIR)\n", full);
        exit(1);
    }
    fseek(f, 0, SEEK_END);
    *n = (size_t)ftell(f);
    rewind(f);
    p = malloc(*n + 1);
    *n = fread(p, 1, *n, f);
    fclose(f);
    return p;
}

static void data_given(void)
{
    size_t n;
    void *p = data_file("game.dat", &n);

    data_give(p, n);
    data_load();
}
