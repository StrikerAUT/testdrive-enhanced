/* The courses, and the stages of Test Drive II translated for this engine: see course.h.
 *
 * Both games build a road the same way: a stream of one byte per road unit that picks one of up to 128 records {flag,
 * curve, pitch, object}. A stage file of Test Drive II is packed (unpack below) and holds, among other things:
 *   0x014 128 records     0x3A3 u16 length, u16 finish     0x3A9 / 0x539 50 oncoming cars / cars going our way
 *   0x6E7 the stream, bit 7: the road is wide              {u16 type, u16 place in 1/1000 of the length, u16, s16}
 * Its curves are this game's, its pitch is 8 times as fine, and its object codes are its own. */
#include "course.h"

#include <SDL3/SDL.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "amiga_opts.h"
#include "mem.h"
#include "scenery.h"
#include "symbols.h"

#define DS_RECORDS    0x2B70
#define DS_ROADS_END  0x6361                               /* the five start pointers follow the roads */
#define DS_TD2_ROAD   (DS_RECORDS + 128 * 4)               /* a translated stage: all 128 records, then the road */
#define PREFIX        0x2D                                 /* units behind the car at the start */
#define MAX_UNITS     6000

#define T_RECORDS     0x014
#define T_COLOURS     0x320
#define T_ZONES       0x33C
#define T_NO_MOUNTAIN 0x38E
#define T_LENGTH      0x3A3
#define T_FINISH      0x3A5
#define T_ONCOMING    0x3A9
#define T_SAMEDIR     0x539
#define T_STREAM      0x6E7
#define T_IMAGE       0x1E5E                               /* the size of an unpacked stage at most */

const char *course_td2_dir;
int course_level = 1;

/* North Germany exists as an Amiga disk only, the unofficial Northern Germany Challenge by mombasajoe.
 * It is made of stages of the other sceneries, which the PC has. */
static const struct { const char *name, *title, *author, *ending; int stages; const char *file[7]; } COURSE[COURSES] = {
    { "MOUNTAIN ROAD",  "Test Drive - The Original Mountain Road", NULL, "", 5, { 0 } },
    { "MASTER SCENERY", "Test Drive II - Master Scenery", NULL, ".MS", 6, { "TDS20", "TDS21", "TDS22", "TDS23", "TDS24", "TDS25" } },
    { "CALIFORNIA",     "Test Drive II - California Challenge", NULL, ".CC", 7,
      { "CCC0", "CCC1", "CCC2", "CCC3", "CCC4", "CCC5", "CCC6" } },
    { "EUROPE",         "Test Drive II - European Challenge", NULL, ".EC", 6, { "EC_0", "EC_1", "EC_2", "EC_3", "EC_4", "EC_5" } },
    { "NORTH GERMANY",  "Test Drive II - North Germany Challenge", "mombasajoe", ".NG", 7,
      { "CCC6", "TDS22", "EC_3", "CCC2", "TDS24", "EC_5", "EC_1" } },
};

static int selected;
static bool translated;
static u8 own_road[DS_ROADS_END - DS_RECORDS];             /* the mountain road's records and roads */
static bool own_kept;
static int units;                                          /* of the translated stage, with the road after the finish */
static int finish_unit;
#define AFTER         200                                  /* the road after it */
static u8 object[MAX_UNITS];
static float width[MAX_UNITS];
static bool tunnel[MAX_UNITS];
static u8 beside[2][MAX_UNITS];                            /* left, right: SIDE_* */
static float rock[2][MAX_UNITS];
static u8 ground[2];
static float height[MAX_UNITS];
static float shore[MAX_UNITS];
static bool rocks, mountains;

/* ---- the files */

static u16 rd(const u8 *p) { return (u16)(p[0] | p[1] << 8); }
static u32 rd24(const u8 *p) { return (u32)(p[0] | p[1] << 8 | p[2] << 16); }

/* Canonical Huffman codes, bits from the lowest up. */
static bool unpack_huffman(const u8 *in, size_t n, u8 *out, size_t size)
{
    if (n < 5) return false;
    int levels = in[4] & 0x7F, nsym = 0;
    bool delta = in[4] & 0x80;
    size_t p = 5;
    if (levels > 16 || p + (size_t)levels > n) return false;
    const u8 *count = in + p;
    p += (size_t)levels;
    for (int l = 0; l < levels; l++) nsym += count[l];
    if (nsym > 256 || p + (size_t)nsym > n) return false;
    const u8 *symbol = in + p;
    size_t bit = (p + (size_t)nsym) * 8, end = n * 8;
    u8 acc = 0;
    for (size_t o = 0; o < size; o++) {
        int code = 0, first = 0, index = 0, l = 0;
        for (;; l++) {
            if (l == levels || bit >= end) return false;
            code |= in[bit >> 3] >> (bit & 7) & 1;
            bit++;
            if (code - first < count[l]) break;
            index += count[l];
            first = (first + count[l]) << 1;
            code <<= 1;
        }
        u8 v = symbol[index + code - first];
        out[o] = delta ? (acc = (u8)(acc + v)) : v;
    }
    return true;
}

