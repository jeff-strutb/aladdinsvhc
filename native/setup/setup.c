/*
 * setup.c: the player's ROM made into the game's data folder, and that folder and the saves' found again (setup.h).
 *
 * The folder is made beside its place (data.new) and renamed when it is whole, so a setup that stops partway, or an
 * app closed in the middle of one, leaves the old data or none.
 */
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <pthread.h>
#endif

#include "convert/convert.h"
#include "convert/data_md5.h"
#include "data/data.h"
#include "setup.h"

#define DATA "game.dat"
#define KEPT "cartridge.bin"
#define DONE "setup.txt"
enum { ROM_SIZE = CART_SIZE, COPIER_HEADER = 0x200, TITLE_AT = 0x7FC0 };

/* ---- the ROM ------------------------------------------------------------------------------ */
static void md5_of(const uint8_t *p, size_t n, char hex[33])
{
    setup_md5 m;
    uint8_t d[16];

    setup_md5_init(&m);
    setup_md5_update(&m, p, n);
    setup_md5_final(&m, d);
    setup_md5_hex(d, hex);
}

/* the ROM, read, without a copier's header, when it is the dump the game is made from; else NULL. What it is, in out */
static uint8_t *load_rom(const char *path, SetupCheck *out)
{
    size_t n = 0, skip;
    uint8_t *r;
    char md5[33];

    memset(out, 0, sizeof *out);
    if (setup_file_size(path) > 16 * (uint64_t)ROM_SIZE) {          /* (not read whole to say so) */
        snprintf(out->note, sizeof out->note, "This is not " SETUP_ROM_NAME " (a 1.25 MB SNES ROM).");
        return NULL;
    }
    if (!(r = setup_read_file(path, &n))) {
        snprintf(out->note, sizeof out->note, "The file could not be read.");
        return NULL;
    }
    md5_of(r, n, out->md5);
    skip = n == ROM_SIZE + COPIER_HEADER ? COPIER_HEADER : 0;
    md5_of(r + skip, n - skip, md5);
    if (n - skip == ROM_SIZE && !strcmp(md5, SETUP_ROM_MD5)) {
        out->ok = 1;
        if (skip) {
            memmove(r, r + skip, ROM_SIZE);
            snprintf(out->note, sizeof out->note, SETUP_ROM_NAME ", with a copier's 512-byte header: without it, its MD5 is %s.", md5);
        } else {
            snprintf(out->note, sizeof out->note, SETUP_ROM_NAME ".");
        }
        return r;
    }
    if (n > 4 && !memcmp(r, "PK\3\4", 4))
        snprintf(out->note, sizeof out->note, "This is a zip: unzip it and choose the ROM that is in it.");
    else if (n - skip == ROM_SIZE && !memcmp(r + skip + TITLE_AT, "ALADDIN", 7))
        snprintf(out->note, sizeof out->note, "This is another version of the game, or a changed copy. Only " SETUP_ROM_NAME " is supported: "
                 "the European and Japanese cartridges are not.");
    else
        snprintf(out->note, sizeof out->note, "This is not " SETUP_ROM_NAME " (a 1.25 MB SNES ROM).");
    free(r);
    return NULL;
}

int setup_check_rom(const char *path, SetupCheck *out)
{
    free(load_rom(path, out));
    return out->ok;
}

/* ---- the folder -------------------------------------------------------------------------- */
enum { NONE, OLD, READY };                  /* no data; another version of the game converted it; play */
static char s_dir[2048];                    /* the data folder */
static char s_from[2048];                   /* another copy's, to be taken */
static uint8_t *s_pack;                     /* this version's data, whole and checked */

const char *setup_data_dir(void) { return s_dir; }

static uint64_t size_in(const char *dir, const char *name)
{
    char p[2300];

    setup_join(p, sizeof p, dir, name);
    return setup_file_size(p);
}

static int state(const char *dir)
{
    char p[2300], *t;
    size_t n = 0;
    int same;

    if (size_in(dir, KEPT) != ROM_SIZE)
        return NONE;
    setup_join(p, sizeof p, dir, DONE);
    if (!(t = setup_read_file(p, &n)))
        return OLD;
    same = n >= 6 + 32 && !memcmp(t, "build=", 6) && !memcmp(t + 6, ALADDIN_DATA_MD5, 32);
    free(t);
    return same && size_in(dir, DATA) == ALADDIN_DATA_SIZE ? READY : OLD;
}

