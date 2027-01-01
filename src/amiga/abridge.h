#pragma once
/* The Amiga engine as the DOS game uses it (--amiga, ../amiga_opts.h): its disk and its program loaded beside the
 * DOS game, and the parts the Amiga features call. Everything else in src/amiga is the engine itself, with its
 * names prefixed (anames.h); these functions are not. */
#include "../types.h"

/* Opens the Amiga disk (amiga_disk), loads td into the engine's memory and starts the engine (display, Paula,
 * vertical blank, input, sounds, songs, Cars.txt) without showing anything. False with the reason in err. */
bool amiga_open(char *err, size_t errlen);
bool amiga_ready(void);
void amiga_close(void);

/* The engine's screens are shown and get the keys (the DOS game's picture and keyboard are set aside). */
void amiga_screens_begin(void);
void amiga_screens_end(void);

/* The title sequence (td 0x1AED0). Returns -1 when it ran to the end, 0 when a key or fire stopped it. */
int amiga_intro(void);
/* Car selection and showroom (td 0x1B8E6), in attract mode (a 9 s timeout instead of 100 s) when `demo`. Returns
 * the Amiga car index, -1 on the timeout or -2 when Esc or Ctrl-R was pressed. */
int amiga_car_select(bool demo);
/* "Play again / new car" (td 0x1D5C8). Returns 1 for the same car, 0 for a new one. */
int amiga_play_again(void);
/* The high scores (td 0x12F28): the name entry over the back of the car if `score` qualifies, then the table, and the
 * credits when `first` (no car driven yet, or attract mode). The table is the Amiga's own (FIRST_TABLE in
 * game/scores.c, then what adisk_write saved). `car` is an Amiga car index. Returns 0, or -1 on the timeout. */
int amiga_high_scores(s32 score, int car, bool first);
/* The table the game starts with again; the engine need not run. 1 done, 0 it is that already, -1 failure (the reason
 * in err, if known). */
int amiga_scores_reset(int course, char *err, size_t errlen);
/* The best of the table of the course selected; false if it is empty. */
bool amiga_best_score(char *name, size_t size, s32 *score);
void amiga_stage_prepare(s16 car, s16 stage);          /* loads for it; nothing is shown yet */
void amiga_stage_results(s16 car, s32 avgSpeed, s16 secs, s32 score);
/* The car file of an Amiga car index ("cars/P911t"), empty if there is none; and the number of cars. */
const char *amiga_car_file(int idx);
int amiga_car_count(void);

/* ---- The Amiga art (aimage.c), for the DOS game's renderers. */
typedef struct {
    int w, h, hx, hy, x, y;        /* size, hot spot, and where the cockpit code draws it */
    u32 *px;                       /* ARGB; alpha 0 = colour 0 (transparent), else 0xFF */
    u8 *idx;                       /* the colour index of each pixel (for XOR drawing) */
} AmigaImage;
typedef struct {
    int w, h;
    u16 palette[32];               /* the CMAP, 12-bit 0RGB */
    int split;                     /* the first line in palette2 (CMP2: the petrol stations), 0 = none */
    u16 palette2[32];
    u8 *index;                     /* colour index per pixel */
    u32 *px;                       /* XRGB */
} AmigaPicture;
extern const u16 AMIGA_ROAD_PALETTE[32];   /* D:19CE */
u32 amiga_rgb(u16 c12);                    /* 12-bit 0RGB to XRGB8888 */
/* The shape `name` (4 characters) of the shape archive `file` ("Pics/Road.Shp"), in `palette` (32 colours,
 * 12-bit; NULL = the road palette). NULL when the disk or the shape isn't there. Kept until amiga_close. */
const AmigaImage *amiga_image(const char *file, const char *name, const u16 *palette);
/* An IFF ILBM picture of the disk ("Cars/P911tDash"), or NULL. */
const AmigaPicture *amiga_picture(const char *file);
/* The petrol station with the Jaguar XJ220 (../own_cars.h) as an ILBM file: the station from the disk's pictures. */
u8 *xj220_gas_picture(const char *name, u32 *size);         /* of an added car, "cars/XJ220" */
void amiga_images_free(void);
/* A file of the disk, unpacked, in a malloc'd buffer (free it), or NULL. */
u8 *amiga_file(const char *name, u32 *size);

/* The songs (Amiga music). */
enum { AMIGA_SONG_TESTDRIVE, AMIGA_SONG_TEST2, AMIGA_SONG_TESTGAS, AMIGA_SONG_ENDSUCCESS };
void amiga_song_play(int song);
void amiga_song_stop(void);
bool amiga_song_playing(void);

/* The Amiga's driving sounds (adrive.c): the engine and its second layer (the turbo), the tyre squeal and the radar
 * detector's beep, made from the DOS simulation's state. */
enum { AMIGA_CHIRP_NONE, AMIGA_CHIRP_SHORT, AMIGA_CHIRP_LONG };
typedef struct {
    bool frame;            /* a simulation step (12.5 Hz; the Amiga's drive frames are 12 Hz), else only the tone */
    bool mute;             /* paused, or the sound is off */
    s16 rpm, mph, gear;
    s16 pedal;             /* 1 gas, 0 none, -1 brake */
    bool skid;
    int chirp;             /* AMIGA_CHIRP_*: the wheels spin or lock for a moment */
} AmigaDriveSound;
/* Starts the loops for the Amiga car `car` (they fade in). False if the samples are not on the disk. */
bool amiga_drive_sound_start(int car, bool own_engine);   /* own_engine: the squeal and the radar only */
void amiga_drive_sound_tick(const AmigaDriveSound *s);
void amiga_drive_sound_radar(void);
/* The engine fades out by itself (2.4 s), like the Amiga's. */
void amiga_drive_sound_stop(void);