/* Runs, and before them (unless bit 7 of the number of escapes is set) repeated sequences between two escapes. */
static bool unpack_runs(const u8 *in, size_t n, u8 *out, size_t size)
{
    if (n < 9) return false;
    size_t len = rd24(in + 4), nesc = in[8] & 0x7F, p = 9 + nesc;
    if (nesc < 1 || p > n) return false;
    const u8 *esc = in + 9, *data = in + p;
    if (len > n - p) len = n - p;
    u8 *plain = NULL;
    if (!(in[8] & 0x80)) {
        if (nesc < 2) return false;
        size_t cap = 0x20000, o = 0;
        plain = SDL_malloc(cap);
        for (size_t i = 0; plain && i < len; ) {
            u8 b = data[i++];
            if (b != esc[1]) {
                if (o < cap) plain[o++] = b;
                continue;
            }
            size_t start = i;
            while (i < len && data[i] != esc[1]) i++;
            if (i + 1 >= len) break;
            for (int r = data[i + 1]; r > 0; r--)
                for (size_t k = start; k < i && o < cap; k++) plain[o++] = data[k];
            i += 2;
        }
        if (!plain) return false;
        data = plain;
        len = o;
    }
    u8 lookup[256] = { 0 };
    for (size_t i = 0; i < nesc; i++) lookup[esc[i]] = (u8)(i + 1);
    size_t o = 0;
    for (size_t i = 0; i < len && o < size; ) {
        u8 b = data[i++], code = lookup[b];
        size_t run = 1;
        if (code == 1) {
            if (i + 2 > len) break;
            run = data[i++];
            b = data[i++];
        } else if (code == 3) {
            if (i + 3 > len) break;
            run = rd(data + i);
            b = data[i + 2];
            i += 3;
        } else if (code) {
            if (i >= len) break;
            run = (size_t)code - 1;
            b = data[i++];
        }
        while (run-- && o < size) out[o++] = b;
    }
    SDL_free(plain);
    return o == size;
}

/* The unpacked file (SDL_free it), or NULL. */
static u8 *unpack(const u8 *raw, size_t n, size_t *size)
{
    int passes = 1;
    if (n < 5) return NULL;
    if (raw[0] & 0x80) {
        passes = raw[0] & 0x7F;
        raw += 4;
        n -= 4;
    }
    u8 *data = NULL;
    for (int i = 0; i < passes; i++) {
        size_t want = n < 5 ? 0 : rd24(raw + 1);
        u8 *next = want && want < 0x20000 ? SDL_malloc(want) : NULL;
        bool ok = next && (raw[0] == 2 ? unpack_huffman(raw, n, next, want) : raw[0] == 1 && unpack_runs(raw, n, next, want));
        SDL_free(data);
        if (!ok) {
            SDL_free(next);
            return NULL;
        }
        raw = data = next;
        n = want;
    }
    *size = n;
    return data;
}

static u8 *load_from(const char *dir, const char *sub, const char *file, size_t *n)
{
    u8 *raw = NULL;
    char *path = NULL;
    if (SDL_asprintf(&path, "%s%s/%s", dir, sub, file) < 0) return NULL;
    raw = SDL_LoadFile(path, n);
    if (!raw) {                                            /* a folder that minds the case */
        char *name = path + SDL_strlen(path) - SDL_strlen(file);
        SDL_strlwr(name);
        raw = SDL_LoadFile(path, n);
    }
    SDL_free(path);
    return raw;
}

u8 *course_td2_raw(const char *file, size_t *size)
{
    const char *base = SDL_GetBasePath();
    *size = 0;
    u8 *raw = course_td2_dir ? load_from(course_td2_dir, "", file, size) : NULL;
    if (!raw && !course_td2_dir) raw = load_from(base ? base : "", "Game TD2", file, size);
    if (!raw && !course_td2_dir) raw = load_from("", "Game TD2", file, size);
    return raw;
}

u8 *course_td2_file(const char *file, size_t *size)
{
    size_t n = 0;
    u8 *raw = course_td2_raw(file, &n);
    u8 *out = raw ? unpack(raw, n, size) : NULL;
    SDL_free(raw);
    return out;
}

