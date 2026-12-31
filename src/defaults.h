#pragma once
/* The tables of high scores the game starts with, and the files as they were before the game first saved them: a copy "<file>.default" beside the file. */
#include <stdbool.h>

#include "types.h"

/* The table of a course until its first new high score is saved, best first. The names are some of those of the
 * Amiga's and the PC version's tables, and made-up ones from the days of the home computers. (The PC version's own SCORES is used for the mountain road.) `car` is the entry of the DOS
 * game's CARS.TXT, `amiga` the path of the same car on the Amiga disk. */
enum { FIRST_SCORES = 8 };
typedef struct { const char *name; s32 score; const char *car, *amiga; } FirstScore;
const FirstScore *first_scores(int course);

/* Copies `path` to "<path>.default", unless that exists already or there is no `path`. */
void keep_default(const char *path);
/* Puts the copy back: 1 done, 0 there is none (never saved), -1 failure. The copy stays. */
int restore_default(const char *path);
