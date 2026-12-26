/* Draculos: the instrument's data: timbre profiles, stops, registrations.
 *
 * Profiles are timbre recipes; the table generator turns each into one band-limited
 * wave per octave band. Stops name a profile, a footage and a voicing; registrations
 * are sets of stops plus couplers and a room.
 *
 * The disposition is the Temple Church organ (Harrison & Harrison, 1926-27, installed
 * 1954), reduced to three divisions and 29 stops.
 */
#ifndef DRACULOS_RANKS_H
#define DRACULOS_RANKS_H

#include <stdint.h>

enum { NPROFILE = 11 };

enum profile {
    P_DIAPASON = 0,   /* Large Open Diapason, Open Wood */
    P_GEIGEN,         /* Small Open Diapason, Geigen, Octave, Super Octave */
    P_STOPPED,        /* Bourdon, Stopped Diapason, Quintaton, Sub Bourdon */
    P_OPENFLUTE,      /* Hohl Flote, Wald Flote, Principal 4 (flute side) */
    P_HARMONIC,       /* Harmonic Flute */
    P_STRING,         /* Echo Salicional, Viole, Contra Viola, Vox Angelica */
    P_MIXTURE,        /* Mixture IV, Mixture V */
    P_REED,           /* Tromba, Octave Tromba, Trumpet */
    P_BIGREED,        /* Tuba, Ophicleide, Double Trumpet, Horn */
    P_THINREED,       /* Oboe */
    P_WOODBASS        /* 32' and 16' pedal woods */
};

struct profile_def {
    const char *name;
    int16_t p_q8;              /* amplitude = 1 / n^(p/256) */
    int16_t notch_partial_q8;  /* x256; 0 = no notch */
    int16_t notch_db_q8;       /* negative dB x256 */
    int16_t notch_width_q8;    /* width in partials x256 */
    int16_t formant_hz;        /* 0 = none (striking reeds use a real formant) */
    int16_t formant_db;        /* boost at the formant */
    int16_t formant_oct_q8;    /* formant width in octaves x256 */
    uint8_t max_harm;          /* hard cap on partials */
    uint8_t odd_only;          /* stopped pipes are odd-dominant */
};

static const struct profile_def PROFILES[NPROFILE] = {
    /* name          p     notch  dB     width  formant  fdB  fOct  harm odd */
    {"diapason",    256,  1536,  -3072,  307,    0,      0,   0,    128, 0},
    {"geigen",      282,  1792,  -2560,  384,    0,      0,   0,    128, 0},
    {"stopped",     461,   768,  -3072,  205,    0,      0,   0,     64, 1},
    {"openflute",   410,   768,  -2304,  256,    0,      0,   0,     64, 0},
    {"harmonic",    320,  1024,  -1536,  154,    0,      0,   0,     64, 0},
    {"string",      179,  2048,  -3072,  512,    0,      0,   0,     96, 0},
    {"mixture",     230,     0,      0,    0,    0,      0,   0,    128, 0},
    {"reed",        141,     0,      0,    0, 1200,    10, 307,     96, 0},
    {"bigreed",     179,     0,      0,    0,  700,     9, 256,     96, 0},
    {"thinreed",    205,     0,      0,    0, 1800,    12, 205,     96, 0},
    {"woodbass",    384,   896,  -1536,  256,    0,      0,   0,     64, 0}
};

/* Divisions */
enum { DIV_GREAT = 0, DIV_SWELL, DIV_PEDAL, NDIV };

/* Footage in semitones from 8'. */
#define FT_32   (-24)
#define FT_16   (-12)
#define FT_8    0
#define FT_4    12
#define FT_2_23 19
#define FT_2    24
#define FT_1_35 26
#define FT_1_13 31
#define FT_1    36
#define FT_23   43

struct stop_def {
    const char *name;
    uint8_t division;
    uint8_t profile;
    int8_t footage;      /* semitones from 8' */
    int8_t level_db;     /* voicing level */
    int8_t pan;          /* -64..64 */
    uint8_t chiff;       /* 0..100 */
    uint8_t attack_ms;
    uint8_t release_ms;
    uint8_t pipes;       /* mixture pipes, 1 otherwise */
    int8_t sub[5];       /* extra footages, mixtures only */
    uint8_t wind_prio;   /* 1 = shed first when the wind runs short */
    int8_t tune_cents;   /* per-rank tuning offset */
    uint8_t key_lo, key_hi;  /* sounding compass, MIDI notes (0..127) */
};

enum {
    S_GR_DGEIGEN, S_GR_LGDIAP, S_GR_SMOPEN, S_GR_HOHL, S_GR_HARMFL,
    S_GR_OCTAVE, S_GR_WALD, S_GR_QUINT, S_GR_SUPEROCT, S_GR_MIXTURE,
    S_GR_TROMBA, S_GR_OCTROMBA,
    S_SW_QUINTATON, S_SW_OPENDIAP, S_SW_STOPDIAP, S_SW_SALIC, S_SW_VOXANG,
    S_SW_PRINCIPAL4, S_SW_MIXTURE, S_SW_OBOE, S_SW_HORN, S_SW_DTRUMPET, S_SW_TRUMPET,
    S_PD_DWOOD32, S_PD_SUBBOURDON, S_PD_OPENWOOD16, S_PD_OCTWOOD8,
    S_PD_OPHICLEIDE, S_PD_POSAUNE,
    NSTOP
};