static int can_write(const char *dir)
{
    char p[2300];
    int ok;

    setup_join(p, sizeof p, dir, ".aladdin-write");
    ok = setup_mkdirs(dir) && setup_write_file(p, "x", 1);
    setup_rmtree(p);
    return ok;
}

/* the player's own notes, of the folders played from last */
#define NOTE_DATA "data-folder.txt"
#define NOTE_SAVES "save-folder.txt"

/* the player's own folder, or NULL for a scripted run in the player's real home */
static const char *own_folder(void)
{
    const char *e = getenv("ALADDIN_HOMEDIR");

    return setup_go && !(e && e[0]) ? NULL : setup_home();
}

static int noted(const char *name, char *out, size_t n)
{
    char p[2300], *t;
    size_t k = 0;

    if (!own_folder())
        return 0;
    setup_join(p, sizeof p, own_folder(), name);
    if (!(t = setup_read_file(p, &k)))
        return 0;
    if (k >= n)
        k = 0;
    memcpy(out, t, k);
    out[k] = 0;
    free(t);
    return k > 0;
}

static void note(const char *name, const char *dir)
{
    char p[2300], was[2048];

    if (!own_folder() || (noted(name, was, sizeof was) && !strcmp(was, dir)) || !setup_mkdirs(own_folder()))
        return;
    setup_join(p, sizeof p, own_folder(), name);
    setup_write_file(p, dir, strlen(dir));
}

static int s_near;                          /* s_from is named already: the game's own data or the player's own folder's */

static void find(void)
{
    const char *e = getenv("ALADDIN_DATADIR"), *home = own_folder();
    char own[2048] = "";
    int now;

    s_near = 0;
    if (e && e[0]) {
        snprintf(s_dir, sizeof s_dir, "%s", e);
        return;
    }
    setup_join(s_dir, sizeof s_dir, setup_beside(), "data");
    if (home)
        setup_join(own, sizeof own, home, "data");
    now = state(s_dir);
    if (now == READY || !own[0])
        return;
    if (!can_write(setup_beside())) {
        if (now == OLD && state(own) == NONE) {
            snprintf(s_from, sizeof s_from, "%s", s_dir);
            s_near = 1;
        }
        snprintf(s_dir, sizeof s_dir, "%s", own);
    } else if (now == OLD) {
        return;
    } else if (state(own) != NONE && !setup_rename(own, s_dir)) {   /* (on another disk: copied) */
        snprintf(s_from, sizeof s_from, "%s", own);
        s_near = 1;
    }
}

/* ---- the saves ----------------------------------------------------------------------------- */
static int is_save(const char *name)
{
    size_t n = strlen(name);

    return name[0] != '.' && strcmp(name, "log.txt") && strcmp(name, NOTE_DATA) && strcmp(name, NOTE_SAVES) &&
           !(n >= 4 && !strcmp(name + n - 4, ".new"));
}

typedef struct { const char *from, *to; int found, failed; } Carry;

static void carry_one(void *ctx, const char *name)
{
    Carry *c = ctx;
    char p[2300], t[2300];
    size_t n = 0;
    void *d;

    if (!is_save(name))
        return;
    c->found++;
    if (!c->to)
        return;
    setup_join(p, sizeof p, c->from, name);
    setup_join(t, sizeof t, c->to, name);
    d = setup_read_file(p, &n);
    if ((!d && setup_file_size(p)) || !setup_write_file(t, d ? d : "", n))
        c->failed++;
    free(d);
}

static int has_saves(const char *dir)
{
    Carry c = { dir, NULL, 0, 0 };

    return dir && dir[0] && setup_each_file(dir, carry_one, &c) && c.found;
}

/* the folder `dir` with a copy of the saves in `from` (NULL: none), under another name until they are all there; one that
 * is there already is kept as saves.old. 1 when it is */
