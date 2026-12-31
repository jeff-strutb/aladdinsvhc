/*
 * screen_mode.c: full screen or a window (screen_mode.h). The player's choice is the settings'. A switch made by the
 * system's own keys or menu (macOS's View menu, F11 and Alt+Enter on Windows and Linux) is saved as the choice too, so
 * the game starts as the player last left it. Where the window cannot switch there is nothing to do and the menu offers
 * no FULL SCREEN.
 *
 * The filter is the engine's own (nshvc_picture_shader_set): the whole picture, menus too, drawn on a simulated television. Off,
 * the engine draws exactly as it does without one.
 */
#include "nshvc/nshvc.h"
#include "system/screen_mode.h"
#include "system/settings.h"

static int started;

int screen_mode_can_switch(void) { return nshvc_display_info().full_screen_switch != 0; }

int screen_mode_full(void) { return nshvc_display_info().full_screen != 0; }

void screen_mode_set(int on)
{
    if (!screen_mode_can_switch())
        return;
    nshvc_full_screen(on != 0);
    settings_full_screen_set(on);
}

static void show_filter(void)
{
    nshvc_picture_shader_set(settings_filter() == FILTER_OFF ? NSHVC_SHADER_NONE : NSHVC_SHADER_CATHODE);
    nshvc_cathode_beam_scan(settings_filter() == FILTER_BEAM_SCAN);
}

int screen_filter(void)
{
    return settings_filter() == FILTER_BEAM_SCAN && !nshvc_cathode_beam_offered() ? FILTER_CATHODE : settings_filter();
}

int screen_filter_next(void)
{
    static int refused;                 /* Cathode stands since the beam scan was asked for: off comes after it */
    int now = screen_filter(), wants_beam = now == FILTER_CATHODE && !refused;

    refused = wants_beam && !nshvc_cathode_beam_offered();
    settings_filter_set(now == FILTER_OFF || refused ? FILTER_CATHODE : wants_beam ? FILTER_BEAM_SCAN : FILTER_OFF);
    show_filter();
    return !refused;
}

void screen_mode_start(void)
{
    started = 1;
    show_filter();
    if (screen_mode_can_switch() && screen_mode_full() != settings_full_screen())
        nshvc_full_screen(settings_full_screen());
}

void screen_mode_update(void)
{
    if (started && screen_mode_can_switch())
        settings_full_screen_set(screen_mode_full());
}