/* The image of a stage, at least up to the end of its stream; NULL if it is not there or not sound. */
static u8 *load_stage(const char *stage)
{
    size_t size = 0;
    char file[16];
    SDL_snprintf(file, sizeof file, "%s.DAT", stage);
    u8 *img = course_td2_file(file, &size);
    if (!img) return NULL;
    int length = size > T_STREAM ? rd(img + T_LENGTH) : 0, finish = size > T_STREAM ? rd(img + T_FINISH) : 0;
    if (size > T_IMAGE + 0x1000 || finish < 200 || finish + 60 > length || length > MAX_UNITS - PREFIX
        || T_STREAM + (size_t)length > size || DS_TD2_ROAD + 2 + PREFIX + finish + AFTER >= DS_ROADS_END) {
        SDL_free(img);
        return NULL;
    }
    return img;
}

/* ---- the list */

const char *course_name(int c) { return COURSE[c].name; }
const char *course_title(int c) { return COURSE[c].title; }
const char *course_author(int c) { return COURSE[c].author; }

static void keep_own(void)
{
    if (own_kept) return;
    memcpy(own_road, mp(DGROUP, DS_RECORDS), sizeof own_road);
    own_kept = true;
}

static int own_units(int stage)
{
    keep_own();
    u16 p = DSW((u16)(DS_ROADS_END + stage * 2)), q = p;
    while (q < DS_ROADS_END && own_road[q - DS_RECORDS] != 0xFF) q++;
    return q - p - PREFIX;
}

/* Looked up once: 0 not there, else the length in units. */
int course_length(int c)
{
    static int known[COURSES];
    if (known[c]) return known[c] > 0 ? known[c] : 0;
    int sum = 0;
    for (int s = 0; s < COURSE[c].stages; s++) {
        if (c == COURSE_MOUNTAIN) {
            sum += own_units(s);
            continue;
        }
        u8 *img = load_stage(COURSE[c].file[s]);
        if (!img) {
            known[c] = -1;
            return 0;
        }
        sum += rd(img + T_FINISH);
        SDL_free(img);
    }
    known[c] = sum;
    return sum;
}

bool course_available(int c) { return c >= 0 && c < COURSES && course_length(c) > 0; }

/* Where the sceneries with real places run, as {stage, latitude, longitude}: the bends of a road do not add up to the
 * way across a country. California and the coast, the Weser hills and the Okertal in North Germany follow the place
 * names on the road signs; Europe's signs name only the countries, and three stages of North Germany have no places. */
typedef struct { u8 stage; float lat, lon; } Place;
static const Place CALIFORNIA[] = {
    { 0, 42.00f, -124.21f }, { 0, 41.76f, -124.20f }, { 0, 41.53f, -124.04f },                       /* Crescent City */
    { 1, 41.06f, -124.14f }, { 1, 40.80f, -124.16f },                                               /* Eureka */
    { 2, 40.60f, -124.15f }, { 2, 40.10f, -123.79f }, { 2, 39.74f, -123.82f },                       /* Rockport */
    { 3, 39.45f, -123.81f }, { 3, 39.31f, -123.80f }, { 3, 38.95f, -123.72f }, { 3, 38.51f, -123.24f },
    { 3, 38.33f, -123.05f }, { 3, 37.91f, -122.55f },                                               /* Mill Valley */
    { 4, 37.61f, -122.49f }, { 4, 37.46f, -122.43f }, { 4, 36.97f, -122.03f }, { 4, 36.80f, -121.79f },
    { 4, 36.60f, -121.89f }, { 4, 36.56f, -121.92f },                                               /* Carmel */
    { 5, 36.27f, -121.81f }, { 5, 36.02f, -121.55f }, { 5, 35.64f, -121.19f }, { 5, 35.37f, -120.85f },
    { 5, 35.28f, -120.66f }, { 5, 34.47f, -120.23f }, { 5, 34.42f, -119.70f },                       /* Santa Barbara */
    { 6, 34.28f, -119.29f }, { 6, 34.03f, -118.68f }, { 6, 34.02f, -118.49f }, { 6, 33.85f, -118.39f },
    { 6, 33.77f, -118.19f }, { 6, 33.50f, -117.66f }, { 6, 32.83f, -117.27f }, { 6, 32.72f, -117.16f },
    { 6, 32.55f, -117.04f },                                                                        /* San Ysidro */
};
static const Place EUROPE[] = {
    { 0, 52.37f, 4.90f }, { 0, 52.09f, 5.12f }, { 0, 51.98f, 5.91f },                                /* Holland */
    { 1, 50.94f, 6.96f }, { 1, 50.11f, 8.68f }, { 1, 49.00f, 8.40f }, { 1, 47.56f, 7.59f },          /* Germany */
    { 2, 47.05f, 8.31f }, { 2, 46.56f, 8.57f }, { 2, 45.83f, 9.03f },                                /* Switzerland */
    { 3, 45.46f, 9.19f }, { 3, 44.41f, 8.93f }, { 3, 43.79f, 7.61f },                                /* Italy */
    { 4, 43.70f, 7.27f }, { 4, 43.30f, 5.37f }, { 4, 43.61f, 3.88f }, { 4, 42.69f, 2.90f },          /* France */
    { 5, 41.98f, 2.82f }, { 5, 41.70f, 2.85f }, { 5, 41.39f, 2.17f },                                /* Costa Brava */
};
static const Place GERMANY[] = {
    { 0, 53.95f, 14.10f }, { 0, 54.31f, 13.09f }, { 0, 54.44f, 12.68f }, { 0, 54.18f, 12.08f },      /* Usedom */
    { 0, 54.15f, 11.75f }, { 0, 53.99f, 11.20f }, { 0, 53.96f, 10.87f }, { 0, 54.02f, 10.75f },
    { 0, 54.15f, 10.96f }, { 0, 54.44f, 11.19f }, { 0, 54.42f, 10.17f }, { 0, 54.66f, 9.93f },       /* Kappeln */
    { 1, 53.55f, 9.99f },
    { 2, 53.08f, 8.80f }, { 2, 52.40f, 8.60f },                                                      /* Weser */
    { 3, 52.09f, 8.75f }, { 3, 51.99f, 9.25f }, { 3, 51.97f, 9.52f }, { 3, 51.53f, 9.93f },          /* Goettingen */
    { 4, 51.51f, 10.26f }, { 4, 51.73f, 10.61f },
    { 5, 51.85f, 10.47f }, { 5, 51.95f, 10.45f },                                                    /* Okertal */
    { 6, 52.27f, 10.52f }, { 6, 52.37f, 9.73f },
};
static const struct { const Place *p; int n; } ROUTE[COURSES] = {
    [COURSE_CALIFORNIA] = { CALIFORNIA, SDL_arraysize(CALIFORNIA) },
    [COURSE_EUROPE] = { EUROPE, SDL_arraysize(EUROPE) },
    [COURSE_GERMANY] = { GERMANY, SDL_arraysize(GERMANY) },
};