/* Great sits slightly left, Swell right, Pedal centre. */
static const struct stop_def STOPS[NSTOP] = {
/*  name               div        profile      ft   lvl pan ch att rel pp sub                    wp  tune lo hi */
    {"Double Geigen 16", DIV_GREAT, P_GEIGEN,   FT_16, 1, -8, 18, 45, 90, 1, {0},                  7, -2, 0, 127},
    {"Large Open Diapason 8", DIV_GREAT, P_DIAPASON, FT_8, 2, -8, 30, 40, 80, 1, {0},               7,  0, 0, 127},
    {"Small Open Diapason 8", DIV_GREAT, P_GEIGEN, FT_8, -4, -8, 24, 40, 80, 1, {0},               6,  1, 0, 127},
    {"Hohl Flote 8",    DIV_GREAT, P_OPENFLUTE, FT_8,  -1, -10, 45, 50, 85, 1, {0},                 5,  0, 0, 127},
    {"Harmonic Flute 8", DIV_GREAT, P_HARMONIC, FT_8,  -6, -9, 40, 55, 90, 1, {0},                 5,  1, 0, 127},
    {"Octave 4",        DIV_GREAT, P_DIAPASON,  FT_4,  -5, -8, 20, 30, 70, 1, {0},                 7,  0, 0, 127},
    {"Wald Flote 4",    DIV_GREAT, P_OPENFLUTE, FT_4,  -8, -10, 35, 35, 75, 1, {0},                4, -1, 0, 127},
    {"Octave Quint 2 2/3", DIV_GREAT, P_DIAPASON, FT_2_23, -8, -8, 15, 28, 65, 1, {0},              6,  0, 0, 127},
    {"Super Octave 2",  DIV_GREAT, P_GEIGEN,    FT_2, -10, -8, 15, 25, 65, 1, {0},                 6,  0, 0, 127},
    {"Mixture IV",      DIV_GREAT, P_MIXTURE,   FT_2, -8, -6,  0, 22, 60, 4, {FT_2, FT_1_13, FT_1, FT_23}, 8, 0, 0, 127},
    {"Tromba 8",        DIV_GREAT, P_REED,      FT_8,  -2, -7,  0, 18, 70, 1, {0},                 9,  2, 0, 127},
    {"Octave Tromba 4", DIV_GREAT, P_REED,      FT_4,  -8, -7,  0, 15, 65, 1, {0},                 8, -2, 0, 127},

    {"Quintaton 16",    DIV_SWELL, P_STOPPED,   FT_16, -3, 10, 22, 55, 95, 1, {0},                 6,  0, 0, 127},
    {"Open Diapason 8", DIV_SWELL, P_DIAPASON,  FT_8,  -2, 10, 26, 40, 80, 1, {0},                 7,  0, 0, 127},
    {"Stopped Diapason 8", DIV_SWELL, P_STOPPED,FT_8,  -4, 10, 30, 50, 90, 1, {0},                 5,  1, 0, 127},
    {"Echo Salicional 8", DIV_SWELL, P_STRING,  FT_8,  -6, 12, 10, 60, 95, 1, {0},                 3,  0, 0, 127},
    {"Vox Angelica 8",  DIV_SWELL, P_STRING,    FT_8, -10, 12,  6, 60, 95, 1, {0},                 2,  6, 0, 77},
    {"Principal 4",     DIV_SWELL, P_DIAPASON,  FT_4,  -5, 10, 18, 32, 72, 1, {0},                 6,  0, 0, 127},
    {"Mixture V",       DIV_SWELL, P_MIXTURE,   FT_2_23, -7, 8, 0, 24, 62, 5, {FT_2_23, FT_2, FT_1_13, FT_1, FT_23}, 7, 0, 0, 127},
    {"Oboe 8",          DIV_SWELL, P_THINREED,  FT_8,  -6, 11,  0, 22, 70, 1, {0},                 8,  1, 0, 127},
    {"Horn 8",          DIV_SWELL, P_BIGREED,   FT_8,  -6, 11,  0, 30, 80, 1, {0},                 8, -1, 0, 127},
    {"Double Trumpet 16", DIV_SWELL, P_BIGREED, FT_16, -5, 10,  0, 20, 75, 1, {0},                 9,  0, 0, 127},
    {"Trumpet 8",       DIV_SWELL, P_REED,      FT_8,  -3, 10,  0, 18, 70, 1, {0},                 9, -1, 0, 127},

    {"Double Open Wood 32", DIV_PEDAL, P_WOODBASS, FT_32, -10, 0, 0, 120, 180, 1, {0},             9,  0, 0, 127},
    {"Sub Bourdon 32",  DIV_PEDAL, P_STOPPED,   FT_32, -12, 0,  0, 100, 160, 1, {0},                9,  1, 0, 127},
    {"Open Wood 16",    DIV_PEDAL, P_WOODBASS,  FT_16, -3, 0,  0,  90, 150, 1, {0},                9,  0, 0, 127},
    {"Octave Wood 8",   DIV_PEDAL, P_WOODBASS,  FT_8,  -7, 0,  0,  60, 110, 1, {0},                8,  0, 0, 127},
    {"Ophicleide 16",   DIV_PEDAL, P_BIGREED,   FT_16,  0, 0,  0,  45, 100, 1, {0},                9,  0, 0, 127},
    {"Posaune 8",       DIV_PEDAL, P_BIGREED,   FT_8,  -4, 0,  0,  40,  95, 1, {0},                8, -1, 0, 127}
};