static int bring(const char *dir, const char *from)
{
    char made[2100], old[2100];
    Carry c = { from, made, 0, 0 };

    snprintf(made, sizeof made, "%s.new", dir);
    snprintf(old, sizeof old, "%s.old", dir);
    if (!setup_rmtree(made) || !setup_mkdirs(made))
        return 0;
    if (!from || (setup_each_file(from, carry_one, &c) && !c.failed)) {
        if (setup_exists(dir) && (!setup_rmtree(old) || !setup_rename(dir, old))) {
            setup_rmtree(made);
            return 0;
        }
        if (setup_rename(made, dir)) {
            if (from)
                fprintf(stderr, "Aladdin: the saves in %s are copied to %s\n", from, dir);
            return 1;
        }
        setup_rename(old, dir);
    }
    setup_rmtree(made);
    return 0;
}

/* those of a game of the Builder: in the game's own folder, in one it made by itself, or in the player's own */
static const char *old_saves(void)
{
    const char *from;
    int i;

    for (i = 0; (i == 0 || own_folder()) && (from = setup_old_saves(i)) != NULL; i++)
        if (has_saves(from))
            return from;
    return has_saves(own_folder()) ? own_folder() : NULL;
}

static char s_saves[2048];
const char *setup_save_dir(void) { return s_saves; }

/* the saves' folder: found or made, and told to the engine */
static void saves(void)
{
    const char *e = getenv("PORT_SAVEDIR");
    char last[2048], own[2048] = "", beside[2048];
    int known, there;

    if (e && e[0]) {
        snprintf(s_saves, sizeof s_saves, "%s", e);
        return;
    }
    known = noted(NOTE_SAVES, last, sizeof last) && setup_is_dir(last);
    if (own_folder())
        setup_join(own, sizeof own, own_folder(), "saves");
    setup_join(beside, sizeof beside, setup_beside(), "saves");
    there = setup_is_dir(beside);
    if (there ? can_write(beside) : can_write(setup_beside())) {
        /* its own; made the first time; and what was played while it could not be written comes over */
        if ((there && !(known && !strcmp(last, own))) || bring(beside, known ? last : old_saves()))
            snprintf(s_saves, sizeof s_saves, "%s", beside);
    }
    if (!s_saves[0] && known && can_write(last))            /* (another copy's, or the player's own) */
        snprintf(s_saves, sizeof s_saves, "%s", last);
    if (!s_saves[0] && own[0] && (known || !setup_is_dir(own) ? bring(own, known ? last : old_saves()) : 1))
        snprintf(s_saves, sizeof s_saves, "%s", own);
    if (!s_saves[0]) {
        fprintf(stderr, "Aladdin: no folder for the saves can be written\n");
        return;
    }
    note(NOTE_SAVES, s_saves);
#ifdef _WIN32
    _putenv_s("PORT_SAVEDIR", s_saves);
#else
    setenv("PORT_SAVEDIR", s_saves, 1);
#endif
}

/* ---- the work ----------------------------------------------------------------------------- */
typedef struct {
    SetupProgress cb;
    void *ctx;
    volatile int *cancel;
    char *err;
    size_t n;
} Job;

static void say(Job *j, double f, const char *s)
{
    if (j->cb)
        j->cb(j->ctx, f, s);
}

static int go_on(Job *j)
{
    if (!j->cancel || !*j->cancel)
        return 1;
    setup_error(j->err, j->n, "The setup was stopped.");
    return 0;
}

static int put(Job *j, const char *dir, const char *name, const void *p, size_t n)
{
    char path[2300];

    setup_join(path, sizeof path, dir, name);
    if (setup_write_file(path, p, n))
        return 1;
    setup_error(j->err, j->n, "%s could not be written. Is there enough free space? The game's data takes about 6 MB.", path);
    return 0;
}

static int is_the_data(const uint8_t *p, size_t n, char md5[33])
{
    md5_of(p, n, md5);
    return n == ALADDIN_DATA_SIZE && !strcmp(md5, ALADDIN_DATA_MD5);
}