int course_outline(int c, float *x, float *y, u8 *stage, int max)
{
    int total = course_length(c), n = 0, u = 0;
    double head = 0, px = 0, py = 0;
    if (!total || max < 2) return 0;
    const Place *p = ROUTE[c].p;
    if (p) {
        double wide = cos(p[ROUTE[c].n / 2].lat * SDL_PI_D / 180.0);
        for (int i = 0; i < ROUTE[c].n && n + 1 < max; i++) {
            if (i && p[i].stage != p[i - 1].stage) {       /* a stage begins where the last one ended */
                x[n] = x[n - 1];
                y[n] = y[n - 1];
                stage[n++] = p[i].stage;
            }
            x[n] = (float)(p[i].lon * wide);
            y[n] = -p[i].lat;
            stage[n++] = p[i].stage;
        }
        return n;
    }
    keep_own();
    int step = total / (max - 1) + 1;
    for (int s = 0; s < COURSE[c].stages; s++) {
        u8 *img = c == COURSE_MOUNTAIN ? NULL : load_stage(COURSE[c].file[s]);
        if (c != COURSE_MOUNTAIN && !img) return 0;
        const u8 *rec = img ? img + T_RECORDS : own_road;
        const u8 *road = img ? img + T_STREAM : own_road + DSW((u16)(DS_ROADS_END + s * 2)) + PREFIX - DS_RECORDS;
        int len = img ? rd(img + T_FINISH) : own_units(s);
        for (int i = 0; i < len; i++, u++) {
            if (u % step == 0 && n < max) {
                x[n] = (float)px;
                y[n] = (float)py;
                stage[n++] = (u8)s;
            }
            head += (s8)rec[(road[i] & 0x7F) * 4 + 1] / 16.0 * SDL_PI_D / 180.0;    /* a sketch: gentler, */
            head *= 1 - 1 / 400.0;                         /* and it keeps going the same way on the whole */
            px += sin(head);
            py -= cos(head);
        }
        SDL_free(img);
    }
    return n;
}

