#pragma once
/* The files of Test Drive II's Amiga version (its folders "scen", "pics" and "cars"), for the look of its courses. They
 * are looked for in three places, one after the other:
 *   0  the folder of its WHDLoad version, or any with the files in it (--td2-whdload); the only one with North Germany
 *   1  the images of its floppy disks, .adf (--td2-disks): The Duel, California Challenge, European Challenge
 *   2  the folder "Amiga" in the one with the PC version's files (--td2-dir, "Game TD2")
 * None are shipped. */
#include "types.h"

#include <stddef.h>

extern const char *td2_whdload;            /* --td2-whdload; NULL: none */
extern const char *td2_disks;              /* --td2-disks; NULL: the folder "Game TD2 ADF" */

enum { TD2_PLACES = 3 };

/* The file as it is in one of the places (free() it), NULL if it is not there. */
u8 *td2_amiga_file(int place, const char *dir, const char *name, size_t *size);