/* the ROM made into the data, s_pack, which is always the same: once in a run of the program (convert/convert.h) */
static int convert(Job *j, const uint8_t *rom)
{
    char md5[33];
    size_t n = 0;

    say(j, 0.3, "Converting the game's data");
    if (!s_pack) {
        if (!(s_pack = aladdin_convert(rom, &n))) {
            setup_error(j->err, j->n, "The game's data could not be converted. Close the game, start it again and try once more.");
            return 0;
        }
        if (!is_the_data(s_pack, n, md5)) {
            setup_error(j->err, j->n, "The converted data is not what it should be (its MD5 is %s, not %s).", md5, ALADDIN_DATA_MD5);
            free(s_pack);
            s_pack = NULL;
            return 0;
        }
    }
    return go_on(j);
}

/* the data and, last of all, setup.txt */
static int put_data(Job *j, const char *dir)
{
    static const char t[] = "build=" ALADDIN_DATA_MD5 "\n";
    char p[2300];

    setup_join(p, sizeof p, dir, DONE);
    setup_rmtree(p);
    say(j, 0.8, "Writing the game's data");
    return put(j, dir, DATA, s_pack, ALADDIN_DATA_SIZE) && put(j, dir, DONE, t, sizeof t - 1);
}

/* the new folder into its place; the old one stays until it is there */
static int place(Job *j, const char *made)
{
    char old[2100];

    snprintf(old, sizeof old, "%s.old", s_dir);
    setup_rmtree(old);
    if (setup_exists(s_dir) && !setup_rename(s_dir, old)) {
        setup_error(j->err, j->n, "%s could not be replaced. Is a file in it open?", s_dir);
        return 0;
    }
    if (!setup_rename(made, s_dir)) {
        setup_rename(old, s_dir);
        setup_error(j->err, j->n, "%s could not be written.", s_dir);
        return 0;
    }
    setup_rmtree(old);
    return 1;
}

static int new_folder(Job *j, char *made, size_t n)
{
    snprintf(made, n, "%s.new", s_dir);
    setup_rmtree(made);
    if (setup_mkdirs(made))
        return 1;
    setup_error(j->err, j->n, "The folder %s could not be made.", made);
    return 0;
}

static int make(Job *j, const char *path)
{
    char made[2100];
    SetupCheck c;
    uint8_t *rom;
    int ok;

    say(j, 0.05, "Reading the ROM");
    if (!(rom = load_rom(path, &c))) {
        setup_error(j->err, j->n, "%s", c.note);
        return 0;
    }
    ok = go_on(j) && new_folder(j, made, sizeof made);
    if (ok) {
        ok = put(j, made, KEPT, rom, ROM_SIZE) && convert(j, rom) && put_data(j, made) && go_on(j) && place(j, made);
        if (!ok)
            setup_rmtree(made);
    }
    free(rom);
    return ok;
}

/* the data converted again, for this version or because it was damaged, from the ROM kept in the folder */
static int update(Job *j)
{
    char p[2300];
    SetupCheck c;
    uint8_t *rom;
    int ok;

    say(j, 0.05, "Reading the game's data");
    setup_join(p, sizeof p, s_dir, KEPT);
    if (!(rom = load_rom(p, &c))) {
        setup_error(j->err, j->n, "The game's data is damaged. It has to be made from your ROM again.");
        return 0;
    }
    ok = convert(j, rom) && put_data(j, s_dir);
    free(rom);
    return ok;
}

/* the ROM kept by the copy played before this one, which keeps its own; the data is made from it as for an update */
static int take(Job *j)
{
    char made[2100], p[2300];
    size_t n = 0;
    void *rom;
    int ok;

    say(j, 0.05, "Bringing the game's data from the version you had");
    setup_join(p, sizeof p, s_from, KEPT);
    if (!(rom = setup_read_file(p, &n))) {
        setup_error(j->err, j->n, "%s could not be read.", p);
        return 0;
    }
    ok = new_folder(j, made, sizeof made);
    if (ok && !(ok = put(j, made, KEPT, rom, n) && place(j, made)))
        setup_rmtree(made);
    free(rom);
    return ok && update(j);
}