void course_select(int c) { selected = course_available(c) ? c : COURSE_MOUNTAIN; }
/* Seen in the pictures of the stages. */
bool course_giants(int stage) { return selected == COURSE_CALIFORNIA && stage != 4 && stage != 6; }
bool course_euro_logs(void) { return selected == COURSE_EUROPE || selected == COURSE_GERMANY; }
/* In Northern Germany only with the Amiga's vehicles. */
bool course_audi(void) { return selected == COURSE_EUROPE || (selected == COURSE_GERMANY && amiga.vehicles); }
/* The European one; in the PC version the American one, which its files lack. */
bool course_own_logs(void) { return course_euro_logs() || ((selected == COURSE_CALIFORNIA || selected == COURSE_MASTER) && !amiga.vehicles); }
bool course_no_logs(int stage)
{
    return (selected == COURSE_CALIFORNIA && stage == 6) ||                                  /* from Santa Barbara on */
           (selected == COURSE_MASTER && (stage < 2 || stage == 5));                         /* the desert: cacti */
}

bool course_rare_logs(int stage) { return selected == COURSE_MOUNTAIN && stage >= COURSE[COURSE_MOUNTAIN].stages - 2; }

int  course_selected(void) { return selected; }
int  course_stage_count(void) { return COURSE[selected].stages; }
bool course_is_last(int stage) { return stage == COURSE[selected].stages - 1; }

const char *course_file_of(int c, const char *base)
{
    static char name[64];
    SDL_snprintf(name, sizeof name, "%s%s", base, COURSE[c].ending);
    return name;
}

const char *course_file(const char *base) { return course_file_of(selected, base); }

int course_by_key(const char *key)
{
    static const char *const KEY[COURSES] = { "mountain", "master", "california", "europe", "germany" };
    for (int c = 0; c < COURSES; c++)
        if (!strcmp(key, KEY[c])) return c;
    return -1;
}

const char *course_score_name(void)
{
    for (int c = COURSE_MOUNTAIN + 1; c < COURSES; c++)
        if (course_available(c)) return COURSE[selected].name;
    return NULL;
}

/* ---- a stage */

/* The first free unit from u on, or -1. The first units are left empty: the game reads them behind the look-ahead. */
static int free_unit(int u, int end)
{
    for (u = u < 60 ? 60 : u; u < end; u++)
        if (!object[u]) return u;
    return -1;
}

static void place(int u, int end, u8 code)
{
    u = free_unit(u, end);
    if (u >= 0) object[u] = code;
}

/* Test Drive II's objects as this game's: signs stand on the right (bit 7: the left), things lie in one of four
 * strips of the right lane (bits 6, 7). */
static void translate_objects(const u8 *img, int finish, int stage)
{
    static const u8 SIGN[10] = { 0, 8, 5, 6, 7, 2, 3, 4, 13, 14 };     /* station, 30, 55, 65 mph, right, left, winding,
                                                                         * passing lane, lane ends */
    memset(object, 0, sizeof object);
    for (int u = 0; u < finish; u++) {                     /* the signs first: their places matter most */
        u8 o = img[T_RECORDS + (img[T_STREAM + u] & 0x7F) * 4 + 3];
        if (o < 1 || o > 9 || (o > 7 && !amiga.signs)) continue;       /* the PC has no such signs: scenery.c */
        place(u, finish, SIGN[o]);
        if ((o >= 2 && o <= 4) || o > 7) place(u + 1, finish, SIGN[o] | 0x80);     /* these stand on both sides */
    }
    /* In Europe every country shows its police at the roadside: on a stage without a road block one of its traps is one. */
    int traps = 0, blocks = 0, block = -1;
    for (int pass = 0; pass < 2; pass++)
        for (int u = 0, n = traps / 2; u < finish - 100; u++) {
            u8 o = img[T_RECORDS + (img[T_STREAM + u] & 0x7F) * 4 + 3];
            if (!pass) { traps += o == 0x15; blocks += o == 0x16; }
            else if (o == 0x15 && !blocks && course_euro_logs() && n-- == 0) block = u;
        }
    for (int u = 0; u < finish - 100; u++) {
        u8 o = img[T_RECORDS + (img[T_STREAM + u] & 0x7F) * 4 + 3];
        if (o == 0x15 && u != block) place(u, finish, 1);  /* police: a radar trap */
        if (o == 0x16 || u == block) place(u, finish, OBJECT_ROAD_BLOCK);
        /* rocks, oil, gravel, holes; those of the left lane (odd) would lie where this game has none */
        if (o >= 0x0D && o <= 0x14 && !(o & 1)) place(u, finish, (u8)(0x20 | (o - 0x0D) / 2 | (u * 7 & 3) << 6));
    }
    /* The types there are only two to four, on some stages mostly the same one. Here they come in turns, mostly cars, few
     * lorries; what each looks like is chosen when it comes (sim_amiga.c). Not all of them come, as there: the first three
     * always, of the others a half on level 1, nearly all on level 12 (TD2EGA.EXE, 0x3BC6 and 0x8AE9). */
    static const u8 TYPES[3][12] = { { 3, 4, 1, 3, 2, 4, 3, 0, 4, 3, 1, 2 },
                                     { 3, 4, 0, 3, 2, 4, 3, 0, 4, 3, 1, 2 },         /* California: more lorries, with logs */
                                     { 3, 0, 4, 1, 0, 2, 3, 0, 4, 3, 0, 2 } };       /* where its giant trees are */
    const bool logs = (scenery_cars() || course_own_logs()) && !course_no_logs(stage);          /* the lorry with logs comes */
    const u8 *types = TYPES[!logs ? 0 : course_giants(stage) ? 2 : selected == COURSE_CALIFORNIA];
    const int chance = 127 + (course_level - 1) * 128 / (COURSE_LEVELS - 1);
    for (int way = 0; way < 2; way++) {
        const u8 *car = img + (way ? T_SAMEDIR : T_ONCOMING);
        int length = rd(img + T_LENGTH), next = way ? 4 + SDL_rand(4) : SDL_rand(12);     /* our way a lorry comes early */
        for (int i = 0; i < 50 && car[0]; i++, car += 8) {
            int u = rd(car + 2) * length / 1000;
            if (i > 2 && SDL_rand(256) <= 256 - chance) continue;
            if (u < finish - 100) place(u, finish - 60, (u8)((way ? 0x18 : 0x10) + types[next++ % 12]));
        }
    }
    int cars = 0, lorries = 0;                             /* few cars our way: one of them is a lorry all the same */
    for (int u = 0; u < finish; u++) {
        cars += object[u] >= 0x18 && object[u] <= 0x1C;
        lorries += object[u] == 0x18;
    }
    if (logs && cars && !lorries)
        for (int u = 0, n = SDL_rand(cars); u < finish; u++)
            if (object[u] >= 0x18 && object[u] <= 0x1C && n-- == 0) object[u] = 0x18;
}

