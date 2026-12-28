/*
 * screen_mode.h: full screen or a window (screen_mode.c), through the engine's switch (nativeshvc 6.5), and the filter the
 * picture is shown through (6.37). Full screen until the player chooses a window, no filter until they choose one; the
 * choices are kept in the settings.
 */
#ifndef ALADDIN_SCREEN_MODE_H
#define ALADDIN_SCREEN_MODE_H

int screen_mode_can_switch(void);       /* a window that can switch (not a phone's whole screen, not a headless run) */
int screen_mode_full(void);             /* 1: full screen now */
void screen_mode_set(int on);           /* switched, and the choice saved */
void screen_mode_start(void);           /* in init: the saved choices put on the window */
void screen_mode_update(void);          /* each update: a switch the system's own keys or menu made, saved */
int screen_filter_crt(void);            /* 1: the picture is shown on the engine's simulated television, "Cathode Ray" */
void screen_filter_crt_set(int on);     /* switched, and the choice saved */

#endif