int setup_work(int why, const char *rom, SetupProgress cb, void *ctx, volatile int *cancel, char *err, size_t n)
{
    Job j = { cb, ctx, cancel, err, n };
    int ok;

    if (err && n)
        err[0] = 0;
    say(&j, 0, "Starting");
    ok = why == SETUP_UPDATE ? update(&j) : why == SETUP_TAKE ? take(&j) : make(&j, rom);
    if (ok)
        say(&j, 1, "Done");
    return ok;
}

/* ---- a scripted run (--go): no window, what it does is said on stderr ------------------------ */
const char *setup_given;
int setup_go;
static int s_plain_why, s_plain_ok;

int setup_options(int argc, char **argv)
{
    int i, n = 0, screens = getenv("ALADDIN_SNAPSHOT") != NULL;   /* (the screens, by themselves, before a headless game too) */

    for (i = 0; i < argc; i++) {
        if (!strcmp(argv[i], "--rom") && i + 1 < argc) {
            setup_given = argv[++i];
        } else if (!strcmp(argv[i], "--go")) {
            setup_go = 1;
        } else {
            setup_go |= !strcmp(argv[i], "--headless") && !screens;
            argv[n++] = argv[i];
        }
    }
    argv[n] = NULL;
    return n;
}

static void told(void *ctx, double f, const char *what)
{
    (void)ctx;
    if (what)
        fprintf(stderr, "setup: %3d%%  %s\n", (int)(f * 100), what);
}

#ifdef _WIN32
static DWORD WINAPI plain_main(LPVOID p)
#else
static void *plain_main(void *p)
#endif
{
    char err[1024];

    (void)p;
    s_plain_ok = setup_work(s_plain_why, setup_given, told, NULL, NULL, err, sizeof err);
    if (!s_plain_ok)
        fprintf(stderr, "setup: %s\n", err);
    return 0;
}

int setup_plain(int why)
{
    s_plain_why = why;
    if (why == SETUP_ASK && !setup_given) {
        fprintf(stderr, "setup: a run without a window needs --rom FILE the first time\n");
        return 0;
    }
#ifdef _WIN32
    {
        HANDLE h = CreateThread(NULL, SETUP_STACK, plain_main, NULL, STACK_SIZE_PARAM_IS_A_RESERVATION, NULL);

        if (h) {
            WaitForSingleObject(h, INFINITE);
            CloseHandle(h);
        }
    }
#else
    {
        pthread_attr_t a;
        pthread_t t;

        pthread_attr_init(&a);
        pthread_attr_setstacksize(&a, SETUP_STACK);
        if (pthread_create(&t, &a, plain_main, NULL) == 0)
            pthread_join(t, NULL);
        pthread_attr_destroy(&a);
    }
#endif
    return s_plain_ok;
}

/* ---- the start ---------------------------------------------------------------------------- */
/* finds the data: which of the screens it needs, or SETUP_READY, and it is in s_pack */
static int look(void)
{
    char p[2300], md5[33];
    size_t n = 0;
    int now;

    find();
    now = state(s_dir);
    if (now == READY && !s_pack) {              /* whole, by its MD5: 4 MB, read for the game anyway */
        setup_join(p, sizeof p, s_dir, DATA);
        s_pack = setup_read_file(p, &n);
        if (!s_pack || !is_the_data(s_pack, n, md5)) {
            free(s_pack);
            s_pack = NULL;
            now = OLD;
        }
    }
    if (now == READY)
        return SETUP_READY;
    if (now == OLD)
        return SETUP_UPDATE;
    if (s_near || (noted(NOTE_DATA, s_from, sizeof s_from) && strcmp(s_from, s_dir) && state(s_from) != NONE))
        return SETUP_TAKE;
    return SETUP_ASK;
}

int setup_first_launch(void)
{
    int why;

    saves();
    why = look();
    if (why != SETUP_READY) {
        if (setup_go ? !setup_plain(why) && (why == SETUP_ASK || !setup_given || !setup_plain(SETUP_ASK)) : !setup_screens(why))
            return 0;                       /* (a kept ROM that is damaged too: the one named, as the screens then ask) */
        if (look() != SETUP_READY)
            return 0;
    }
    note(NOTE_DATA, s_dir);
    data_give(s_pack, ALADDIN_DATA_SIZE);
    return 1;
}
