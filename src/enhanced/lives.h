#pragma once
#include "../types.h"
/* ENH: the pause after a crash. The box says how many lives are left, and the drive goes on only at a new press
 * of Space, Enter or a gamepad button: the keys held or hit while trying to avoid the crash do not count. */

/* Shows the box (none for lives = 0, the GAME OVER picture) and waits. Returns false if Esc ended the drive. */
bool lives_wait(int lives);