/* Couplers */
enum {
    CP_SW_GR = 1u << 0,   /* Swell also plays on the Great keys */
    CP_GR_PED = 1u << 1,  /* Great also plays on the pedal keys */
    CP_SW_PED = 1u << 2,
    CP_MAN_16 = 1u << 3,  /* manual sub-octave */
    CP_MAN_4 = 1u << 4    /* manual super-octave */
};

/* Rooms */
enum { ROOM_TEMPLE = 0, ROOM_NAVE, ROOM_CHAPEL, ROOM_ROOM, ROOM_STUDIO, ROOM_ASTRAL, NROOM };

struct registration_def {
    const char *name;
    uint32_t stops;     /* bitmask over NSTOP */
    uint8_t couplers;
    uint8_t room;
    uint8_t swell;      /* 0..127, swell shoe */
    uint8_t gain_pct;   /* registration trim, 100 = unity */
};

/* Authoring helper: bit i of the mask. */
#define B(i) (1u << (i))

static const struct registration_def REGISTRATIONS[] = {
    {"Astral",   B(S_GR_LGDIAP)|B(S_GR_SMOPEN)|B(S_GR_OCTAVE)
                 |B(S_GR_QUINT)|B(S_GR_SUPEROCT)|B(S_GR_MIXTURE)|B(S_GR_TROMBA)
                 |B(S_SW_OPENDIAP)|B(S_SW_PRINCIPAL4)|B(S_SW_MIXTURE)|B(S_SW_TRUMPET),
                 CP_SW_GR, ROOM_ASTRAL, 112, 100},
    {"Plenum",   B(S_GR_LGDIAP)|B(S_GR_SMOPEN)|B(S_GR_HOHL)|B(S_GR_OCTAVE)|B(S_GR_SUPEROCT)
                 |B(S_GR_MIXTURE)|B(S_GR_QUINT), 0, ROOM_TEMPLE, 96, 100},
    {"Full Swell", B(S_SW_OPENDIAP)|B(S_SW_STOPDIAP)|B(S_SW_PRINCIPAL4)|B(S_SW_MIXTURE)
                 |B(S_SW_TRUMPET), CP_SW_GR, ROOM_TEMPLE, 110, 185},
    {"Great Fonds", B(S_GR_DGEIGEN)|B(S_GR_LGDIAP)|B(S_GR_SMOPEN)|B(S_GR_HOHL)|B(S_GR_OCTAVE)
                 |B(S_GR_WALD), 0, ROOM_TEMPLE, 96, 82},
    {"Strings & Celeste", B(S_SW_SALIC)|B(S_SW_VOXANG), CP_SW_GR, ROOM_TEMPLE, 120, 255},
    {"Solo Tromba", B(S_GR_LGDIAP)|B(S_GR_OCTAVE)|B(S_GR_TROMBA), 0, ROOM_TEMPLE, 96, 100},
    {"Horn & Strings", B(S_SW_SALIC)|B(S_SW_VOXANG)|B(S_SW_HORN)|B(S_SW_STOPDIAP), CP_SW_GR, ROOM_TEMPLE, 120, 228},
    {"Pedal Bombarde", B(S_PD_DWOOD32)|B(S_PD_SUBBOURDON)|B(S_PD_OPENWOOD16)|B(S_PD_OCTWOOD8)
                 |B(S_PD_OPHICLEIDE)|B(S_PD_POSAUNE), 0, ROOM_TEMPLE, 96, 100},
    {"Tutti",   B(S_GR_LGDIAP)|B(S_GR_SMOPEN)|B(S_GR_OCTAVE)|B(S_GR_SUPEROCT)|B(S_GR_MIXTURE)
                 |B(S_GR_TROMBA)|B(S_GR_OCTROMBA)|B(S_SW_OPENDIAP)|B(S_SW_PRINCIPAL4)|B(S_SW_MIXTURE)
                 |B(S_SW_TRUMPET)|B(S_PD_OPENWOOD16)|B(S_PD_OCTWOOD8)|B(S_PD_OPHICLEIDE),
                 CP_SW_GR|CP_SW_PED|CP_GR_PED, ROOM_TEMPLE, 110, 85}
};

enum { NREGISTRATION = (int)(sizeof REGISTRATIONS / sizeof REGISTRATIONS[0]) };

#endif
