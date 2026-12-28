/* main.c: convert ROM OUT: game.dat as the game's first launch makes it, and its MD5 and size as data_md5.h has them
   (release/build.sh checks the two) */
#include <stdio.h>
#include <stdlib.h>

#include "convert.h"
#include "setup.h"
#include "video/view.h"

View view;                              /* the data's readers name it; no decoder reads it */

int main(int argc, char **argv)
{
    static uint8_t rom[CART_SIZE + 0x200];
    uint8_t *data, d[16];
    char md5[33];
    setup_md5 m;
    size_t bytes, n = 0;
    FILE *f;

    if (argc != 3 || !(f = fopen(argv[1], "rb")) || ((n = fread(rom, 1, sizeof rom, f)) != CART_SIZE && n != sizeof rom)) {
        fprintf(stderr, "usage: convert ROM OUT (ROM: %u bytes, or with a copier's 512 before them)\n", CART_SIZE);
        return 1;
    }
    fclose(f);
    data = aladdin_convert(rom + (n - CART_SIZE), &bytes);
    if (!data)
        return 1;
    if (!(f = fopen(argv[2], "wb")) || fwrite(data, 1, bytes, f) != bytes || fclose(f)) {
        fprintf(stderr, "convert: cannot write %s\n", argv[2]);
        return 1;
    }
    setup_md5_init(&m);
    setup_md5_update(&m, data, bytes);
    setup_md5_final(&m, d);
    setup_md5_hex(d, md5);
    printf("#define ALADDIN_DATA_MD5 \"%s\"\n#define ALADDIN_DATA_SIZE %zuu\n", md5, bytes);
    return 0;
}
