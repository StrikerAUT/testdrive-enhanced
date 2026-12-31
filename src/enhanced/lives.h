#pragma once
#include "../types.h"
/* ENH: the pause after a crash. The box says how many lives are left, and the drive goes on only at a new press
 * of Space, Enter or a gamepad button: the keys held or hit while trying to avoid the crash do not count. */

/* Shows the box (none for lives = 0, the GAME OVER picture) and waits. Returns false if Esc ended the drive. */
bool lives_wait(int lives);
/* The same after another mishap, with up to three lines about it; the box is there for the last life as well. */
bool lives_wait_text(int lives, const char *about);

/* The box that says the drive is paused (the P key), on or off. The caller waits for the key. */
void pause_box(bool on);
