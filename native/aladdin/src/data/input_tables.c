/*
 * input_tables.c: the demos' pad scripts at $84:F700, two bytes an entry:
 * pad 1's high byte, then its frame count.
 */
#include "data/data.h"
#include "data/input_tables.h"
#include "data/data_internal.h"

#define DEMO_SCRIPTS_BANK 0x84
#define DEMO_SCRIPTS_ADDR 0xF700
#define DEMO_SCRIPT_BYTES 0x900     /* $84:F700 to the bank's end: every offset a demo's page can step to */

/* the scripts' entries, by the byte offset g.demo_input_at keeps (each offset decoded, even or odd, as a step may
   start at either) */
static DemoStep demo_steps[DEMO_SCRIPT_BYTES];

static DemoStep step_read(uint16_t at)
{
    DemoStep s;

    s.buttons = (uint16_t)(cart8(cart_offset(DEMO_SCRIPTS_BANK, (uint16_t)(DEMO_SCRIPTS_ADDR + at))) << 8);
    s.frames = cart8(cart_offset(DEMO_SCRIPTS_BANK, (uint16_t)(DEMO_SCRIPTS_ADDR + at + 1)));
    return s;
}

void input_tables_decode(void)
{
    for (unsigned at = 0; at < DEMO_SCRIPT_BYTES; at++)
        demo_steps[at] = step_read((uint16_t)at);
}

/* the script holds the buttons' high half: directions, Start, Select, Y, B */
DemoStep demo_step_at(uint16_t at)
{
    return at < DEMO_SCRIPT_BYTES ? demo_steps[at] : step_read(at);
}

uint16_t demo_step_next(uint16_t at)
{
    return (uint16_t)((at & 0xFF00u) | ((at + 2u) & 0xFFu));
}
