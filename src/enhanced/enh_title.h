#pragma once
/* ENH: the end of the title sequence. When TEST DRIVE and the keys are there, ENHANCED comes up from below and pushes
 * TEST DRIVE up. One picture of colour numbers for the EGA and the Amiga version, each with its own logo. */
#include "../types.h"

#include <stdbool.h>

#define TITLE_W 320
#define TITLE_H 200

typedef struct {
    int y;                                              /* the first of the logo's 20 rows */
    int up;                                             /* so many rows it moves up */
    int x0, x1;                                         /* its first and last column (without the TM) */
    int d, d_w, i, i_w, e, e_w;                         /* columns and widths of the D, the I and the last E of DRIVE */
} TitleLogo;

extern const TitleLogo title_logo_ega, title_logo_amiga;

/* pic: the finished picture, one colour number per pixel. */
void enh_title_begin(const u8 *pic, const TitleLogo *logo);
/* The picture ms milliseconds later; false when the movement is over (that picture is the last one). */
bool enh_title_frame(u8 *out, u32 ms);
