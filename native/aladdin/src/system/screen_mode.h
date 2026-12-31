/*
 * screen_mode.h: full screen or a window (screen_mode.c), through the engine's switch (nativeshvc 6.5), and the filter the
 * picture is shown through (6.44). Full screen until the player chooses a window, no filter until they choose one; the
 * choices are kept in the settings.
 */
#ifndef ALADDIN_SCREEN_MODE_H
#define ALADDIN_SCREEN_MODE_H

int screen_mode_can_switch(void);       /* a window that can switch (not a phone's whole screen, not a headless run) */
int screen_mode_full(void);             /* 1: full screen now */
void screen_mode_set(int on);           /* switched, and the choice saved */
void screen_mode_start(void);           /* in init: the saved choices put on the window */
void screen_mode_update(void);          /* each update: a switch the system's own keys or menu made, saved */
/* Cathode is the engine's simulated television. Its beam scan makes what moves sharper, and flickers on some
   displays, so only the player turns it on. It needs a display of 120 Hz or more: chosen on
   another it is not taken, and one chosen before stands as Cathode there, and is back with the display. The numbers are the saved ones. */
enum { FILTER_OFF, FILTER_CATHODE, FILTER_BEAM_SCAN, FILTERS };
int screen_filter(void);                /* FILTER_* */
int screen_filter_next(void);           /* switched to the next, and the choice saved; 0: that was the beam scan, the display is too slow, and it is Cathode */

#endif
