#pragma once
/* A colour of a drawing made for both versions: the Amiga's and the EGA's two, which take turns like the fields of a chessboard. */
#include "types.h"

typedef struct { u32 amiga; u8 ega[2]; } Drawn;