/* The road's shape: the pitch in eighths, what is left over carried on to the next unit, so that every hill ends as high
 * as it should. That takes records of its own. */
static void translate_shape(const u8 *img, int finish)
{
    u8 *rec = mp(DGROUP, DS_RECORDS), *road = mp(DGROUP, (u16)(DS_TD2_ROAD + 1));
    int n = 1, rest = 0;
    memset(rec, 0, 128 * 4);
    rec[0] = 0xFF;                                         /* the width is course_width's */
    mp(DGROUP, DS_TD2_ROAD)[0] = 0xFF;                     /* as between two roads */
    memset(road, 0, PREFIX);
    for (int u = 0; u < finish; u++) {
        const u8 *r = img + T_RECORDS + (img[T_STREAM + u] & 0x7F) * 4;
        s8 curve = (s8)r[1];
        rest += (s8)r[2];
        int pitch = rest >= 0 ? (rest + 4) / 8 : -((4 - rest) / 8), best = 0, off = 1000;
        for (int k = 0; k < n && off; k++) {
            int d = abs((s8)rec[k * 4 + 1] - curve) * 16 + abs((s8)rec[k * 4 + 2] - pitch);
            if (d < off) {
                off = d;
                best = k;
            }
        }
        if (off && n < 128) {
            best = n++;
            rec[best * 4] = 0xFF;
            rec[best * 4 + 1] = (u8)curve;
            rec[best * 4 + 2] = (u8)pitch;
        }
        rest -= (s8)rec[best * 4 + 2] * 8;
        road[PREFIX + u] = (u8)best;
    }
    road[PREFIX + finish] = 0xFF;                          /* the end marker of this game */
}

/* A passing lane is a whole lane more on the right. It comes and goes as fast as those of the mountain road. */
#define LANE_COMES (1 / 7.0)
#define LANE_GOES  (1 / 14.0)
static void translate_width(const u8 *img, int finish)
{
    double w = 1.0;
    for (int u = 0; u < finish; u++) {
        double want = img[T_STREAM + u] & 0x80 ? 2.0 : 1.0;
        w += SDL_clamp(want - w, -LANE_GOES, LANE_COMES);
        width[u] = (float)w;
    }
    /* it narrows before the place where it has to be narrow, not after it */
    for (int u = finish - 2; u >= 0; u--)
        if (width[u] > width[u + 1] + (float)LANE_GOES) width[u] = width[u + 1] + (float)LANE_GOES;
}

