#pragma once
/* The sound of a crash. The player's own one (--crash-sound, a WAV or, on Windows, an MP3), else
 *   on the courses of Test Drive II the original: sfx/crash of its Amiga version, from the disk The Duel or the WHDLoad
 *   version;
 *   on the mountain road, whose original is silent there on the Amiga, one made here. It also stands in for the others. */

extern const char *crash_sound_file;       /* --crash-sound; NULL: the originals */

void crash_sound_prepare(void);            /* run_stage: loads the one of the course, so that the crash doesn't wait */
void crash_sound_play(void);
