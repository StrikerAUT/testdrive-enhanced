#pragma once
/* The high-score files as they were before the game first saved them: a copy "<file>.default" beside the file. */
#include <stdbool.h>

/* Copies `path` to "<path>.default", unless that exists already or there is no `path`. */
void keep_default(const char *path);
/* Puts the copy back: 1 done, 0 there is none (never saved), -1 failure. The copy stays. */
int restore_default(const char *path);