/* The zones say how wide the land on the right is, from one end to the other, 512 = a lane; beyond it is the sea. */
static void translate_shore(const u8 *img, int finish)
{
    for (int u = 0; u < finish; u++) shore[u] = NO_SEA;
    for (int z = 0; z < 10 && rd(img + T_ZONES + 8 * z); z++) {
        const u8 *p = img + T_ZONES + 8 * z;
        int from = rd(p) - 30, to = rd(p + 2) - 30;        /* counted from 30 units before the start */
        double a = (s16)rd(p + 4) / 256.0, b = (s16)rd(p + 6) / 256.0;     /* twice as wide as there: there is more to see */
        for (int u = from < 0 ? 0 : from; u < to && u < finish; u++) {
            double w = a + (b - a) * (u - from) / (to - from);
            shore[u] = (float)(w < 0.1 ? 0.1 : w);
        }
    }
}

/* The land is at least `need` wide for `flat` units before and after u, and runs out from there. */
static void wide_shore(int u, int flat, double need, int finish)
{
    for (int k = SDL_max(u - flat - 24, 0); k <= u + flat + 24 && k < finish; k++) {
        double w = 0.1 + (need - 0.1) * (0.5 + 0.5 * cos(SDL_max(abs(k - u) - flat, 0) * SDL_PI_D / 25));
        if (shore[k] < w) shore[k] = (float)w;
    }
}

/* A sign or a tree near the sea stands on dry land: the coast goes round it. So do the police at a road block, whose car
 * reaches 0.25 beyond the shoulder. */
#define BLOCK_LAND 1.0
static void dry_places(int finish)
{
    for (int u = 0; u < finish; u++) {
        const Scenery *s = shore[u] < NO_SEA ? scenery_at((u16)(DS_TD2_ROAD + 1 + PREFIX + u)) : NULL;
        if (!s || s->dir < 0) continue;
        double need = 1.25 * (s->out + s->img->w * s->size / 2);          /* the drawn coast winds by a fifth */
        wide_shore(u, 0, need, finish);
    }
    for (int u = 0; u < finish - ROAD_BLOCK_AHEAD; u++)
        if (object[u] == OBJECT_ROAD_BLOCK && shore[u + ROAD_BLOCK_AHEAD] < NO_SEA) wide_shore(u + ROAD_BLOCK_AHEAD, 8, BLOCK_LAND, finish);
}

/* The flags of a record switch the sides of the road on and off: 02/10 barriers, 04/20 drops, 08/40 cliffs on the
 * right/left, 80 a narrow place. That is a tunnel where there are cliffs, a bridge (0xB6) where there are none. */
static void translate_sides(const u8 *img, int finish)
{
    static bool bridge[MAX_UNITS];
    u8 side = 0;
    for (int u = 0; u < finish; u++) {
        side ^= img[T_RECORDS + (img[T_STREAM + u] & 0x7F) * 4] & 0xFE;
        tunnel[u] = side == 0xD6 || side == 0xBA;
        bridge[u] = (side & 0xEC) == 0xA4;                 /* drops on both sides */
        beside[0][u] = side & 0x40 ? SIDE_ROCK : side & 0x20 ? SIDE_DROP : SIDE_OPEN;
        beside[1][u] = side & 0x08 ? SIDE_ROCK : side & 0x04 ? SIDE_DROP : SIDE_OPEN;
    }
    rocks = false;
    for (int d = 0; d < 2; d++) {
        /* where several things change, they do so one unit after the other: only what follows counts */
        for (int u = finish - 2, end = finish; u >= -1; u--) {
            if (u >= 0 && beside[d][u] == beside[d][u + 1]) continue;
            if (end - u - 1 < 4 && end < finish)
                for (int k = u + 1; k < end; k++) beside[d][k] = beside[d][end];
            end = u + 1;
        }
        int from = 0;                                      /* the rock rises from its ends, and out of a tunnel */
        for (int u = 0; u < finish; u++) {
            bool solid = beside[d][u] == SIDE_ROCK || tunnel[u];
            if (beside[d][u] == SIDE_ROCK) rocks = true;
            if (!solid) from = u + 1;
            float n = (float)(u - from + 1);
            rock[d][u] = !solid ? 0 : from == 0 || n > 30 ? ROCK_HIGH : 4 * n + 0.5f * n * n;
        }
        from = finish;
        for (int u = finish - 1; u >= 0; u--) {
            if (rock[d][u] == 0) from = u;
            float n = (float)(from - u), h = 4 * n + 0.5f * n * n;
            if (from < finish && n <= 30 && h < rock[d][u]) rock[d][u] = h;
            if (rock[d][u] < ROCK_HIGH) rock[d][u] *= 0.85f + 0.3f * (float)((u * 7919 + d * 31) % 17) / 16;
            if (beside[d][u] != SIDE_ROCK) rock[d][u] = 0;
        }
        ground[d] = img[T_COLOURS + d * 4 + 2] & 0x0F;
    }
    for (int u = 0; u < finish; u++)
        if (bridge[u]) beside[0][u] = beside[1][u] = SIDE_RAIL;
    /* the valley opens before the road comes to it, and closes after it */
    for (int u = 0; u < finish; u++) height[u] = 0;
    for (int d = 0; d < 2; d++)
        for (int u = 0, n = 0; u < finish; u++) {
            n = beside[d][u] == SIDE_DROP || tunnel[u] ? n + 1 : 0;
            for (int k = 0; n == 30 && k < 30; k++) height[u - k] = 1;
            if (n > 30) height[u] = 1;
        }
    for (int u = 1; u < finish; u++) height[u] = SDL_max(height[u], height[u - 1] - 1 / 70.0f);
    for (int u = finish - 2; u >= 0; u--) height[u] = SDL_max(height[u], height[u + 1] - 1 / 70.0f);
    mountains = !img[T_NO_MOUNTAIN];
}

void course_stage_begin(int stage)
{
    keep_own();
    translated = false;
    scenery_stage_none();
    if (selected != COURSE_MOUNTAIN) {
        u8 *img = load_stage(COURSE[selected].file[stage]);
        if (img) {
            finish_unit = rd(img + T_FINISH);
            units = SDL_min(finish_unit + AFTER, rd(img + T_LENGTH));
            translate_shape(img, units);
            translate_width(img, units);
            translate_sides(img, units);
            translate_shore(img, units);
            translated = true;
            scenery_stage_begin(selected, stage, img, units, finish_unit, DS_TD2_ROAD + 1 + PREFIX);
            translate_objects(img, finish_unit, stage);          /* the cars go by the pictures there are */
            dry_places(units);
            SDL_free(img);
            return;
        }
        selected = COURSE_MOUNTAIN;                        /* the file went away since the menu */
    }
    memcpy(mp(DGROUP, DS_RECORDS), own_road, sizeof own_road);
    scenery_mountain_cars();
}

bool course_translated(void) { return translated; }

u16 course_road_start(int stage) { return translated ? DS_TD2_ROAD + 1 : DSW((u16)(DS_ROADS_END + stage * 2)); }

/* The mountain road gives 46 seconds for 1000 units on every stage. */
u16 course_par_time(int stage)
{
    return translated ? (u16)(finish_unit * 46 / 1000) : DSW((u16)(DS_STAGE_PAR_TIME + stage * 2));
}

u16 course_time_limit(int stage) { return DSW((u16)(DS_STAGE_CONST_B + (stage > 4 ? 4 : stage) * 2)); }
u16 course_score_factor(int stage) { return DSW((u16)(DS_STAGE_SCORE_FACTOR + (stage > 4 ? 4 : stage) * 2)); }

int course_stage_length(void) { return translated ? finish_unit : 0; }

/* As in the original: the lines are 23 units and 1 unit before the finish, and there is petrol for 90 units more. */
static u16 stop_unit(int u) { return translated ? (u16)(DS_TD2_ROAD + 1 + PREFIX + u) : 0; }
u16 course_stop_from(void) { return stop_unit(finish_unit - 23); }
u16 course_stop_to(void) { return stop_unit(finish_unit - 1); }
u16 course_dry_at(void) { return stop_unit(SDL_min(finish_unit + 90, units - 50)); }

static int unit_of(u16 pos) { return (int)pos - (DS_TD2_ROAD + 1 + PREFIX); }

u8 course_object(u16 pos, u8 record_object)
{
    if (!translated) return record_object;
    int u = unit_of(pos);
    return u >= 0 && u < units ? object[u] : 0;
}

/* The nearest unit of the stage: its ends go on as they are. */
static int near_unit(u16 pos)
{
    int u = unit_of(pos);
    return u < 0 ? 0 : u >= units ? units - 1 : u;
}

int course_side(u16 pos, int dir)
{
    if (!translated) return dir < 0 ? SIDE_DROP : SIDE_ROCK;
    return beside[dir > 0][near_unit(pos)];
}

float course_rock(u16 pos, int dir)
{
    if (!translated) return dir < 0 ? 0 : ROCK_HIGH;
    return rock[dir > 0][near_unit(pos)];
}

float course_shore(u16 pos) { return translated ? shore[near_unit(pos)] : NO_SEA; }
u8   course_ground(int dir) { return ground[dir > 0]; }
float course_height(u16 pos) { return translated ? height[near_unit(pos)] : 1; }
bool course_has_rock(void) { return !translated || rocks; }
bool course_has_mountains(void) { return !translated || mountains; }

bool course_tunnel(u16 pos)
{
    int u = unit_of(pos);
    return translated && u >= 0 && u < units && tunnel[u];
}

double course_width(u16 pos)
{
    int u = unit_of(pos);
    return translated && u >= 0 && u < units ? width[u] : 1.0;
}
