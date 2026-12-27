/* ASTRAL CATHEDRAL - native VIBE FM pipe organ. */
#include "vibe.h"
#include "vibe_dsp.h"
#include "vibe_gfx.h"
#include "ac_engine.h"
#include "ac_room.h"
#include "ac_pulse.h"
#include "ac_input.h"
#include "ac_ui.h"

VIBE_PARALLEL_AUDIO

/* Optional second-screen stage: shown above the device by hosts that support it. All controls stay on the display. */
#define AC_STAGE 0
#define AC_VERSION "0.5.2"

/* ---- pages, modals ----------------------------------------------------------------------------------------- */
enum { PG_SOUND = 0, PG_TONE, PG_ROOM, PG_PULSE, PG_INPUT, PG_SAVE, PG_COUNT };
enum { MODAL_NONE = 0, MODAL_VALUE, MODAL_PATTERN, MODAL_CONFIRM };
enum { MSG_NONE = 0, MSG_TOAST };

/* ---- parameters -------------------------------------------------------------------------------------------- */
enum {
    P_SWELL, P_CHIFF, P_WIND, P_TREM,
    P_BRILLIANCE, P_ATTACK, P_RELEASE, P_TUNE,
    P_SPACE, P_ROOM_MIX, P_DECAY, P_PREDELAY,
    P_PULSE_TEMPO, P_PULSE_LEVEL, P_PULSE_TONE, P_PULSE_SWING, P_PATTERN,
    P_IN1, P_IN2, P_WINDLAYER, P_IN_SEND, P_IN_ON, P_IN_MODE,
    P_MASTER, P_COUNT
};

static const char *const SPACE_CHOICES[6] = { "TEMPLE", "NAVE", "CHAPEL", "ROOM", "STUDIO", "ASTRAL" };
static const char *const ONOFF_CHOICES[2] = { "OFF", "ON" };
static const char *const INMODE_CHOICES[2] = { "LINE", "MIC" };

static const vibe_param PARAMS[P_COUNT] = {
    { "swell",       "Swell",       0.0f, 127.0f, 112.0f, "",   0, 0 },
    { "chiff",       "Chiff",       0.0f, 127.0f, 100.0f, "",   0, 0 },
    { "wind",        "Wind",        0.0f, 127.0f, 100.0f, "",   0, 0 },
    { "trem",        "Trem",        0.0f, 127.0f, 0.0f,   "",   0, 0 },
    { "brilliance",  "Brilliance",  0.0f, 100.0f, 60.0f,  "",   0, 0 },
    { "attack",      "Attack",      25.0f, 200.0f, 100.0f, "%", 0, 0 },
    { "release",     "Release",     25.0f, 200.0f, 100.0f, "%", 0, 0 },
    { "tune",        "Tune",        -50.0f, 50.0f, 0.0f,   "ct", 0, 0 },
    { "space",       "Space",       0.0f, 5.0f,   5.0f,    "",   6, SPACE_CHOICES },
    { "room_mix",    "Room Mix",    0.0f, 127.0f, 92.0f,  "",   0, 0 },
    { "decay",       "Decay",       40.0f, 160.0f, 100.0f, "%", 0, 0 },
    { "predelay",    "Predelay",    0.0f, 200.0f, 90.0f,  "ms", 0, 0 },
    { "pulse_tempo", "Pulse Tempo", 40.0f, 200.0f, 96.0f, "BPM", 0, 0 },
    { "pulse_level", "Pulse Level", 0.0f, 127.0f, 60.0f,  "",   0, 0 },
    { "pulse_tone",  "Pulse Tone",  0.0f, 100.0f, 55.0f,  "",   0, 0 },
    { "pulse_swing", "Pulse Swing", 0.0f, 70.0f,  0.0f,   "%", 0, 0 },
    { "pattern",     "Pattern",     0.0f, 7.0f,   0.0f,   "",   8, PULSE_NAMES },
    { "in1",         "IN 1",        0.0f, 127.0f, 100.0f, "",   0, 0 },
    { "in2",         "IN 2",        0.0f, 127.0f, 100.0f, "",   0, 0 },
    { "wind_layer",  "Wind Layer",  0.0f, 127.0f, 0.0f,   "",   0, 0 },
    { "in_send",     "Input Send",  0.0f, 127.0f, 90.0f,  "",   0, 0 },
    { "input_on",    "Input",       0.0f, 1.0f,   0.0f,   "",   2, ONOFF_CHOICES },
    { "in_mode",     "Input Mode",  0.0f, 1.0f,   0.0f,   "",   2, INMODE_CHOICES },
    { "master",      "Master",      0.10f, 1.0f,  0.8f,   "",   0, 0 },
};

static const char *const GROUPS[P_COUNT] = {
    "SOUND", "SOUND", "SOUND", "SOUND",
    "TONE", "TONE", "TONE", "TONE",
    "ROOM", "ROOM", "ROOM", "ROOM",
    "PULSE", "PULSE", "PULSE", "PULSE", "PULSE",
    "INPUT", "INPUT", "INPUT", "INPUT", "INPUT", "INPUT",
    "OUTPUT"
};

static const int PAGE_PARAM[PG_COUNT][4] = {
    { P_SWELL, P_CHIFF, P_WIND, P_TREM },
    { P_BRILLIANCE, P_ATTACK, P_RELEASE, P_TUNE },
    { P_SPACE, P_ROOM_MIX, P_DECAY, P_PREDELAY },
    { P_PULSE_TEMPO, P_PULSE_LEVEL, P_PULSE_TONE, P_PULSE_SWING },
    { P_IN1, P_IN2, P_WINDLAYER, P_IN_SEND },
    { P_SWELL, P_ROOM_MIX, P_PULSE_LEVEL, P_MASTER },
};

/* ---- stops per division ------------------------------------------------------------------------------------ */
static const uint8_t DIV_STOPS[3][12] = {
    { S_GR_DGEIGEN, S_GR_LGDIAP, S_GR_SMOPEN, S_GR_HOHL, S_GR_HARMFL, S_GR_OCTAVE,
      S_GR_WALD, S_GR_QUINT, S_GR_SUPEROCT, S_GR_MIXTURE, S_GR_TROMBA, S_GR_OCTROMBA },
    { S_SW_QUINTATON, S_SW_OPENDIAP, S_SW_STOPDIAP, S_SW_SALIC, S_SW_VOXANG, S_SW_PRINCIPAL4,
      S_SW_MIXTURE, S_SW_OBOE, S_SW_HORN, S_SW_DTRUMPET, S_SW_TRUMPET, 255 },
    { S_PD_DWOOD32, S_PD_SUBBOURDON, S_PD_OPENWOOD16, S_PD_OCTWOOD8, S_PD_OPHICLEIDE, S_PD_POSAUNE,
      255, 255, 255, 255, 255, 255 },
};
static const int DIV_COUNT[3] = { 12, 11, 6 };
static const char *const DIV_NAMES[3] = { "GREAT", "SWELL", "PEDAL" };
static const char *const SEC_NAMES[6] = { "SOUND", "TONE", "ROOM", "PULSE", "INPUT", "SAVE" };

/* ---- audio state (audio flow only, except as noted) ------------------------------------------------------- */
static struct organ org;
static struct room rm;
static struct pulse_state pulse;
static struct wind_state wind;
static int32_t wet_l[BLOCK], wet_r[BLOCK], send_mix[BLOCK];
static float ring_l[BLOCK], ring_r[BLOCK];
static int ring_pos = BLOCK, ring_len = BLOCK;
static int32_t dc_l, dc_r;

static float wet_duck_env = 0.0f, wet_duck_atk = 0.0f, wet_duck_rel = 0.0f;
static int wet_duck_hold = 0;
static int note_duck_trig = 0;
static float glue_env = 0.0f, glue_atk = 0.0f, glue_rel = 0.0f;
static float sub_lp_l = 0.0f, sub_lp_r = 0.0f, sub_k = 0.0f;

static int last_swell = -1, last_chiff = -1, last_wind = -1, last_trem = -1;
static int last_brill = -1, last_attack = -1, last_release = -1, last_tune = -9999;
static int last_space = -1, last_mix = -1, last_decay = -1, last_predelay = -1;
static int last_pulse_tone = -1;
static float last_master = -1.0f;

#define IQN 2048
static int32_t iq_l[IQN], iq_r[IQN];
static uint32_t iqw, iqr;

/* ---- control-to-audio handoff ------------------------------------------------------------------------------ */
static volatile uint32_t reg_stops_v, reg_couplers_v, reg_req = 1;
static volatile int reg_trim_v = 100;
static uint32_t reg_done;
static volatile int pulse_internal_on;
static int audio_pedal_only;
static int audio_has_pedal;
static volatile int ui_step = -1;
static volatile float ui_peak = 0.0f;
static volatile float ui_peak_l = 0.0f, ui_peak_r = 0.0f;
static volatile float ui_phase = 0.0f;
static volatile int ui_voices = 0;
static volatile uint32_t ui_voice_mask = 0;
static volatile uint32_t ui_pipe_mask = 0;
static float ui_sr = 48000.0f;
static volatile float ui_in1_peak = 0.0f, ui_in2_peak = 0.0f;
static volatile int ui_in_present = 0;

#if AC_STAGE
#define STAGE_W 832
#define STAGE_H 468
static uint16_t stage_px[STAGE_W * STAGE_H];
static int stage_anim;
#endif

/* ---- editable patterns (control flow) and published words ------------------------------------------------- */
static uint8_t pat_steps[PULSE_PATTERNS][PULSE_STEPS];
static uint8_t pat_mem[PULSE_PATTERNS][PULSE_STEPS];
static volatile uint32_t pat_lo[PULSE_PATTERNS], pat_hi[PULSE_PATTERNS];

static void publish_pattern(int p)
{
    uint32_t lo = 0, hi = 0;
    for (int s = 0; s < 8; ++s) lo |= ((uint32_t)(pat_steps[p][s] & 15)) << (4 * s);
    for (int s = 8; s < 16; ++s) hi |= ((uint32_t)(pat_steps[p][s] & 15)) << (4 * (s - 8));
    pat_lo[p] = lo;
    pat_hi[p] = hi;
}

static void publish_all_patterns(void)
{
    for (int p = 0; p < PULSE_PATTERNS; ++p) publish_pattern(p);
}

/* ---- record / persistence ---------------------------------------------------------------------------------- */
#define AC_MAGIC 0x41434154u

struct ac_record {
    uint32_t magic;
    uint32_t version;
    uint32_t stops;
    uint32_t couplers;
    int32_t preset;
    float params[P_COUNT];
    uint32_t pat_lo[PULSE_PATTERNS];
    uint32_t pat_hi[PULSE_PATTERNS];
    uint32_t checksum;
};

static uint32_t rec_checksum(const struct ac_record *r)
{
    const uint32_t *w = (const uint32_t *)r;
    int n = (int)((sizeof(struct ac_record) - sizeof(uint32_t)) / sizeof(uint32_t));
    uint32_t h = 2166136261u;
    for (int i = 0; i < n; ++i) { h ^= w[i]; h *= 16777619u; }
    return h;
}

static uint32_t cur_stops, cur_couplers;
static int cur_preset;
static int slot_used[8];
static int dirty, dirty_frames;
static struct ac_record undo_rec;
static int undo_valid;

/* ---- control flow state ------------------------------------------------------------------------------------ */
static int page = PG_SOUND;
static int division = 0;
static int stop_page = 0;
static int help;
static int modal;
static int modal_param;
static int save_page_sel;
static int input_mode;
static int input_requested;
static int ui_frames;
static char toast[24];
static int toast_frames;
static int value_drag;
static int intro_frames;
static int intro_done;
static int sustain_on;
static uint8_t sustained_note[128];
static int stage_drag_param = -1;
#if AC_STAGE
static int stage_drag_x;
static float stage_drag_value;
#endif
static int plate_drag_idx = -1;
static int plate_drag_x;
static float plate_drag_value;
static int plate_drag_moved;
static int plate_drag_undo;

#define QN 64
static struct { uint8_t note, on, vel; } nq[QN];
static volatile uint32_t nqw, nqr;

static const char *const HELP_SOUND[] = {
    "KEYS / MIDI", "play the organ",
    "A", "division: GREAT / SWELL / PEDAL",
    "B", "registration preset",
    "DATA", "pulse pattern",
    "ENCODERS 1-4", "SWELL / CHIFF / WIND / TREM",
    "F1 / F2", "stop page prev / next",
    "F3", "reset to the selected registration",
    "F4 / F5", "open presets page",
    "F6", "this overview",
    "CC64 / PEDAL", "sustain notes",
    "CC11 / PEDAL EXPR", "swell level",
    "HOME", "close overview",
};
static const char *const HELP_TONE[] = {
    "ENCODERS 1-4", "BRILLIANCE / ATTACK / RELEASE / TUNE",
    "F1", "reset tone values",
    "F6", "this overview",
};
static const char *const HELP_ROOM[] = {
    "A / ENCODER 1", "room: TEMPLE .. ASTRAL",
    "ENCODERS 2-4", "ROOM MIX / DECAY / PREDELAY",
    "TAP A ROOM", "select room",
    "F1 / F2", "previous / next room",
    "F3", "ASTRAL room",
    "F4", "default room values",
    "F6", "this overview",
};
static const char *const HELP_PULSE[] = {
    "DATA", "choose pattern",
    "ENCODERS 1-4", "TEMPO / LEVEL / TONE / SWING",
    "TAP A STEP", "toggle step 0 / tick",
    "PADS 1-16", "toggle steps on this page",
    "F1 / F2", "play / stop pulse (without host transport)",
    "F3", "clear pattern",
    "F4", "open pattern list",
    "F5", "reset pattern",
    "F6", "this overview",
};
static const char *const HELP_INPUT[] = {
    "TAP INPUT", "switch inputs ON / OFF",
    "F1 / F2", "input ON / OFF",
    "F3 / F4", "LINE / MIC",
    "ENCODERS 1-4", "IN 1 / IN 2 / WIND LAYER / ROOM SEND",
    "F6", "this overview",
};
static const char *const HELP_SAVE[] = {
    "TAP A ROW", "select slot",
    "F1", "load selected slot",
    "F2", "save current state to selected user slot",
    "F3", "delete selected user slot",
    "F4", "undo last change",
    "F5 / F6", "page prev / next",
    "HOME", "this overview",
};

static const char *const *help_rows(int *n)
{
    switch (page) {
    case PG_SOUND: *n = (int)(sizeof HELP_SOUND / sizeof HELP_SOUND[0] / 2); return HELP_SOUND;
    case PG_TONE: *n = (int)(sizeof HELP_TONE / sizeof HELP_TONE[0] / 2); return HELP_TONE;
    case PG_ROOM: *n = (int)(sizeof HELP_ROOM / sizeof HELP_ROOM[0] / 2); return HELP_ROOM;
    case PG_PULSE: *n = (int)(sizeof HELP_PULSE / sizeof HELP_PULSE[0] / 2); return HELP_PULSE;
    case PG_INPUT: *n = (int)(sizeof HELP_INPUT / sizeof HELP_INPUT[0] / 2); return HELP_INPUT;
    default: *n = (int)(sizeof HELP_SAVE / sizeof HELP_SAVE[0] / 2); return HELP_SAVE;
    }
}

/* ---- small text helpers ------------------------------------------------------------------------------------ */
static void sapp(char **d, const char *s) { while (*s) *(*d)++ = *s++; *(*d) = 0; }
static int sint_len(const char *s) { int n = 0; while (s[n]) ++n; return n; }

static void set_toast(const char *s)
{
    char *p = toast;
   	int k = 0;
    while (*s && k < (int)sizeof toast - 1) { *p++ = *s++; ++k; }
    *p = 0;
    toast_frames = 100;
}

static void octave_range(char *out);

static void format_value(int p, char *out, int cap)
{
    (void)cap;
    const vibe_param *d = &PARAMS[p];
    float v = vibe_param_get(p);
    char *w = out;
    if (d->steps > 1 && d->choices) {
        int k = (int)(v + 0.5f);
        if (k < 0) k = 0;
        if (k >= d->steps) k = d->steps - 1;
        sapp(&w, d->choices[k]);
        return;
    }
    if (p == P_MASTER) {
        char *q = vg_itoa((int)(v * 100.0f + 0.5f), w);
        w += sint_len(q);
        sapp(&w, "%");
        return;
    }
    if (d->unit[0] == '%' || d->unit[0] == 'B') {
        char *q = vg_itoa((int)(v + 0.5f), w);
        w += sint_len(q);
        if (d->unit[0] == 'B') sapp(&w, " ");
        sapp(&w, d->unit);
        return;
    }
    if (d->unit[0] == 'm') {
        char *q = vg_itoa((int)(v + 0.5f), w);
        w += sint_len(q);
        sapp(&w, "ms");
        return;
    }
    if (d->unit[0] == 'c') {
        if (v >= 0) sapp(&w, "+");
        char *q = vg_itoa((int)(v + (v >= 0 ? 0.5f : -0.5f)), w);
        w += sint_len(q);
        sapp(&w, "ct");
        return;
    }
    vg_itoa((int)(v + (v >= 0 ? 0.5f : -0.5f)), w);
}

static int pgeti(int idx)
{
    float v = vibe_param_get(idx);
    return (int)(v + (v >= 0.0f ? 0.5f : -0.5f));
}

static float param_step_for(int p)
{
    const vibe_param *d = &PARAMS[p];
    if (d->steps > 1) return 1.0f;
    float step = (d->max - d->min) / 100.0f;
    if (p == P_MASTER) step = 0.01f;
    if (step < 0.0001f) step = 1.0f;
    return step;
}

/* ---- record snapshot, undo, storage ----------------------------------------------------------------------- */
static void snapshot(struct ac_record *r)
{
    dr_memset(r, 0, sizeof *r);
    r->magic = AC_MAGIC;
    r->version = 5;
    r->stops = cur_stops;
    r->couplers = cur_couplers;
    r->preset = cur_preset;
    for (int i = 0; i < P_COUNT; ++i) r->params[i] = vibe_param_get(i);
    r->params[P_IN_ON] = 0.0f;             /* input never starts by itself on load */
    for (int p = 0; p < PULSE_PATTERNS; ++p) {
        uint32_t lo = 0, hi = 0;
        for (int s = 0; s < 8; ++s) lo |= ((uint32_t)(pat_steps[p][s] & 15)) << (4 * s);
        for (int s = 8; s < 16; ++s) hi |= ((uint32_t)(pat_steps[p][s] & 15)) << (4 * (s - 8));
        r->pat_lo[p] = lo; r->pat_hi[p] = hi;
    }
    r->checksum = rec_checksum(r);
}

static void publish_registration(void)
{
    reg_stops_v = cur_stops;
    reg_couplers_v = cur_couplers;
    reg_trim_v = (cur_preset >= 0 && cur_preset < NREGISTRATION) ? REGISTRATIONS[cur_preset].gain_pct : 100;
    VIBE_RELEASE();
    reg_req++;
}

static void set_vibe_param(int p, float v)
{
    const vibe_param *d = &PARAMS[p];
    if (v < d->min) v = d->min;
    if (v > d->max) v = d->max;
    if (d->steps > 1) v = (float)(int)(v + 0.5f);
    vibe_param_set(p, v);
    if (p == P_IN_ON && v >= 0.5f && !input_requested) {
        vibe_request(VIBE_REQ_AUDIO_INPUT);
        vibe_input_mode(0, input_mode ? VIBE_IN_MIC : VIBE_IN_LINE);
        vibe_input_mode(1, input_mode ? VIBE_IN_MIC : VIBE_IN_LINE);
        input_requested = 1;
    }
}

static void record_undo(void)
{
    snapshot(&undo_rec);
    undo_valid = 1;
}

static void mark_dirty(void)
{
    dirty = 1;
    dirty_frames = 30;
}

static void restore_record(const struct ac_record *r, int mark)
{
    cur_preset = r->preset;
    if (cur_preset < 0 || cur_preset >= NREGISTRATION) cur_preset = 0;
    cur_stops = r->stops;
    cur_couplers = r->couplers;
    if (cur_stops == 0) {
        cur_stops = REGISTRATIONS[cur_preset].stops;
        cur_couplers = REGISTRATIONS[cur_preset].couplers;
    }
    for (int i = 0; i < P_COUNT; ++i) if (i != P_IN_ON) set_vibe_param(i, r->params[i]);
    input_requested = 0;
    ui_in_present = 0;
    set_vibe_param(P_IN_ON, 0.0f);
    for (int p = 0; p < PULSE_PATTERNS; ++p) {
        for (int s = 0; s < 8; ++s) pat_steps[p][s] = (uint8_t)((r->pat_lo[p] >> (4 * s)) & 15);
        for (int s = 8; s < 16; ++s) pat_steps[p][s] = (uint8_t)((r->pat_hi[p] >> (4 * (s - 8))) & 15);
        for (int s = 0; s < PULSE_STEPS; ++s)
            if (pat_steps[p][s] != 0) pat_mem[p][s] = pat_steps[p][s];
    }
    publish_all_patterns();
    publish_registration();
    if (mark) mark_dirty();
}

static int record_valid(const struct ac_record *r)
{
    return r->magic == AC_MAGIC && r->version == 5 && r->checksum == rec_checksum(r);
}

static int load_store(const char *name, int mark)
{
    struct ac_record r;
    int n = vibe_store_read(name, &r, (int)sizeof r);
    if (n != (int)sizeof r || !record_valid(&r)) return 0;
    restore_record(&r, mark);
    return 1;
}

static void save_store(const char *name)
{
    struct ac_record r;
    snapshot(&r);
    vibe_store_write(name, &r, (int)sizeof r);
}

static void slot_name(int slot, char *out)
{
    char *w = out;
    sapp(&w, "user");
    char *q = vg_itoa(slot + 1, w);
    w += sint_len(q);
    sapp(&w, ".cfg");
}

static void refresh_slots(void)
{
    for (int i = 0; i < 8; ++i) {
        char nm[16];
        slot_name(i, nm);
        slot_used[i] = vibe_store_size(nm) > 0 ? 1 : 0;
    }
}

static void apply_preset(int idx)
{
    if (idx < 0 || idx >= NREGISTRATION) return;
    cur_preset = idx;
    cur_stops = REGISTRATIONS[idx].stops;
    cur_couplers = REGISTRATIONS[idx].couplers;
    publish_registration();
    set_vibe_param(P_SPACE, (float)REGISTRATIONS[idx].room);
    set_vibe_param(P_SWELL, (float)REGISTRATIONS[idx].swell);
    mark_dirty();
}

/* ---- note queue and engine block --------------------------------------------------------------------------- */
static void queue_note(int note, int on, int vel)
{
    uint32_t w = nqw;
    if (w - nqr >= QN) return;
    if (vel < 1) vel = 1;
    if (vel > 127) vel = 127;
    nq[w % QN].note = (uint8_t)note;
    nq[w % QN].on = (uint8_t)(on ? 1 : 0);
    nq[w % QN].vel = (uint8_t)vel;
    VIBE_RELEASE();
    nqw = w + 1;
}

static void apply_value_changes(void)
{
    int v;
    v = pgeti(P_SWELL); if (v < 0) v = 0; if (v > 127) v = 127;
    if (v != last_swell) { organ_set_swell(&org, v); last_swell = v; }
    v = pgeti(P_CHIFF); if (v < 0) v = 0; if (v > 127) v = 127;
    if (v != last_chiff) { organ_set_chiff(&org, v); last_chiff = v; }
    v = pgeti(P_WIND); if (v < 0) v = 0; if (v > 127) v = 127;
    if (v != last_wind) { organ_set_wind(&org, v); last_wind = v; }
    v = pgeti(P_TREM); if (v < 0) v = 0; if (v > 127) v = 127;
    if (v != last_trem) {
        organ_set_trem(&org, DIV_GREAT, v);
        organ_set_trem(&org, DIV_SWELL, v);
        organ_set_trem(&org, DIV_PEDAL, v);
        last_trem = v;
    }
    v = pgeti(P_BRILLIANCE);
    if (v != last_brill) { organ_set_tone(&org, v); last_brill = v; }
    v = pgeti(P_ATTACK);
    if (v != last_attack) { organ_set_attack(&org, v); last_attack = v; }
    v = pgeti(P_RELEASE);
    if (v != last_release) { organ_set_release(&org, v); last_release = v; }
    v = pgeti(P_TUNE);
    if (v != last_tune) { organ_set_tune(&org, v); last_tune = v; }
    v = pgeti(P_SPACE);
    if (v != last_space) { room_set_preset(&rm, v); last_space = v; }
    v = pgeti(P_ROOM_MIX); if (v < 0) v = 0; if (v > 127) v = 127;
    if (v != last_mix) { room_set_wet(&rm, v); last_mix = v; }
    v = pgeti(P_DECAY);
    if (v != last_decay) { room_set_decay(&rm, v); last_decay = v; }
    v = pgeti(P_PREDELAY);
    if (v != last_predelay) { room_set_predelay(&rm, v); last_predelay = v; }
    v = pgeti(P_PULSE_TONE);
    if (v != last_pulse_tone) { organ_set_pulse_tone(&org, v); last_pulse_tone = v; }
    float m = vibe_param_get(P_MASTER);
    if (m < 0.10f) m = 0.10f;             /* never leave the organ completely muted by accident */
    if (m > 1.0f) m = 1.0f;
    last_master = m;

    uint32_t rq = reg_req;
    if (rq != reg_done) {
        VIBE_ACQUIRE();
        uint32_t stops = reg_stops_v, cpl = reg_couplers_v;
        int trim = reg_trim_v;
        organ_set_registration(&org, stops, cpl);
        organ_set_trim(&org, trim);
        VIBE_RELEASE();
        uint32_t manual = 0, pedal_any = 0;
        for (int i = 0; i < NSTOP; ++i) {
            if (!((stops >> i) & 1u)) continue;
            if (STOPS[i].division == DIV_PEDAL) pedal_any = 1;
            else manual = 1;
        }
        audio_pedal_only = manual ? 0 : 1;
        audio_has_pedal = (pedal_any || (cpl & (CP_GR_PED | CP_SW_PED))) ? 1 : 0;
        reg_done = rq;
    }
}

static void render_engine_block(void)
{
    apply_value_changes();

    const vibe_transport_info *tp = vibe_transport();
    int host_has = tp->has ? 1 : 0;
    int host_playing = tp->playing ? 1 : 0;
    double host_beat = tp->beat;
    float tempo = vibe_param_get(P_PULSE_TEMPO);
    if (tempo < 40.0f) tempo = 40.0f; if (tempo > 200.0f) tempo = 200.0f;
    float host_bpm = tp->bpm > 0.0f ? tp->bpm : tempo;

    static float wind_l[BLOCK], wind_r[BLOCK];
    float pulse_level = vibe_param_get(P_PULSE_LEVEL) / 127.0f;
    float pulse_swing = vibe_param_get(P_PULSE_SWING) / 100.0f;
    if (pulse_level < 0.0f) pulse_level = 0.0f; if (pulse_level > 1.0f) pulse_level = 1.0f;
    if (pulse_swing < 0.0f) pulse_swing = 0.0f; if (pulse_swing > 1.0f) pulse_swing = 1.0f;
    int pat_idx = pgeti(P_PATTERN);
    if (pat_idx < 0) pat_idx = 0; if (pat_idx >= PULSE_PATTERNS) pat_idx = PULSE_PATTERNS - 1;
    uint8_t patbuf[PULSE_STEPS];
    uint32_t lo = pat_lo[pat_idx], hi = pat_hi[pat_idx];
    for (int s = 0; s < 8; ++s) patbuf[s] = (uint8_t)((lo >> (4 * s)) & 15);
    for (int s = 8; s < 16; ++s) patbuf[s] = (uint8_t)((hi >> (4 * (s - 8))) & 15);
    struct pulse_ev pev[16];
    int duck_trig = note_duck_trig;
    note_duck_trig = 0;
    int nev = pulse_step_block(&pulse, BLOCK, patbuf, tempo, host_has, host_playing, host_beat, host_bpm, pulse_internal_on, pulse_swing, pev, 16);
    for (int e = 0; e < nev; ++e) {
        if (pev[e].note < 0) continue;
        if (pev[e].on) {
            if (pev[e].accent >= 96 || pev[e].pedal) duck_trig = 1;
            int32_t g = (int32_t)(pulse_level * ((float)pev[e].accent / 127.0f) * 32768.0f);
            if (g < 1) g = 1;
            if (g > 32768) g = 32768;
            organ_note_on_src(&org, pev[e].note, pev[e].pedal, 1, g, 100);
        } else {
            organ_note_off_src(&org, pev[e].note, 1);
        }
    }
    ui_step = pulse.step_out;
    ui_phase = pulse.phase_out;

    float wind_lvl = vibe_param_get(P_WINDLAYER) / 127.0f;
    if (wind_lvl < 0.0f) wind_lvl = 0.0f; if (wind_lvl > 1.0f) wind_lvl = 1.0f;
    wind_render(&wind, wind_l, wind_r, BLOCK, wind_lvl);

    organ_render(&org, org.dry_l, org.dry_r, org.send, BLOCK);
    int vc = 0;
    uint32_t vmask = 0, pmask = 0;
    for (int i = 0; i < MAXVOICE; ++i) {
        if (!org.voice[i].active) continue;
        vc++;
        vmask |= 1u << i;
        int n = org.voice[i].note;
        if (n >= 36 && n <= 96) {
            int b = (n - 36) * 15 / 60;
            if (b < 0) b = 0; if (b > 15) b = 15;
            pmask |= 1u << b;
        }
    }
    ui_voices = vc;
    ui_voice_mask = vmask;
    ui_pipe_mask = pmask;

    int send_in = pgeti(P_IN_SEND);
    if (send_in < 0) send_in = 0; if (send_in > 127) send_in = 127;
    for (int i = 0; i < BLOCK; ++i) {
        int32_t s = org.send[i];
        int32_t wi = (int32_t)((wind_l[i] + wind_r[i]) * 0.5f * 32768.0f * 0.9f);
        s += wi;
        if (iqr != iqw) {
            int32_t il = iq_l[iqr & (IQN - 1)];
            int32_t ir = iq_r[iqr & (IQN - 1)];
            iqr++;
            s += (int32_t)(((int64_t)(il + ir) * send_in) / (2 * 127));
        }
        send_mix[i] = s;
    }
    room_render(&rm, send_mix, BLOCK, wet_l, wet_r);

    if (duck_trig) wet_duck_hold = (int)(0.012f * ui_sr + 0.5f);
    static const float duck_depth[6] = {0.40f, 0.36f, 0.30f, 0.16f, 0.16f, 0.40f};
    int sp_i = pgeti(P_SPACE);
    if (sp_i < 0 || sp_i >= 6) sp_i = 0;
    float mix01 = vibe_param_get(P_ROOM_MIX) / 127.0f;
    if (mix01 < 0.0f) mix01 = 0.0f;
    if (mix01 > 1.0f) mix01 = 1.0f;
    float duck_max = duck_depth[sp_i];

    float peak_l = 0.0f, peak_r = 0.0f;
    for (int i = 0; i < BLOCK; ++i) {
        int32_t wi_l = (int32_t)(wind_l[i] * 32768.0f);
        int32_t wi_r = (int32_t)(wind_r[i] * 32768.0f);
        int target_on = wet_duck_hold > 0;
        if (wet_duck_hold > 0) wet_duck_hold--;
        if (target_on) wet_duck_env = 1.0f + (wet_duck_env - 1.0f) * wet_duck_atk;
        else wet_duck_env *= wet_duck_rel;
        float wet_gain = 1.0f - wet_duck_env * duck_max * mix01;
        if (wet_gain < 0.50f) wet_gain = 0.50f;
        if (wet_gain > 1.0f) wet_gain = 1.0f;
        int32_t inl = org.dry_l[i] + (int32_t)((float)wet_l[i] * wet_gain) + wi_l;
        int32_t inr = org.dry_r[i] + (int32_t)((float)wet_r[i] * wet_gain) + wi_r;
        dc_l += (inl - dc_l + 128) >> 8;
        dc_r += (inr - dc_r + 128) >> 8;
        float xl = (float)(inl - dc_l) * (1.0f / 32768.0f);
        float xr = (float)(inr - dc_r) * (1.0f / 32768.0f);
        float mid = 0.5f * (xl + xr);
        float side_l = xl - mid;
        float side_r = xr - mid;
        sub_lp_l += (side_l - sub_lp_l) * sub_k;
        sub_lp_r += (side_r - sub_lp_r) * sub_k;
        xl = mid + (side_l - sub_lp_l);
        xr = mid + (side_r - sub_lp_r);
        float apk = vd_absf(xl) > vd_absf(xr) ? vd_absf(xl) : vd_absf(xr);
        if (apk > glue_env) glue_env = apk + (glue_env - apk) * glue_atk;
        else glue_env = apk + (glue_env - apk) * glue_rel;
        float gr = 1.0f;
        if (glue_env > 0.38f) {
            float over = glue_env - 0.38f;
            float target = 0.38f + over * 0.45f;
            gr = target / glue_env;
        }
        float fl = vd_tanh(xl * gr * 1.18f) * last_master;
        float fr = vd_tanh(xr * gr * 1.18f) * last_master;
        if (!(fl == fl)) fl = 0.0f;
        if (!(fr == fr)) fr = 0.0f;
        if (fl < -1.0f) fl = -1.0f;
        if (fl > 1.0f) fl = 1.0f;
        if (fr < -1.0f) fr = -1.0f;
        if (fr > 1.0f) fr = 1.0f;
        ring_l[i] = fl; ring_r[i] = fr;
        float al = vd_absf(fl), ar = vd_absf(fr);
        if (al > peak_l) peak_l = al;
        if (ar > peak_r) peak_r = ar;
    }
    ui_peak_l = peak_l;
    ui_peak_r = peak_r;
    ui_peak = peak_l > peak_r ? peak_l : peak_r;
    ring_pos = 0;
    ring_len = BLOCK;
}

static void consume_notes(void)
{
    uint32_t w = nqw;
    VIBE_ACQUIRE();
    for (uint32_t k = nqr; k != w; ++k) {
        int note = nq[k % QN].note;
        uint8_t vel = nq[k % QN].vel;
        if (nq[k % QN].on) {
            if (vel >= 96) note_duck_trig = 1;
            organ_note_on_vel(&org, note, audio_pedal_only || (audio_has_pedal && note < 48), vel);
        } else {
            organ_note_off(&org, note);
        }
    }
    VIBE_RELEASE();
    nqr = w;
}

/* ---- geometry helpers -------------------------------------------------------------------------------------- */
#define TAB_X0 10
#define TAB_W 76
#define TAB_Y 44
#define TAB_H 30
#define VAL_X0 10
#define VAL_W 115
#define VAL_Y 208
#define VAL_H 70
#define SLOTS_PER_PAGE 6

/* shared modal value geometry: drawing and touch hit-testing use the same rectangles */
#define MV_PANEL_X 30
#define MV_PANEL_Y 52
#define MV_PANEL_W 420
#define MV_PANEL_H 212
#define MV_SLIDER_X 50
#define MV_SLIDER_Y 158
#define MV_SLIDER_W 380
#define MV_SLIDER_H 22
#define MV_BTN_Y 194
#define MV_BTN_H 36
#define MV_MINUS_X 50
#define MV_MINUS_W 90
#define MV_RESET_X 160
#define MV_RESET_W 160
#define MV_PLUS_X 340
#define MV_PLUS_W 90
#define MV_DONE_X 170
#define MV_DONE_Y 238
#define MV_DONE_W 140
#define MV_DONE_H 24

static const struct ui_rect R_TAB[PG_COUNT] = {
    {10, 44, 76, 30}, {86, 44, 76, 30}, {162, 44, 76, 30},
    {238, 44, 76, 30}, {314, 44, 76, 30}, {390, 44, 76, 30}
};
static const struct ui_rect R_PLATE[4] = {
    {10, 208, 115, 70}, {125, 208, 115, 70}, {240, 208, 115, 70}, {355, 208, 115, 70}
};
static const struct ui_rect R_DIV[3] = {
    {10, 80, 74, 26}, {88, 80, 74, 26}, {166, 80, 74, 26}
};
static const struct ui_rect R_CPL[5] = {
    {256, 80, 40, 26}, {299, 80, 40, 26}, {342, 80, 40, 26}, {385, 80, 40, 26}, {428, 80, 40, 26}
};
static const struct ui_rect R_STOP[4] = {
    {10, 112, 226, 38}, {244, 112, 226, 38}, {10, 152, 226, 38}, {244, 152, 226, 38}
};
static const struct ui_rect R_ROOM[6] = {
    {10, 82, 150, 30}, {165, 82, 150, 30}, {320, 82, 150, 30},
    {10, 116, 150, 30}, {165, 116, 150, 30}, {320, 116, 150, 30}
};
static const struct ui_rect R_STEP[16] = {
    {8, 104, 53, 46}, {65, 104, 53, 46}, {122, 104, 53, 46}, {179, 104, 53, 46},
    {236, 104, 53, 46}, {293, 104, 53, 46}, {350, 104, 53, 46}, {407, 104, 53, 46},
    {8, 156, 53, 46}, {65, 156, 53, 46}, {122, 156, 53, 46}, {179, 156, 53, 46},
    {236, 156, 53, 46}, {293, 156, 53, 46}, {350, 156, 53, 46}, {407, 156, 53, 46}
};
static const struct ui_rect R_SLOT[6] = {
    {10, 84, 150, 36}, {165, 84, 150, 36}, {320, 84, 150, 36},
    {10, 126, 150, 36}, {165, 126, 150, 36}, {320, 126, 150, 36}
};
static const struct ui_rect R_INPUT_SW = {10, 82, 460, 44};
static const struct ui_rect R_INPUT_LINE = {10, 132, 160, 36};
static const struct ui_rect R_INPUT_MIC = {180, 132, 160, 36};

static int rect_at(const struct ui_rect *r, int n, int x, int y)
{
    for (int i = 0; i < n; ++i)
        if (x >= r[i].x && x < r[i].x + r[i].w && y >= r[i].y && y < r[i].y + r[i].h) return i;
    return -1;
}

static int tab_at(int x, int y) { return rect_at(R_TAB, PG_COUNT, x, y); }
static int tab_x(int i) { return R_TAB[i].x; }
static int val_x(int i) { return R_PLATE[i].x; }
static int stop_cell_at(int x, int y) { return rect_at(R_STOP, 4, x, y); }
static int room_cell_at(int x, int y) { return rect_at(R_ROOM, 6, x, y); }
static int step_cell_at(int x, int y) { return rect_at(R_STEP, 16, x, y); }
static int slot_cell_at(int x, int y) { return rect_at(R_SLOT, SLOTS_PER_PAGE, x, y); }
static int div_chip_at(int x, int y) { return rect_at(R_DIV, 3, x, y); }
static int coupler_at(int x, int y) { return rect_at(R_CPL, 5, x, y); }
static int plate_at(int x, int y) { return rect_at(R_PLATE, 4, x, y); }

/* ---- page actions ------------------------------------------------------------------------------------------ */
static void open_page(int p)
{
    if (p < 0 || p >= PG_COUNT) return;
    page = p;
    modal = 0;
    help = 0;
    stop_page = 0;
    stage_drag_param = -1;
    plate_drag_idx = -1;
    if (p == PG_SAVE) refresh_slots();
}

static void toggle_stop(int idx)
{
    if (idx < 0 || idx >= NSTOP) return;
    record_undo();
    cur_stops ^= (1u << idx);
    publish_registration();
    mark_dirty();
}

static const uint8_t COUPLER_BITS[5] = { CP_SW_GR, CP_GR_PED, CP_SW_PED, CP_MAN_16, CP_MAN_4 };

static void toggle_coupler(int idx)
{
    if (idx < 0 || idx >= 5) return;
    record_undo();
    cur_couplers ^= COUPLER_BITS[idx];
    publish_registration();
    mark_dirty();
}

static void toggle_step(int pat, int step)
{
    if (pat < 0 || pat >= PULSE_PATTERNS || step < 0 || step >= PULSE_STEPS) return;
    record_undo();
    if (pat_steps[pat][step]) {
        pat_mem[pat][step] = pat_steps[pat][step];
        pat_steps[pat][step] = 0;
    } else {
        pat_steps[pat][step] = pat_mem[pat][step] ? pat_mem[pat][step] : 1;
    }
    publish_pattern(pat);
    mark_dirty();
}

static void set_input_mode_ui(int m)
{
    input_mode = m ? 1 : 0;
    set_vibe_param(P_IN_MODE, (float)input_mode);
    if (input_requested) {
        vibe_input_mode(0, input_mode ? VIBE_IN_MIC : VIBE_IN_LINE);
        vibe_input_mode(1, input_mode ? VIBE_IN_MIC : VIBE_IN_LINE);
    }
}

static void bump_param(int p, float turns)
{
    const vibe_param *d = &PARAMS[p];
    float step = param_step_for(p);
    float v0 = vibe_param_get(p);
    float v = v0 + turns * step;
    if (v < d->min) v = d->min;
    if (v > d->max) v = d->max;
    if (d->steps > 1) v = (float)(int)(v + 0.5f);
    if (v != v0) {
        if (!dirty_frames) record_undo();
        set_vibe_param(p, v);
        mark_dirty();
    }
}

static void open_value_modal(int p)
{
    modal_param = p;
    modal = MODAL_VALUE;
    value_drag = 0;
}

static void reset_tone_values(void)
{
    record_undo();
    set_vibe_param(P_BRILLIANCE, PARAMS[P_BRILLIANCE].def);
    set_vibe_param(P_ATTACK, PARAMS[P_ATTACK].def);
    set_vibe_param(P_RELEASE, PARAMS[P_RELEASE].def);
    set_vibe_param(P_TUNE, PARAMS[P_TUNE].def);
    mark_dirty();
}

static void reset_room_values(void)
{
    record_undo();
    set_vibe_param(P_SPACE, 5.0f);
    set_vibe_param(P_ROOM_MIX, PARAMS[P_ROOM_MIX].def);
    set_vibe_param(P_DECAY, PARAMS[P_DECAY].def);
    set_vibe_param(P_PREDELAY, PARAMS[P_PREDELAY].def);
    mark_dirty();
}

static void apply_tone_preset(int idx)
{
    static const uint8_t br[4] = { 25, 60, 90, 78 };
    static const uint8_t at[4] = { 130, 100, 75, 150 };
    static const uint8_t rl[4] = { 140, 100, 80, 170 };
    static const uint8_t ch[4] = { 80, 100, 110, 127 };
    if (idx < 0 || idx >= 4) return;
    record_undo();
    set_vibe_param(P_BRILLIANCE, (float)br[idx]);
    set_vibe_param(P_ATTACK, (float)at[idx]);
    set_vibe_param(P_RELEASE, (float)rl[idx]);
    set_vibe_param(P_CHIFF, (float)ch[idx]);
    mark_dirty();
}

static int slot_count(void) { return NREGISTRATION + 8; }

static void slot_label(int idx, char *out)
{
    char *w = out;
    if (idx < NREGISTRATION) {
        char b[4];
        b[0] = (char)('0' + (idx + 1) / 10);
        b[1] = (char)('0' + (idx + 1) % 10);
        b[2] = ' ';
        b[3] = 0;
        sapp(&w, b);
        const char *s = REGISTRATIONS[idx].name;
        while (*s && w - out < 31) {
            char c = *s++;
            if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
            *w++ = c;
        }
        *w = 0;
    } else {
        int s = idx - NREGISTRATION;
        char b[8];
        b[0] = 'U';
        b[1] = (char)('0' + (s + 1));
        b[2] = ' ';
        b[3] = 0;
        sapp(&w, b);
        sapp(&w, slot_used[s] ? "SAVED" : "EMPTY");
    }
}

static void load_slot(int idx)
{
    if (idx < 0 || idx >= slot_count()) return;
    if (idx < NREGISTRATION) {
        record_undo();
        apply_preset(idx);
        set_toast("PRESET LOADED");
        return;
    }
    int s = idx - NREGISTRATION;
    char nm[16];
    slot_name(s, nm);
    if (!slot_used[s]) { set_toast("SLOT IS EMPTY"); return; }
    record_undo();
    if (load_store(nm, 1)) set_toast("SLOT LOADED");
    else set_toast("LOAD FAILED");
}

static void save_slot(int idx)
{
    if (idx < NREGISTRATION || idx >= slot_count()) { set_toast("SELECT USER SLOT"); return; }
    int s = idx - NREGISTRATION;
    char nm[16];
    slot_name(s, nm);
    save_store(nm);
    slot_used[s] = 1;
    set_toast("SLOT SAVED");
}

static void delete_slot(int idx)
{
    if (idx < NREGISTRATION || idx >= slot_count()) { set_toast("SELECT USER SLOT"); return; }
    int s = idx - NREGISTRATION;
    if (!slot_used[s]) { set_toast("SLOT IS EMPTY"); return; }
    char nm[16];
    slot_name(s, nm);
    vibe_store_delete(nm);
    slot_used[s] = 0;
    set_toast("SLOT DELETED");
}

/* ---- soft key actions -------------------------------------------------------------------------------------- */
static void soft_key(int k)
{
    if (modal == MODAL_VALUE) {
        if (k == 0) bump_param(modal_param, -1.0f);
        else if (k == 1) bump_param(modal_param, 1.0f);
        else if (k == 2) { record_undo(); set_vibe_param(modal_param, PARAMS[modal_param].def); mark_dirty(); }
        else if (k == 3) modal = MODAL_NONE;
        return;
    }
    if (modal == MODAL_PATTERN) {
        if (k == 5) modal = MODAL_NONE;
        return;
    }
    if (modal == MODAL_CONFIRM) {
        if (k == 0) modal = MODAL_NONE;
        else if (k == 1) {
            int s = save_page_sel - NREGISTRATION;
            delete_slot(save_page_sel);
            modal = MODAL_NONE;
            (void)s;
        }
        return;
    }
    switch (page) {
    case PG_SOUND:
        if (k == 0) { int pages = (DIV_COUNT[division] + 3) / 4; stop_page = (stop_page + pages - 1) % pages; }
        else if (k == 1) { int pages = (DIV_COUNT[division] + 3) / 4; stop_page = (stop_page + 1) % pages; }
        else if (k == 2) { record_undo(); apply_preset(cur_preset); set_toast("PRESET RESET"); }
        else if (k == 3 || k == 4) { open_page(PG_SAVE); }
        else if (k == 5) help = 1;
        break;
    case PG_TONE:
        if (k >= 0 && k < 4) apply_tone_preset(k);
        else if (k == 4) reset_tone_values();
        else if (k == 5) help = 1;
        break;
    case PG_ROOM:
        if (k == 0) bump_param(P_SPACE, -1.0f);
        else if (k == 1) bump_param(P_SPACE, 1.0f);
        else if (k == 2) { record_undo(); set_vibe_param(P_SPACE, 5.0f); mark_dirty(); }
        else if (k == 3) reset_room_values();
        else if (k == 5) help = 1;
        break;
    case PG_PULSE:
        if (k == 0) pulse_internal_on = 1;
        else if (k == 1) pulse_internal_on = 0;
        else if (k == 2) {
            record_undo();
            int p = pgeti(P_PATTERN); if (p < 0 || p >= PULSE_PATTERNS) p = 0;
            for (int s = 0; s < PULSE_STEPS; ++s) pat_steps[p][s] = 0;
            publish_pattern(p); mark_dirty(); set_toast("PATTERN CLEARED");
        } else if (k == 3) { modal = MODAL_PATTERN; }
        else if (k == 4) {
            record_undo();
            uint8_t defs[PULSE_PATTERNS][PULSE_STEPS];
            pulse_defaults(defs);
            int p = pgeti(P_PATTERN); if (p < 0 || p >= PULSE_PATTERNS) p = 0;
            for (int s = 0; s < PULSE_STEPS; ++s) {
                pat_steps[p][s] = defs[p][s];
                pat_mem[p][s] = defs[p][s] ? defs[p][s] : 1;
            }
            publish_pattern(p); mark_dirty(); set_toast("PATTERN RESET");
        } else if (k == 5) help = 1;
        break;
    case PG_INPUT:
        if (k == 0) { record_undo(); set_vibe_param(P_IN_ON, 1.0f); mark_dirty(); }
        else if (k == 1) { record_undo(); set_vibe_param(P_IN_ON, 0.0f); mark_dirty(); }
        else if (k == 2) { record_undo(); set_input_mode_ui(0); mark_dirty(); }
        else if (k == 3) { record_undo(); set_input_mode_ui(1); mark_dirty(); }
        else if (k == 5) help = 1;
        break;
    case PG_SAVE:
        if (k == 0) load_slot(save_page_sel);
        else if (k == 1) save_slot(save_page_sel);
        else if (k == 2) {
            if (save_page_sel >= NREGISTRATION && slot_used[save_page_sel - NREGISTRATION]) modal = MODAL_CONFIRM;
            else set_toast(save_page_sel < NREGISTRATION ? "SELECT USER SLOT" : "SLOT IS EMPTY");
        }
        else if (k == 3) {
            if (undo_valid) { struct ac_record tmp = undo_rec; restore_record(&tmp, 1); set_toast("UNDONE"); }
            else set_toast("NOTHING TO UNDO");
        }
        else if (k == 4) { if (save_page_sel >= SLOTS_PER_PAGE) save_page_sel -= SLOTS_PER_PAGE; }
        else if (k == 5) { if (save_page_sel + SLOTS_PER_PAGE < slot_count()) save_page_sel += SLOTS_PER_PAGE; }
        break;
    default: break;
    }
}

/* ---- four functions ---------------------------------------------------------------------------------------- */
void vibe_on_init(float sample_rate)
{
    int isr = (int)(sample_rate + 0.5f);
    ui_sr = sample_rate > 1000.0f ? sample_rate : 48000.0f;
    vibe_notes(VIBE_NOTES);
    vibe_params(PARAMS, P_COUNT);
    vibe_param_groups(GROUPS);
    vibe_param_help(P_SWELL, "Swell box level: the master expression of the organ");
    vibe_param_help(P_CHIFF, "Pipe speech transient on note attack");
    vibe_param_help(P_WIND, "Wind sag and breath variation under full chords");
    vibe_param_help(P_TREM, "Tremulant depth across all divisions");
    vibe_param_help(P_BRILLIANCE, "Tone brightness of the pipe mix");
    vibe_param_help(P_ATTACK, "Scale pipe attack time");
    vibe_param_help(P_RELEASE, "Scale pipe release time");
    vibe_param_help(P_TUNE, "Global tuning offset in cents");
    vibe_param_help(P_SPACE, "Room model: Temple to Astral");
    vibe_param_help(P_ROOM_MIX, "Wet room level");
    vibe_param_help(P_DECAY, "Room decay scale in percent");
    vibe_param_help(P_PREDELAY, "Room pre-delay in milliseconds");
    vibe_param_help(P_PULSE_TEMPO, "Clockwork pulse tempo when not following host transport");
    vibe_param_help(P_PULSE_LEVEL, "Clockwork pulse level");
    vibe_param_help(P_PULSE_TONE, "Clockwork pulse harmonic brightness");
    vibe_param_help(P_PULSE_SWING, "Swing delay on off-beat pulse steps");
    vibe_param_help(P_PATTERN, "Active clockwork pulse pattern");
    vibe_param_help(P_IN1, "IN 1 input gain");
    vibe_param_help(P_IN2, "IN 2 input gain");
    vibe_param_help(P_WINDLAYER, "Synthesized wind bed level; off by default");
    vibe_param_help(P_IN_SEND, "How much input goes to the room");
    vibe_param_help(P_IN_ON, "Input switch; requests host audio when turned on");
    vibe_param_help(P_IN_MODE, "Input mode: line or mic");
    vibe_param_help(P_MASTER, "Output level");
    vf_mode(VF_ON_HOLD);
    vf_clicks(1);
    {
        float sr = ui_sr;
        wet_duck_atk = vd_coef(0.006f, sr);
        wet_duck_rel = vd_coef(0.22f, sr);
        wet_duck_env = 0.0f;
        wet_duck_hold = 0;
        note_duck_trig = 0;
        glue_atk = vd_coef(0.020f, sr);
        glue_rel = vd_coef(0.160f, sr);
        glue_env = 0.0f;
        sub_k = 1.0f - vd_exp2(-6.2831853f * 115.0f / sr * 1.442695f);
        sub_lp_l = 0.0f;
        sub_lp_r = 0.0f;
    }
    intro_done = 0;
    intro_frames = 0;
    sustain_on = 0;
    for (int i = 0; i < 128; ++i) sustained_note[i] = 0;

    organ_init(&org, isr, 0xA57A1C47u);
    room_init(&rm, ROOM_ASTRAL, isr);
    pulse_init(&pulse, isr);
    wind_init(&wind, isr);

    uint8_t defs[PULSE_PATTERNS][PULSE_STEPS];
    pulse_defaults(defs);
    for (int p = 0; p < PULSE_PATTERNS; ++p)
        for (int s = 0; s < PULSE_STEPS; ++s) {
            pat_steps[p][s] = defs[p][s];
            pat_mem[p][s] = defs[p][s] ? defs[p][s] : 1;
        }
    publish_all_patterns();

    cur_preset = 0;
    cur_stops = REGISTRATIONS[0].stops;
    cur_couplers = REGISTRATIONS[0].couplers;
    reg_stops_v = cur_stops;
    reg_couplers_v = cur_couplers;
    reg_trim_v = REGISTRATIONS[0].gain_pct;
    reg_req = 1;
    organ_set_registration(&org, cur_stops, cur_couplers);
    organ_set_trim(&org, reg_trim_v);
    organ_set_pulse_tone(&org, pgeti(P_PULSE_TONE));
    organ_set_swell(&org, pgeti(P_SWELL));
    room_set_wet(&rm, pgeti(P_ROOM_MIX));
    room_set_decay(&rm, pgeti(P_DECAY));
    room_set_predelay(&rm, pgeti(P_PREDELAY));
#if AC_STAGE
    vibe_stage(stage_px, STAGE_W, STAGE_H, C_BG, 0);
#endif

    refresh_slots();
    input_mode = 0;
    save_page_sel = 0;
    load_store("current.cfg", 0);
}

static void set_sustain(int on)
{
    if (on) { sustain_on = 1; return; }
    if (!sustain_on) return;
    sustain_on = 0;
    for (int n = 0; n < 128; ++n) {
        if (sustained_note[n]) { sustained_note[n] = 0; queue_note(n, 0, 100); }
    }
}

static void vf_main_press(int fid)
{
    if (modal != MODAL_NONE || help) return;
    if (page == PG_SOUND) {
        if (fid >= 32 && fid < 36) {
            int idx = stop_page * 4 + (fid - 32);
            if (idx < DIV_COUNT[division]) toggle_stop(DIV_STOPS[division][idx]);
        } else if (fid >= 36 && fid < 41) {
            toggle_coupler(fid - 36);
        } else if (fid >= 41 && fid < 44) {
            division = fid - 41;
            stop_page = 0;
        }
    } else if (page == PG_ROOM) {
        if (fid >= 32 && fid < 38) bump_param(P_SPACE, (float)(fid - 32) - vibe_param_get(P_SPACE));
    } else if (page == PG_PULSE) {
        if (fid >= 32 && fid < 48) { int pat = pgeti(P_PATTERN); if (pat < 0 || pat >= PULSE_PATTERNS) pat = 0; toggle_step(pat, fid - 32); }
    } else if (page == PG_INPUT) {
        if (fid == 32) { record_undo(); set_vibe_param(P_IN_ON, vibe_param_get(P_IN_ON) >= 0.5f ? 0.0f : 1.0f); mark_dirty(); }
        else if (fid == 33) { record_undo(); set_input_mode_ui(0); mark_dirty(); }
        else if (fid == 34) { record_undo(); set_input_mode_ui(1); mark_dirty(); }
    } else if (page == PG_SAVE) {
        if (fid >= 32 && fid < 38) { int idx = (save_page_sel / SLOTS_PER_PAGE) * SLOTS_PER_PAGE + (fid - 32); if (idx < slot_count()) save_page_sel = idx; }
    }
}

static int handle_touch(const vibe_event *e);

void vibe_on_event(const vibe_event *e)
{
    if (!intro_done) {
        if (e->type == VIBE_EV_NOTE || e->type == VIBE_EV_ENCODER || e->type == VIBE_EV_BUTTON ||
            e->type == VIBE_EV_PAD || e->type == VIBE_EV_TOUCH || e->type == VIBE_EV_PEDAL ||
            (e->type == VIBE_EV_MIDI && (e->midi[0] & 0xF0) >= 0x80)) {
            intro_done = 1;
        }
    }
    if (e->type == VIBE_EV_TOUCH && !vf_active()) {
        if (handle_touch(e)) return;
    }
    int fid, vfr = vf_event(e, &fid);
    if (vfr == VF_PRESS) {
        if (fid >= VB_F1 && fid <= VB_F6) soft_key(fid - VB_F1);
        else if (modal == MODAL_VALUE) {
            if (fid == 64) bump_param(modal_param, -1.0f);
            else if (fid == 65) { record_undo(); set_vibe_param(modal_param, PARAMS[modal_param].def); mark_dirty(); }
            else if (fid == 66) bump_param(modal_param, 1.0f);
            else if (fid == 67) modal = MODAL_NONE;
        } else if (modal == MODAL_PATTERN) {
            if (fid >= 64 && fid < 72) {
                record_undo(); set_vibe_param(P_PATTERN, (float)(fid - 64)); mark_dirty(); modal = MODAL_NONE;
            }
        } else if (modal == MODAL_CONFIRM) {
            if (fid == 64) modal = MODAL_NONE;
            else if (fid == 65) { delete_slot(save_page_sel); modal = MODAL_NONE; }
        } else if (fid >= 32) vf_main_press(fid);
        return;
    }
    if (vfr != VF_NO) return;
    if (e->type == VIBE_EV_TOUCH) { handle_touch(e); return; }

    if (e->type == VIBE_EV_SAVE) {
        save_store("current.cfg");
        return;
    }
#if AC_STAGE
    if (e->type == VIBE_EV_STAGE) {
        int x = VIBE_STAGE_X(e), y = VIBE_STAGE_Y(e);
        int slab = -1;
        for (int i = 0; i < 4; ++i) {
            int sx = (i < 2) ? 26 : 610;
            int sy = 76 + (i & 1) * 60;
            if (x >= sx && x < sx + 196 && y >= sy && y < sy + 50) slab = i;
        }
        if (e->id == VIBE_STAGE_DOWN) {
            if (slab >= 0) { record_undo(); stage_drag_param = slab; stage_drag_x = x; stage_drag_value = vibe_param_get(PAGE_PARAM[page][slab]); return; }
            if (y >= 430) {
                if (x < 277) { record_undo(); apply_preset((cur_preset + 1) % NREGISTRATION); }
                else if (x < 555) { division = (division + 1) % 3; stop_page = 0; }
                else { int pat = (pgeti(P_PATTERN) + 1) % PULSE_PATTERNS; record_undo(); set_vibe_param(P_PATTERN, (float)pat); mark_dirty(); }
            }
        } else if (e->id == VIBE_STAGE_MOVE && stage_drag_param >= 0) {
            int pi = PAGE_PARAM[page][stage_drag_param];
            const vibe_param *d = &PARAMS[pi];
            float f = stage_drag_value + (float)(x - stage_drag_x) / 140.0f * (d->max - d->min);
            set_vibe_param(pi, f);
            mark_dirty();
        } else if (e->id == VIBE_STAGE_UP) {
            stage_drag_param = -1;
        } else if (e->id == VIBE_STAGE_WHEEL && slab >= 0) {
            bump_param(PAGE_PARAM[page][slab], e->value);
        }
        return;
    }
#endif
    if (e->type == VIBE_EV_NOTE) {
        int note = e->id & 127;
        if (e->down) {
            int vel = (int)(e->value * 127.0f + 0.5f);
            if (vel < 1) vel = 100;
            if (vel > 127) vel = 127;
            sustained_note[note] = 0;
            queue_note(note, 1, vel);
        } else if (sustain_on) sustained_note[note] = 1;
        else queue_note(note, 0, 100);
        return;
    }
    if (e->type == VIBE_EV_PEDAL) {
        if (e->id == VIBE_PEDAL_SWITCH) set_sustain(e->down ? 1 : 0);
        else if (e->id == VIBE_PEDAL_EXPR) { set_vibe_param(P_SWELL, e->value * 127.0f); mark_dirty(); }
        return;
    }
    if (e->type == VIBE_EV_MIDI) {
        int st = e->midi[0] & 0xF0;
        if (st == 0xB0) {
            int cc = e->midi[1], val = e->midi[2];
            if (cc == 64) set_sustain(val >= 64);
            else if (cc == 11) { set_vibe_param(P_SWELL, (float)val); mark_dirty(); }
            else if (cc == 1) { set_vibe_param(P_TREM, (float)val); mark_dirty(); }
        }
        return;
    }
    if (e->type == VIBE_EV_PARAM) {
        if (e->id == P_IN_ON && e->value >= 0.5f && !input_requested) {
            set_vibe_param(P_IN_ON, 1.0f);
        }
        return;
    }
    if (e->type == VIBE_EV_BUTTON && e->down) {
        if (e->id == VB_HOME) {
            if (help) help = 0;
            else { modal = MODAL_NONE; help = 1; }
            return;
        }
        if (e->id == VB_RETURN) {
            if (help) help = 0;
            else if (modal) modal = MODAL_NONE;
            else if (page != PG_SOUND) open_page(PG_SOUND);
            return;
        }
        if (e->id == VB_OCT_DOWN || e->id == VB_OCT_UP) {
            char rng[16], msg[24];
            char *w = msg;
            octave_range(rng);
            sapp(&w, "KEYS ");
            sapp(&w, rng);
            set_toast(msg);
            return;
        }
        if (e->id >= VB_K1 && e->id <= VB_K6) { open_page(e->id - VB_K1); return; }
        if (e->id >= VB_F1 && e->id <= VB_F6) { soft_key(e->id - VB_F1); return; }
        if (e->id == VB_PLAY) {
            const vibe_transport_info *tp = vibe_transport();
            if (!tp->has) pulse_internal_on = 1;
            return;
        }
        if (e->id == VB_STOP) {
            const vibe_transport_info *tp = vibe_transport();
            if (!tp->has) pulse_internal_on = 0;
            return;
        }
        return;
    }
    if (e->type == VIBE_EV_PAD) {
        if (!e->down || help) return;
        if (page == PG_PULSE && modal == MODAL_NONE) {
            int pat = pgeti(P_PATTERN); if (pat < 0 || pat >= PULSE_PATTERNS) pat = 0;
            toggle_step(pat, e->id & 15);
        } else if (modal == MODAL_NONE) {
            if (e->id < 8) {
                record_undo(); apply_preset(e->id); set_toast(REGISTRATIONS[e->id].name);
            } else {
                load_slot(NREGISTRATION + (e->id - 8));
            }
        }
        return;
    }
    if (e->type == VIBE_EV_ENCODER) {
        if (help) return;
        if (modal == MODAL_VALUE) {
            if (e->id == VE_1) bump_param(modal_param, e->value);
            return;
        }
        if (modal != MODAL_NONE) return;
        if (e->id <= VE_4) {
            bump_param(PAGE_PARAM[page][e->id], e->value);
            return;
        }
        if (e->id == VE_A) {
            if (page == PG_SOUND) {
                division = (division + (e->value > 0 ? 1 : 2)) % 3;
                stop_page = 0;
            } else if (page == PG_ROOM) {
                bump_param(P_SPACE, e->value);
            }
            return;
        }
        if (e->id == VE_B) {
            int dir = e->value > 0 ? 1 : (e->value < 0 ? -1 : 0);
            int np = (cur_preset + dir + NREGISTRATION) % NREGISTRATION;
            record_undo();
            apply_preset(np);
            return;
        }
        if (e->id == VE_DATA) {
            int dir = e->value > 0 ? 1 : (e->value < 0 ? -1 : 0);
            bump_param(P_PATTERN, (float)dir);
            return;
        }
        return;
    }
}

static int handle_touch(const vibe_event *e)
{
    int x = VIBE_TOUCH_X(e), y = VIBE_TOUCH_Y(e);
    if (help) { if (e->id == VIBE_TOUCH_DOWN) help = 0; return 1; }
    if (modal == MODAL_VALUE) {
        if (e->id == VIBE_TOUCH_DOWN && x >= MV_SLIDER_X && x < MV_SLIDER_X + MV_SLIDER_W &&
            y >= MV_SLIDER_Y - 12 && y < MV_SLIDER_Y + MV_SLIDER_H + 12) value_drag = 1;
        if (e->id == VIBE_TOUCH_UP) value_drag = 0;
        if ((e->id == VIBE_TOUCH_DOWN || e->id == VIBE_TOUCH_MOVE) && value_drag) {
            int p = modal_param;
            const vibe_param *d = &PARAMS[p];
            float f = (float)(x - MV_SLIDER_X) / (float)MV_SLIDER_W;
            if (f < 0.0f) f = 0.0f; if (f > 1.0f) f = 1.0f;
            float v = d->min + f * (d->max - d->min);
            if (d->steps > 1) v = (float)(int)(v + 0.5f);
            set_vibe_param(p, v);
            mark_dirty();
        }
        if (e->id == VIBE_TOUCH_DOWN) {
            if (x >= MV_MINUS_X && x < MV_MINUS_X + MV_MINUS_W && y >= MV_BTN_Y && y < MV_BTN_Y + MV_BTN_H)
                bump_param(modal_param, -1.0f);
            else if (x >= MV_PLUS_X && x < MV_PLUS_X + MV_PLUS_W && y >= MV_BTN_Y && y < MV_BTN_Y + MV_BTN_H)
                bump_param(modal_param, 1.0f);
            else if (x >= MV_RESET_X && x < MV_RESET_X + MV_RESET_W && y >= MV_BTN_Y && y < MV_BTN_Y + MV_BTN_H) {
                record_undo(); set_vibe_param(modal_param, PARAMS[modal_param].def); mark_dirty();
            } else if (x >= MV_DONE_X && x < MV_DONE_X + MV_DONE_W && y >= MV_DONE_Y && y < MV_DONE_Y + MV_DONE_H) {
                modal = MODAL_NONE;
            }
        }
        return 1;
    }
    if (modal == MODAL_PATTERN) {
        if (e->id == VIBE_TOUCH_DOWN) {
            int col = -1;
            if (x >= 40 && x < 230) col = 0;
            else if (x >= 244 && x < 434) col = 1;
            if (col >= 0 && y >= 110 && y < 270) {
                int r = (y - 110) / 40;
                if ((y - 110) % 40 < 34 && r >= 0 && r < 4) {
                    int val = r * 2 + col;
                    record_undo(); set_vibe_param(P_PATTERN, (float)val); mark_dirty(); modal = MODAL_NONE;
                }
            }
        }
        return 1;
    }
    if (modal == MODAL_CONFIRM) {
        if (e->id == VIBE_TOUCH_DOWN) {
            if (x >= 60 && x < 220 && y >= 200 && y < 250) modal = MODAL_NONE;
            else if (x >= 260 && x < 420 && y >= 200 && y < 250) { delete_slot(save_page_sel); modal = MODAL_NONE; }
        }
        return 1;
    }
    if (plate_drag_idx >= 0) {
        if (e->id == VIBE_TOUCH_MOVE) {
            int dx = x - plate_drag_x;
            if (!plate_drag_moved && (dx > 3 || dx < -3)) {
                plate_drag_moved = 1;
                if (!plate_drag_undo) { record_undo(); plate_drag_undo = 1; }
            }
            if (plate_drag_moved) {
                int pi = PAGE_PARAM[page][plate_drag_idx];
                const vibe_param *d = &PARAMS[pi];
                float f = plate_drag_value + ((float)dx / (float)VAL_W) * (d->max - d->min);
                set_vibe_param(pi, f);
                mark_dirty();
            }
            return 1;
        }
        if (e->id == VIBE_TOUCH_UP) {
            int idx = plate_drag_idx;
            int moved = plate_drag_moved;
            plate_drag_idx = -1;
            plate_drag_moved = 0;
            plate_drag_undo = 0;
            if (!moved) open_value_modal(PAGE_PARAM[page][idx]);
            return 1;
        }
        return e->id == VIBE_TOUCH_DOWN ? 1 : 0;
    }
    if (e->id != VIBE_TOUCH_DOWN) return 0;
    int t = tab_at(x, y);
    if (t >= 0) { open_page(t); return 1; }
    int pl = plate_at(x, y);
    if (pl >= 0) {
        plate_drag_idx = pl;
        plate_drag_x = x;
        plate_drag_value = vibe_param_get(PAGE_PARAM[page][pl]);
        plate_drag_moved = 0;
        plate_drag_undo = 0;
        return 1;
    }
    if (page == PG_SOUND) {
        int d = div_chip_at(x, y);
        if (d >= 0) { division = d; stop_page = 0; return 1; }
        int cp = coupler_at(x, y);
        if (cp >= 0) { toggle_coupler(cp); return 1; }
        int cell = stop_cell_at(x, y);
        if (cell >= 0) {
            int idx = stop_page * 4 + cell;
            if (idx < DIV_COUNT[division]) toggle_stop(DIV_STOPS[division][idx]);
            return 1;
        }
    } else if (page == PG_ROOM) {
        int cell = room_cell_at(x, y);
        if (cell >= 0) { bump_param(P_SPACE, (float)cell - vibe_param_get(P_SPACE)); return 1; }
    } else if (page == PG_PULSE) {
        int cell = step_cell_at(x, y);
        if (cell >= 0) {
            int pat = pgeti(P_PATTERN); if (pat < 0 || pat >= PULSE_PATTERNS) pat = 0;
            toggle_step(pat, cell);
            return 1;
        }
    } else if (page == PG_INPUT) {
        if (rect_at(&R_INPUT_SW, 1, x, y) >= 0) {
            record_undo();
            set_vibe_param(P_IN_ON, vibe_param_get(P_IN_ON) >= 0.5f ? 0.0f : 1.0f);
            mark_dirty();
            return 1;
        }
        if (rect_at(&R_INPUT_LINE, 1, x, y) >= 0) { record_undo(); set_input_mode_ui(0); mark_dirty(); return 1; }
        if (rect_at(&R_INPUT_MIC, 1, x, y) >= 0) { record_undo(); set_input_mode_ui(1); mark_dirty(); return 1; }
    } else if (page == PG_SAVE) {
        int cell = slot_cell_at(x, y);
        if (cell >= 0) {
            int idx = (save_page_sel / SLOTS_PER_PAGE) * SLOTS_PER_PAGE + cell;
            if (idx < slot_count()) save_page_sel = idx;
            return 1;
        }
    }
    return 0;
}

void vibe_on_audio(const float *in, float *out_l, float *out_r, int frames)
{
    int pos = 0;
    while (pos < frames) {
        if (ring_pos >= ring_len) {
            consume_notes();
            render_engine_block();
        }
        int avail = ring_len - ring_pos;
        int take = frames - pos;
        if (take > avail) take = avail;
        for (int k = 0; k < take; ++k) {
            out_l[pos + k] = ring_l[ring_pos + k];
            out_r[pos + k] = ring_r[ring_pos + k];
        }
        ring_pos += take;
        pos += take;
    }

    int input_on = vibe_param_get(P_IN_ON) >= 0.5f;
    const float *in1 = input_on ? in : 0;
    const float *in2 = input_on ? vibe_input(1) : 0;
    if (!input_on) iqr = iqw;             /* drop queued input send when switched off */
    float pk1 = 0.0f, pk2 = 0.0f;
    if (in1 || in2) {
        ui_in_present = 1;
        float g1 = vibe_param_get(P_IN1) / 127.0f;
        float g2 = vibe_param_get(P_IN2) / 127.0f;
        float master = vibe_param_get(P_MASTER);
        if (master < 0.0f) master = 0.0f; if (master > 1.0f) master = 1.0f;
        for (int i = 0; i < frames; ++i) {
            float s = 0.0f;
            if (in1) { float v = in1[i] * g1; s += v; float a = v < 0 ? -v : v; if (a > pk1) pk1 = a; }
            if (in2) { float v = in2[i] * g2; s += v; float a = v < 0 ? -v : v; if (a > pk2) pk2 = a; }
            s *= 0.7f;
            if (iqw - iqr < IQN) {
                int32_t si = (int32_t)(s * 32768.0f);
                iq_l[iqw & (IQN - 1)] = si;
                iq_r[iqw & (IQN - 1)] = si;
                iqw++;
            }
            float l = out_l[i] + s * master;
            float r = out_r[i] + s * master;
            if (l < -1.0f) l = -1.0f; if (l > 1.0f) l = 1.0f;
            if (r < -1.0f) r = -1.0f; if (r > 1.0f) r = 1.0f;
            out_l[i] = l; out_r[i] = r;
        }
    } else {
        ui_in_present = 0;
    }
    ui_in1_peak = pk1;
    ui_in2_peak = pk2;
}

/* ---- drawing ----------------------------------------------------------------------------------------------- */
static void capset(char *dst, const char *s)
{
    int i = 0;
    while (s[i] && i < 7) { dst[i] = s[i]; ++i; }
    dst[i] = 0;
}

static void soft_captions(char out[6][8])
{
    for (int i = 0; i < 6; ++i) out[i][0] = 0;
    if (modal == MODAL_VALUE) {
        capset(out[0], "-"); capset(out[1], "+");
        capset(out[2], "RESET"); capset(out[3], "DONE");
        return;
    }
    (void)0;
    if (modal == MODAL_PATTERN) { capset(out[5], "CLOSE"); return; }
    if (modal == MODAL_CONFIRM) { capset(out[0], "CANCEL"); capset(out[1], "DELETE"); return; }
    switch (page) {
    case PG_SOUND:
        capset(out[0], "PREV"); capset(out[1], "NEXT");
        capset(out[2], "RESET"); capset(out[3], "LOAD");
        capset(out[4], "SAVE"); capset(out[5], "HELP");
        break;
    case PG_TONE:
        capset(out[0], "DARK"); capset(out[1], "CLASSIC");
        capset(out[2], "BRIGHT"); capset(out[3], "AIR");
        capset(out[4], "RESET"); capset(out[5], "HELP");
        break;
    case PG_ROOM:
        capset(out[0], "ROOM-"); capset(out[1], "ROOM+");
        capset(out[2], "ASTRAL"); capset(out[3], "RESET");
        capset(out[5], "HELP");
        break;
    case PG_PULSE:
        capset(out[0], "PLAY"); capset(out[1], "STOP");
        capset(out[2], "CLEAR"); capset(out[3], "PATTERN");
        capset(out[4], "RESET"); capset(out[5], "HELP");
        break;
    case PG_INPUT:
        capset(out[0], "IN ON"); capset(out[1], "IN OFF");
        capset(out[2], "LINE"); capset(out[3], "MIC");
        capset(out[5], "HELP");
        break;
    case PG_SAVE:
        capset(out[0], "LOAD"); capset(out[1], "SAVE");
        capset(out[2], "DELETE"); capset(out[3], "UNDO");
        capset(out[4], "PREV"); capset(out[5], "NEXT");
        break;
    default: break;
    }
}

static void note_name(int midi, char *out)
{
    static const char *const NAMES[12] = { "C","C#","D","D#","E","F","F#","G","G#","A","A#","B" };
    if (midi < 0) midi = 0;
    char *w = out;
    int n = midi % 12; if (n < 0) n += 12;
    sapp(&w, NAMES[n]);
    int oct = midi / 12 - 1;
    if (oct < 0) { sapp(&w, "-"); oct = -oct; }
    char b[4];
    if (oct >= 10) { b[0] = (char)('0' + oct / 10); b[1] = (char)('0' + oct % 10); b[2] = 0; }
    else { b[0] = (char)('0' + oct); b[1] = 0; }
    sapp(&w, b);
}

static void octave_range(char *out)
{
    int oct = vibe_keys_octave_get();
    if (oct < 0) oct = 0;
    if (oct > 7) oct = 7;
    int lo = 36 + 12 * oct;
    int hi = lo + 24;
    if (hi > 127) hi = 127;
    char a[8], b[8];
    a[0] = 0; b[0] = 0;
    note_name(lo, a);
    note_name(hi, b);
    char *w = out;
    sapp(&w, a);
    sapp(&w, "-");
    sapp(&w, b);
}

static void stop_sub_label(int idx, char *out)
{
    const char *s = "PIPE";
    switch (STOPS[idx].footage) {
    case -24: s = "32' WOOD"; break;
    case -12: s = "16' PIPE"; break;
    case 0:   s = "8' PIPE"; break;
    case 12:  s = "4' PIPE"; break;
    case 19:  s = "2 2/3' MIXTURE"; break;
    case 24:  s = "2' PIPE"; break;
    case 26:  s = "1 3/5' PIPE"; break;
    case 31:  s = "1 1/3' MIXTURE"; break;
    case 36:  s = "1' PIPE"; break;
    case 43:  s = "2/3' MIXTURE"; break;
    default:  s = "PIPE"; break;
    }
    char *w = out;
    sapp(&w, s);
}

static void draw_plate(int i, int p)
{
    int x = val_x(i);
    const vibe_param *d = &PARAMS[p];
    float v = vibe_param_get(p);
    float t = (v - d->min) / (d->max - d->min);
    if (t < 0.0f) t = 0.0f; if (t > 1.0f) t = 1.0f;
    char buf[24];
    format_value(p, buf, sizeof buf);
    int dragging = plate_drag_idx == i;
    vg_round(x, VAL_Y, VAL_W, VAL_H, 4, dragging ? C_ON_BG : C_PANEL);
    vg_frame(x, VAL_Y, VAL_W, VAL_H, 1, dragging ? C_AMBER : C_RULE);
    vg_rect(x + 2, VAL_Y + 1, VAL_W - 4, 1, dragging ? C_AMBER : C_PANEL2);
    vg_text(d->name, x + 8, VAL_Y + 6, VG_SMALL, C_STEEL, VG_LEFT);
    vg_text(buf, x + 8, VAL_Y + 24, VG_BIG, C_IVORY, VG_LEFT);
    ui_gauge_bar(x + 8, VAL_Y + 55, VAL_W - 16, 8, t, C_AMBER);
}

static void draw_sound_content(void)
{
    static const uint32_t div_col[3] = { C_AMBER, C_ROSE, C_COOL };
    static const char *const CPL_LABELS[5] = { "SW>GR", "GR>PD", "SW>PD", "16'", "4'" };
    for (int i = 0; i < 3; ++i) {
        const struct ui_rect *r = &R_DIV[i];
        ui_btn(r->x, r->y, r->w, r->h, DIV_NAMES[i], division == i, div_col[i]);
    }
    for (int i = 0; i < 5; ++i) {
        const struct ui_rect *r = &R_CPL[i];
        int on = (cur_couplers & COUPLER_BITS[i]) ? 1 : 0;
        vg_round(r->x, r->y, r->w, r->h, 3, on ? C_ON_BG : C_PANEL);
        vg_frame(r->x, r->y, r->w, r->h, 1, on ? C_AMBER : C_RULE);
        vg_text(CPL_LABELS[i], r->x + r->w / 2, r->y + 6, VG_SMALL, on ? C_IVORY : C_STEEL, VG_CENTER);
    }
    int start = stop_page * 4;
    for (int k = 0; k < 4; ++k) {
        int idx = start + k;
        const struct ui_rect *r = &R_STOP[k];
        int valid = idx < DIV_COUNT[division];
        if (!valid) { ui_panel(r->x, r->y, r->w, r->h, 0); continue; }
        int stopi = DIV_STOPS[division][idx];
        int on = ((cur_stops >> stopi) & 1u) ? 1 : 0;
        char sub[24];
        stop_sub_label(stopi, sub);
        ui_drawstop(r->x, r->y, r->w, r->h, STOPS[stopi].name, sub, on, div_col[division]);
    }
    int pages = (DIV_COUNT[division] + 3) / 4;
    char pb[16];
    char *w = pb;
    sapp(&w, "PAGE ");
    char *q = vg_itoa(stop_page + 1, w); w += sint_len(q);
    sapp(&w, "/"); vg_itoa(pages, w);
    vg_text(pb, 466, 193, VG_SMALL, C_DIM, VG_RIGHT);
}

static void draw_tone_content(void)
{
    int px = 10, py = 82, pw = 284, ph = 118;
    ui_panel(px, py, pw, ph, 0);
    vg_text("PIPE RESPONSE", px + 10, py + 4, VG_SMALL, C_STEEL, VG_LEFT);
    int gx0 = px + 14, gx1 = px + pw - 14, gy0 = py + 22, gy1 = py + 100;
    for (int g = 0; g < 3; ++g) {
        int x = gx0 + (gx1 - gx0) * g / 2;
        vg_line((float)x, (float)gy0, (float)x, (float)gy1, 1.0f, C_RULE);
    }
    vg_line((float)gx0, (float)gy1, (float)gx1, (float)gy1, 1.0f, C_RULE);
    vg_text("100", gx0, gy1 + 2, VG_SMALL, C_DIM, VG_LEFT);
    vg_text("1K", (gx0 + gx1) / 2, gy1 + 2, VG_SMALL, C_DIM, VG_CENTER);
    vg_text("10K", gx1, gy1 + 2, VG_SMALL, C_DIM, VG_RIGHT);
    float kq = (float)org.tone_k / 32768.0f;
    if (kq < 0.08f) kq = 0.08f;
    if (kq > 0.97f) kq = 0.97f;
    float prevx = 0, prevy = 0;
    for (int i = 0; i <= 64; ++i) {
        float t = (float)i / 64.0f;
        float f = 100.0f * vd_exp2(6.643856f * t);
        float turns = f / ui_sr;
        float sn = vd_sin(turns), cs = vd_sin(turns + 0.25f);
        float a = 1.0f - kq;
        float d1 = 1.0f - a * cs;
        float den = d1 * d1 + (a * sn) * (a * sn);
        float mag = den > 1e-9f ? kq / vd_sqrt(den) : 1.0f;
        float g = mag * mag;
        if (g < 0.0f) g = 0.0f;
        if (g > 1.0f) g = 1.0f;
        float x = (float)gx0 + (float)(gx1 - gx0) * t;
        float y = (float)gy1 - (float)(gy1 - gy0) * g;
        vg_line(x, (float)gy1, x, y, 3.5f, C_ON_BG);
        if (i > 0) vg_line(prevx, prevy, x, y, 2.0f, C_AMBER);
        prevx = x; prevy = y;
    }
    int rx = 304, ry = 82, rw = 166, rh = 118;
    ui_panel(rx, ry, rw, rh, 0);
    vg_text("PIPE SPEECH", rx + 10, ry + 4, VG_SMALL, C_STEEL, VG_LEFT);
    float at = vibe_param_get(P_ATTACK);
    float rel = vibe_param_get(P_RELEASE);
    float ch = vibe_param_get(P_CHIFF);
    float tune = vibe_param_get(P_TUNE);
    int ax = rx + 12, baseY = ry + 74, topY = ry + 38, totalW = rw - 24;
    int aw = 8 + (int)(at * 0.16f);
    int rw2 = 8 + (int)(rel * 0.20f);
    int sus = totalW - aw - rw2;
    if (sus < 6) sus = 6;
    int x1 = ax + aw, x2 = ax + aw + sus, x3 = x2 + rw2;
    if (x3 > ax + totalW) x3 = ax + totalW;
    vg_line((float)ax, (float)baseY, (float)x1, (float)topY, 2.0f, C_AMBER);
    vg_line((float)x1, (float)topY, (float)x2, (float)topY, 2.0f, C_AMBER);
    int px0 = x2, py0 = topY;
    for (int k = 1; k <= 4; ++k) {
        int xx = x2 + (x3 - x2) * k / 4;
        float u = (float)k / 4.0f;
        int yy = baseY - (int)((float)(baseY - topY) * (1.0f - u) * (1.0f - u));
        vg_line((float)px0, (float)py0, (float)xx, (float)yy, 2.0f, C_AMBER);
        px0 = xx; py0 = yy;
    }
    int spikeH = 5 + (int)(ch * 0.07f);
    vg_line((float)x1, (float)(topY - spikeH), (float)x1, (float)(topY + 10), 2.0f, C_COOL);
    vg_circle((float)x1, (float)(topY - spikeH), 3.0f, C_COOL);
    vg_text("TUNE", ax, ry + 84, VG_SMALL, C_STEEL, VG_LEFT);
    char tb[16];
    char *tw = tb;
    if (tune >= 0) sapp(&tw, "+");
    vg_itoa((int)(tune + (tune >= 0 ? 0.5f : -0.5f)), tw);
    vg_text(tb, rx + rw - 10, ry + 84, VG_SMALL, C_IVORY, VG_RIGHT);
    float tt = (tune + 50.0f) / 100.0f;
    ui_gauge_bar(ax, ry + 100, totalW, 8, tt, C_COOL);
}

static void draw_room_content(void)
{
    int sel = pgeti(P_SPACE);
    int decay = pgeti(P_DECAY);
    for (int i = 0; i < 6; ++i) {
        const struct ui_rect *r = &R_ROOM[i];
        int on = i == sel;
        ui_panel(r->x, r->y, r->w, r->h, on);
        vg_text(ROOM_LABELS[i], r->x + 8, r->y + 8, VG_SMALL, on ? C_IVORY : C_STEEL, VG_LEFT);
        float sec = (float)ROOM_PRESETS[i].rt60_ms * (float)decay / 100000.0f;
        char sb[16];
        char *sw = sb;
        char *sq = vg_ftoa(sec, 1, sw);
        sw += sint_len(sq);
        sapp(&sw, "s");
        vg_text(sb, r->x + r->w - 8, r->y + 8, VG_SMALL, on ? C_AMBER : C_DIM, VG_RIGHT);
    }
    int px = 10, py = 154, pw = 460, ph = 48;
    ui_panel(px, py, pw, ph, 0);
    int pred = pgeti(P_PREDELAY);
    int mix = pgeti(P_ROOM_MIX);
    float rt_s = (float)ROOM_PRESETS[sel].rt60_ms * (float)decay / 100000.0f;
    char hb[32];
    char *hw = hb;
    sapp(&hw, "PREDELAY ");
    char *hq = vg_itoa(pred, hw); hw += sint_len(hq);
    sapp(&hw, " ms");
    vg_text(hb, px + 10, py + 3, VG_SMALL, C_STEEL, VG_LEFT);
    char rb[24];
    char *rw = rb;
    sapp(&rw, "RT60 ");
    char *rq = vg_ftoa(rt_s, 1, rw); rw += sint_len(rq);
    sapp(&rw, " s");
    vg_text(rb, px + pw - 10, py + 3, VG_SMALL, C_STEEL, VG_RIGHT);
    int x0 = px + 10, x1 = px + pw - 10, base = py + ph - 6;
    vg_line((float)x0, (float)base, (float)x1, (float)base, 1.0f, C_RULE);
    int pred_x = x0 + (x1 - x0) * (pred > 200 ? 200 : pred) / 300;
    vg_line((float)x0, (float)(py + 20), (float)pred_x, (float)(py + 20), 1.0f, C_AMBER);
    vg_line((float)pred_x, (float)(py + 17), (float)pred_x, (float)(py + 23), 1.0f, C_AMBER);
    vg_line((float)pred_x, (float)(py + 20), (float)pred_x, (float)base, 1.0f, C_DIM);
    for (int t = 0; t < ROOM_TAPS; ++t) {
        int ms = pred + EARLY_MS[t];
        if (ms > 300) continue;
        int ex = x0 + (x1 - x0) * ms / 300;
        int eh = 14 - t * 1;
        if (eh < 5) eh = 5;
        vg_line((float)ex, (float)base, (float)ex, (float)(base - eh), 2.0f, C_COOL);
    }
    float scale = (float)(mix > 0 ? mix : 0) / 127.0f;
    float k = 1.2f + 7.0f / (0.25f + rt_s * 0.5f);
    int prev_y = base;
    for (int i = 1; i <= 48; ++i) {
        float t = (float)i / 48.0f;
        int x = pred_x + (x1 - pred_x) * i / 48;
        float env = vd_exp2(-t * k * 1.442695f);
        int y = base - (int)((float)(ph - 22) * env * scale);
        if (y < py + 14) y = py + 14;
        vg_line((float)(x - (x1 - pred_x) / 48), (float)prev_y, (float)x, (float)y, 1.5f, C_DIM);
        prev_y = y;
    }
    prev_y = base;
    for (int i = 1; i <= 48; ++i) {
        float t = (float)i / 48.0f;
        int x = pred_x + (x1 - pred_x) * i / 48;
        float env = vd_exp2(-t * k * 2.4f * 1.442695f);
        int y = base - (int)((float)(ph - 22) * env * scale);
        if (y < py + 14) y = py + 14;
        vg_line((float)(x - (x1 - pred_x) / 48), (float)prev_y, (float)x, (float)y, 1.5f, C_AMBER);
        prev_y = y;
    }
}

static void draw_pulse_content(void)
{
    static const int DEG[8] = { 0, 2, 4, 7, 9, 12, 14, 16 };
    int pat = pgeti(P_PATTERN); if (pat < 0 || pat >= PULSE_PATTERNS) pat = 0;
    int cur = ui_step;
    int running = 0;
    const vibe_transport_info *tp = vibe_transport();
    if (tp->has) running = tp->playing ? 1 : 0;
    else running = pulse_internal_on ? 1 : 0;
    vg_text(PULSE_NAMES[pat], 12, 81, VG_BOLD, C_AMBER, VG_LEFT);
    int pw = vg_text_width(PULSE_NAMES[pat], VG_BOLD);
    int sx = 12 + pw + 16;
    vg_circle((float)(sx + 4), 87.0f, 4.0f, running ? C_AMBER : C_DIM);
    vg_text(running ? "PLAY" : "STOP", sx + 12, 81, VG_SMALL, running ? C_AMBER : C_STEEL, VG_LEFT);
    vg_text("REAL ORGAN VOICES", 468, 81, VG_SMALL, C_DIM, VG_RIGHT);
    for (int s = 0; s < 16; ++s) {
        const struct ui_rect *r = &R_STEP[s];
        uint8_t v = pat_steps[pat][s];
        int on = v != 0;
        int hit = running && cur == s;
        vg_round(r->x, r->y, r->w, r->h, 3, on ? (hit ? C_ON_BG : C_PANEL2) : C_PANEL);
        vg_frame(r->x, r->y, r->w, r->h, 1, hit ? C_IVORY : (on ? C_AMBER : C_RULE));
        char b[4];
        vg_itoa(s + 1, b);
        vg_text(b, r->x + 4, r->y + 3, VG_SMALL, C_DIM, VG_LEFT);
        if (on) {
            char nn[8];
            uint32_t col = C_AMBER;
            int barh = 18;
            int midi = 60;
            if (v == 1) {
                char *nw = nn;
                sapp(&nw, "CLK");
                col = C_IVORY;
                barh = 30 + ((s & 1) ? 5 : 0);
            } else if (v >= 2 && v <= 9) {
                midi = 48 + DEG[(v - 2) & 7];
                note_name(midi, nn);
                col = C_AMBER;
                barh = 8 + (midi - 36) * 26 / 36;
            } else {
                midi = 36 + DEG[(v - 10) & 7];
                note_name(midi, nn);
                col = C_COOL;
                barh = 8 + (midi - 36) * 26 / 36;
            }
            vg_text(nn, r->x + r->w / 2 - 3, r->y + 16, VG_SMALL, C_IVORY, VG_CENTER);
            int bx = r->x + r->w - 11, bw = (v >= 10) ? 5 : 4;
            vg_rect(bx, r->y + r->h - 5 - barh, bw, barh, col);
        }
    }
}

static void draw_input_content(void)
{
    int on = vibe_param_get(P_IN_ON) >= 0.5f;
    int live = on && ui_in_present;
    ui_panel(R_INPUT_SW.x, R_INPUT_SW.y, R_INPUT_SW.w, R_INPUT_SW.h, on);
    vg_text("INPUT", R_INPUT_SW.x + 14, R_INPUT_SW.y + 8, VG_MED, C_IVORY, VG_LEFT);
    vg_text("Use headphones to avoid feedback.", R_INPUT_SW.x + 14, R_INPUT_SW.y + 24, VG_SMALL, C_STEEL, VG_LEFT);
    const char *badge = !on ? "OFF" : (live ? "LIVE" : "WAITING");
    uint32_t bcol = !on ? C_STEEL : (live ? C_COOL : C_AMBER);
    vg_text(badge, 330, R_INPUT_SW.y + 14, VG_BOLD, bcol, VG_LEFT);
    vg_round(380, R_INPUT_SW.y + 11, 76, 22, 11, on ? C_AMBER : C_RULE);
    vg_circle((float)(on ? 442 : 394), (float)(R_INPUT_SW.y + 22), 8.0f, on ? C_BG : C_STEEL);
    ui_btn(R_INPUT_LINE.x, R_INPUT_LINE.y, R_INPUT_LINE.w, R_INPUT_LINE.h, INMODE_CHOICES[0], input_mode == 0, C_AMBER);
    ui_btn(R_INPUT_MIC.x, R_INPUT_MIC.y, R_INPUT_MIC.w, R_INPUT_MIC.h, INMODE_CHOICES[1], input_mode == 1, C_ROSE);
    if (!on) {
        vg_text("Press INPUT ON. Browser asks for mic.", 240, 172, VG_SMALL, C_STEEL, VG_CENTER);
        vg_text("Mic into IN 1. Use headphones to avoid feedback.", 240, 188, VG_SMALL, C_DIM, VG_CENTER);
        return;
    }
    if (!ui_in_present) {
        vg_text("WAITING FOR INPUT", 240, 172, VG_BOLD, C_AMBER, VG_CENTER);
        vg_text("Allow audio in the browser or host.", 240, 190, VG_SMALL, C_STEEL, VG_CENTER);
        return;
    }
    static float m1, m2;
    float p1 = ui_in1_peak, p2 = ui_in2_peak;
    if (p1 > m1) m1 = p1; else m1 *= 0.86f;
    if (p2 > m2) m2 = p2; else m2 *= 0.86f;
    const char *nm[2] = { "IN 1", "IN 2" };
    float ms[2] = { m1, m2 };
    for (int i = 0; i < 2; ++i) {
        float p = ms[i];
        float t = 0.0f;
        if (p > 0.0005f) {
            float db = 20.0f * vd_log2(p) / 6.0206f;
            t = (db + 60.0f) / 60.0f;
        }
        if (t < 0.0f) t = 0.0f; if (t > 1.0f) t = 1.0f;
        vg_text(nm[i], 14, 172 + i * 16, VG_SMALL, C_STEEL, VG_LEFT);
        ui_gauge_bar(70, 176 + i * 16, 390, 8, t, t > 0.9f ? C_ROSE : C_AMBER);
        for (int k = 1; k < 4; ++k) vg_rect(70 + 390 * k / 4, 174 + i * 16, 1, 3, C_RULE);
    }
}

static void fit_label(char *lab, int font, int maxw)
{
    int n = sint_len(lab);
    if (vg_text_width(lab, font) <= maxw) return;
    int dots = vg_text_width("..", font);
    while (n > 0) {
        lab[n] = 0;
        if (vg_text_width(lab, font) <= maxw - dots) {
            lab[n] = '.';
            lab[n + 1] = '.';
            lab[n + 2] = 0;
            return;
        }
        --n;
    }
}

static void draw_save_content(void)
{
    int n = slot_count();
    int base = (save_page_sel / SLOTS_PER_PAGE) * SLOTS_PER_PAGE;
    for (int k = 0; k < SLOTS_PER_PAGE; ++k) {
        int idx = base + k;
        if (idx >= n) continue;
        const struct ui_rect *r = &R_SLOT[k];
        int sel = idx == save_page_sel;
        ui_panel(r->x, r->y, r->w, r->h, sel);
        char lab[40];
        slot_label(idx, lab);
        const char *tag = idx < NREGISTRATION ? "FAC" : "USR";
        int tagw = vg_text_width(tag, VG_SMALL);
        fit_label(lab, VG_MED, r->w - 10 - 8 - tagw - 6);
        vg_text(lab, r->x + 10, r->y + 8, VG_MED, sel ? C_IVORY : C_STEEL, VG_LEFT);
        vg_text(tag, r->x + r->w - 8, r->y + 10, VG_SMALL,
                idx < NREGISTRATION ? C_AMBER : C_COOL, VG_RIGHT);
    }
    char pb[16];
    char *w = pb; sapp(&w, "PAGE ");
    char *q = vg_itoa(base / SLOTS_PER_PAGE + 1, w); w += sint_len(q);
    sapp(&w, "/");
    vg_itoa((n + SLOTS_PER_PAGE - 1) / SLOTS_PER_PAGE, w);
    vg_text(pb, 466, 176, VG_SMALL, C_DIM, VG_RIGHT);
}

static void draw_modal_value(void)
{
    const vibe_param *d = &PARAMS[modal_param];
    float v = vibe_param_get(modal_param);
    float t = (v - d->min) / (d->max - d->min);
    if (t < 0.0f) t = 0.0f; if (t > 1.0f) t = 1.0f;
    vg_rect_a(0, 40, 480, 242, 0x000000, 0.62f);
    vg_round(MV_PANEL_X, MV_PANEL_Y, MV_PANEL_W, MV_PANEL_H, 6, C_PANEL);
    vg_frame(MV_PANEL_X, MV_PANEL_Y, MV_PANEL_W, MV_PANEL_H, 1, C_RULE);
    vg_text(d->name, 50, 64, VG_MED, C_STEEL, VG_LEFT);
    char buf[24];
    format_value(modal_param, buf, sizeof buf);
    vg_text(buf, 240, 84, VG_BIG, C_IVORY, VG_CENTER);
    vg_round(MV_SLIDER_X, MV_SLIDER_Y, MV_SLIDER_W, MV_SLIDER_H, 6, C_RULE);
    int tw = (int)(MV_SLIDER_W * t);
    vg_round(MV_SLIDER_X, MV_SLIDER_Y, tw > 8 ? tw : 8, MV_SLIDER_H, 6, C_AMBER);
    vg_text("-", 95, 200, VG_BIG, C_IVORY, VG_CENTER);
    vg_text("+", 385, 200, VG_BIG, C_IVORY, VG_CENTER);
    vg_text("RESET", 240, 204, VG_MED, C_STEEL, VG_CENTER);
    vg_round(MV_DONE_X, MV_DONE_Y, MV_DONE_W, MV_DONE_H, 4, C_PANEL2);
    vg_frame(MV_DONE_X, MV_DONE_Y, MV_DONE_W, MV_DONE_H, 1, C_RULE);
    vg_text("DONE", 240, 242, VG_SMALL, C_IVORY, VG_CENTER);
}

static void draw_modal_pattern(void)
{
    int cur = pgeti(P_PATTERN);
    vg_rect_a(0, 40, 480, 242, 0x000000, 0.62f);
    vg_round(30, 60, 420, 220, 6, C_PANEL);
    vg_frame(30, 60, 420, 220, 1, C_RULE);
    vg_text("PATTERN", 50, 72, VG_BIG, C_IVORY, VG_LEFT);
    for (int i = 0; i < 8; ++i) {
        int col = i & 1, row = i >> 1;
        int cx = 40 + col * 204, cy = 110 + row * 40;
        int sel = i == cur;
        vg_round(cx, cy, 190, 34, 4, sel ? 0x2B2418 : C_PANEL2);
        vg_frame(cx, cy, 190, 34, 1, sel ? C_AMBER : C_RULE);
        vg_text(PULSE_NAMES[i], cx + 12, cy + 8, VG_MED, sel ? C_IVORY : C_STEEL, VG_LEFT);
    }
}

static void draw_modal_confirm(void)
{
    vg_rect_a(0, 40, 480, 242, 0x000000, 0.62f);
    vg_round(50, 110, 380, 140, 6, C_PANEL);
    vg_frame(50, 110, 380, 140, 1, C_RULE);
    char lab[32];
    slot_label(save_page_sel, lab);
    char msg[40];
    char *w = msg; sapp(&w, "DELETE "); sapp(&w, lab); sapp(&w, "?");
    vg_text(msg, 70, 128, VG_BOLD, C_IVORY, VG_LEFT);
    vg_round(60, 200, 160, 40, 4, C_PANEL2);
    vg_text("CANCEL", 140, 210, VG_BOLD, C_IVORY, VG_CENTER);
    vg_round(260, 200, 160, 40, 4, C_ROSE);
    vg_text("DELETE", 340, 210, VG_BOLD, C_IVORY, VG_CENTER);
}

static void draw_intro(void)
{
    float t = (float)intro_frames / 40.0f;
    if (t > 1.0f) t = 1.0f;
    float e = t * t * (3.0f - 2.0f * t);
    vg_clear(C_BG);
    vg_rect(0, 214, 480, 106, C_PANEL);
    for (int i = 0; i < 36; ++i) {
        int sx = (i * 137 + 31) % 480, sy = (i * 71 + 13) % 200;
        vg_rect(sx, sy, 2, 2, (i % 5 == 0) ? C_STEEL : C_DIM);
    }
    float cx = 240.0f, cy = 118.0f, R = 14.0f + 62.0f * e;
    vg_circle(cx, cy, R + 12.0f, C_PANEL);
    vg_circle(cx, cy, R + 5.0f, C_RULE);
    vg_circle(cx, cy, R, C_PANEL2);
    vg_circle(cx, cy, R * 0.36f, C_PANEL);
    float rot = t * 1.2f;
    for (int k = 0; k < 12; ++k) {
        if ((float)k / 12.0f > e + 0.05f) break;
        float a = rot + (float)k / 12.0f;
        float a1 = a + 0.055f, a2 = a - 0.055f;
        float x0 = cx + vd_sin(a + 0.25f) * R * 0.34f, y0 = cy + vd_sin(a) * R * 0.34f;
        float x1 = cx + vd_sin(a1 + 0.25f) * (R - 5.0f), y1 = cy + vd_sin(a1) * (R - 5.0f);
        float x2 = cx + vd_sin(a2 + 0.25f) * (R - 5.0f), y2 = cy + vd_sin(a2) * (R - 5.0f);
        vg_tri(x0, y0, x1, y1, x2, y2, (k % 3 == 0) ? C_AMBER : ((k % 3 == 1) ? C_ROSE : C_COOL));
    }
    vg_circle(cx, cy, R * 0.22f, C_AMBER);
    vg_circle(cx, cy, R * 0.12f, C_BG);
    int bp = 24;
    for (int i = 0; i < 24; ++i) {
        int m = i < 12 ? i : 23 - i;
        float h = (58.0f + (float)m * 5.4f) * e;
        int px = 66 + i * 15;
        vg_round(px, 300 - (int)h, 11, (int)h, 3, C_PANEL2);
        vg_frame(px, 300 - (int)h, 11, (int)h, 1, C_RULE);
        if (h > 6.0f && (bp & 1)) vg_rect(px + 3, 300 - (int)h + 8, 5, (int)h - 14, (i % 3 == 0) ? C_COOL : C_AMBER);
        vg_circle((float)(px + 5), 300.0f - h, 4.0f, (bp & 1) ? C_AMBER : C_PANEL2);
        bp = (bp * 7 + i + 3) & 31;
    }
    if (e > 0.55f) {
        vg_rect_a(0, 232, 480, 78, C_BG, 0.55f);
        vg_text("ASTRAL CATHEDRAL", 240, 238, VG_MED | VG_X2, C_IVORY, VG_CENTER);
        vg_text("ADDITIVE CATHEDRAL ORGAN", 240, 276, VG_SMALL, C_STEEL, VG_CENTER);
        vg_text("VIBE FM MK1", 240, 292, VG_SMALL, C_DIM, VG_CENTER);
        vg_text(AC_VERSION, 466, 300, VG_SMALL, C_DIM, VG_RIGHT);
    }
}

void vibe_on_draw(uint16_t *fb)
{
    (void)fb;
    ui_frames++;
    if (!intro_done) {
        draw_intro();
        if (++intro_frames >= 40) intro_done = 1;
        return;
    }
    if (help) {
        int n = 0;
        const char *const *rows = help_rows(&n);
        vg_controls("ASTRAL CATHEDRAL", rows, n);
        return;
    }
    if (toast_frames > 0) toast_frames--;
    if (dirty) { if (--dirty_frames <= 0) { save_store("current.cfg"); dirty = 0; } }

    vg_clear(C_BG);
    const vibe_transport_info *tp = vibe_transport();
    int running = tp->has ? tp->playing : pulse_internal_on;

    /* header: brass rule, nameplate left, mini facade right-center, status lamp far right */
    int hdr_w = 0, title_w = 0;
    vg_rect(0, 0, 480, 2, C_RULE);
    vg_line(0.0f, 41.0f, 480.0f, 41.0f, 1.0f, C_RULE);
    {
        char line[64];
        char *w = line;
        sapp(&w, "DIV:");
        sapp(&w, DIV_NAMES[division]);
        sapp(&w, "  PAT:");
        int pat_i = pgeti(P_PATTERN); if (pat_i < 0) pat_i = 0; if (pat_i > 7) pat_i = 7;
        sapp(&w, PULSE_NAMES[pat_i]);
        {
            char rng[16];
            octave_range(rng);
            sapp(&w, "  KEYS:");
            sapp(&w, rng);
        }
        hdr_w = vg_text_width(line, VG_SMALL);
        vg_text(line, 10, 4, VG_SMALL, C_STEEL, VG_LEFT);
        title_w = vg_text_width(REGISTRATIONS[cur_preset].name, VG_BIG);
        vg_text(REGISTRATIONS[cur_preset].name, 10, 17, VG_BIG, C_IVORY, VG_LEFT);
    }
    {
        static float hdr_pk_l = 0.0f, hdr_pk_r = 0.0f;
        static int hdr_last_step = -1, pulse_flash = 0;
        float pk_l = ui_peak_l, pk_r = ui_peak_r;
        hdr_pk_l = pk_l > hdr_pk_l ? pk_l : hdr_pk_l * 0.80f;
        hdr_pk_r = pk_r > hdr_pk_r ? pk_r : hdr_pk_r * 0.80f;
        float hdr_pk = hdr_pk_l > hdr_pk_r ? hdr_pk_l : hdr_pk_r;
        int cur_step = ui_step;
        if (cur_step != hdr_last_step) {
            hdr_last_step = cur_step;
            if (running && cur_step >= 0 && cur_step < PULSE_STEPS) {
                int pat_i = pgeti(P_PATTERN);
                if (pat_i < 0) pat_i = 0;
                if (pat_i >= PULSE_PATTERNS) pat_i = PULSE_PATTERNS - 1;
                uint32_t word = cur_step < 8 ? pat_lo[pat_i] : pat_hi[pat_i];
                if (((word >> (4 * (cur_step & 7))) & 15u) != 0) pulse_flash = 6;
            }
        }
        int strong = (hdr_pk > 0.25f) || (pulse_flash > 0);
        if (pulse_flash > 0) pulse_flash--;
        uint32_t pmask = ui_pipe_mask;
        for (int i = 0; i < 16; ++i) {
            int x = 282 + i * 8;
            int dist = 2 * i - 15; if (dist < 0) dist = -dist;
            int hgt = 8 + ((15 - dist) * 18) / 14;
            float chp = i < 8 ? hdr_pk_l : hdr_pk_r;
            hgt += (int)(chp * 5.0f) + (strong ? 2 : 0);
            if (hgt > 35) hgt = 35;
            int top = 38 - hgt;
            int active = ((pmask >> i) & 1u) ? 1 : 0;
            uint32_t glow = (i % 3 == 0) ? C_ROSE : C_AMBER;
            vg_round(x, top, 6, hgt, 2, active ? glow : C_PANEL2);
            vg_frame(x, top, 6, hgt, 1, active ? C_AMBER : C_RULE);
            if (active) {
                vg_rect(x + 2, top + 2, strong ? 3 : 2, hgt - 4, C_IVORY);
                vg_circle((float)(x + 3), (float)top, strong ? 5.0f : 4.0f, strong ? C_IVORY : glow);
            } else {
                vg_rect(x + 2, top + 3, 2, 3, C_RULE);
            }
        }
        vg_circle(420.0f, 16.0f, 5.0f, running ? C_AMBER : C_DIM);
        vg_text(tp->has ? "HOST" : "SEQ", 430, 4, VG_SMALL, C_STEEL, VG_LEFT);
        vg_text(running ? "PLAY" : "STOP", 430, 18, VG_SMALL, running ? C_AMBER : C_DIM, VG_LEFT);
    }
    if (toast_frames > 0) {
        int tw = vg_text_width(toast, VG_SMALL) + 20;
        if (tw > 160) tw = 160;
        int lo = 10 + (hdr_w > title_w ? hdr_w : title_w) + 8;
        if (lo > 150) lo = 150;
        int hi = 280;
        int tx;
        if (lo + tw <= hi) tx = lo + (hi - lo - tw) / 2;
        else tx = (lo + hi - tw) / 2;
        ui_panel(tx, 8, tw, 24, 1);
        vg_text(toast, tx + tw / 2, 13, VG_SMALL, C_IVORY, VG_CENTER);
    }

    /* engraved brass nameplate strip */
    vg_round(10, TAB_Y, 460, TAB_H, 3, C_PANEL);
    vg_frame(10, TAB_Y, 460, TAB_H, 1, C_RULE);
    for (int i = 0; i < PG_COUNT; ++i) {
        const struct ui_rect *r = &R_TAB[i];
        if (page == i) {
            vg_round(r->x + 1, r->y + 1, r->w - 2, r->h - 2, 2, C_ON_BG);
            vg_rect(r->x + 3, r->y + r->h - 4, r->w - 6, 3, C_AMBER);
        }
        if (i > 0) vg_line((float)r->x, (float)(r->y + 4), (float)r->x, (float)(r->y + r->h - 4), 1.0f, C_RULE);
        vg_text(SEC_NAMES[i], r->x + r->w / 2, r->y + 8, VG_BOLD, page == i ? C_IVORY : C_STEEL, VG_CENTER);
    }

    switch (page) {
    case PG_SOUND: draw_sound_content(); break;
    case PG_TONE: draw_tone_content(); break;
    case PG_ROOM: draw_room_content(); break;
    case PG_PULSE: draw_pulse_content(); break;
    case PG_INPUT: draw_input_content(); break;
    case PG_SAVE: draw_save_content(); break;
    default: break;
    }

    /* bottom value plates with direct drag and tap */
    for (int i = 0; i < 4; ++i) draw_plate(i, PAGE_PARAM[page][i]);

    /* toe-stud walnut soft-key strip */
    char caps[6][8];
    soft_captions(caps);
    vg_rect(0, 282, 480, 38, C_PANEL);
    vg_line(0.0f, 282.0f, 480.0f, 282.0f, 1.0f, C_AMBER);
    for (int i = 0; i < 6; ++i) {
        int x = i * 80;
        if (i > 0) vg_line((float)x, 286.0f, (float)x, 316.0f, 1.0f, C_RULE);
        vg_circle((float)(x + 8), 310.0f, 2.0f, C_RULE);
        if (caps[i][0]) vg_text(caps[i], x + 40, 294, VG_BOLD, C_IVORY, VG_CENTER);
        vibe_label(VB_F1 + i, caps[i]);
    }

    if (modal == MODAL_VALUE) draw_modal_value();
    else if (modal == MODAL_PATTERN) draw_modal_pattern();
    else if (modal == MODAL_CONFIRM) draw_modal_confirm();

    for (int i = 0; i < 4; ++i) {
        int p = PAGE_PARAM[page][i];
        const vibe_param *d = &PARAMS[p];
        float t = (vibe_param_get(p) - d->min) / (d->max - d->min);
        if (t < 0.0f) t = 0.0f; if (t > 1.0f) t = 1.0f;
        vibe_led_ring(VE_1 + i, t, 0);
    }

    /* hardware LED feedback */
    {
        for (int i = 0; i < PG_COUNT; ++i) {
            vibe_label(VB_K1 + i, SEC_NAMES[i]);
            vibe_led_button(VB_K1 + i, C_AMBER, page == i ? 1.0f : 0.12f);
        }
        for (int i = 0; i < 6; ++i) {
            float lv = caps[i][0] ? 0.32f : 0.0f;
            if (modal == MODAL_VALUE && i < 4) lv = 0.8f;
            if (page == PG_PULSE && modal == MODAL_NONE) {
                if (i == 0) lv = running ? 1.0f : 0.25f;
                if (i == 1) lv = running ? 0.1f : 0.8f;
            }
            if (page == PG_INPUT && modal == MODAL_NONE) {
                int on = vibe_param_get(P_IN_ON) >= 0.5f;
                if (i == 0) lv = on ? 1.0f : 0.2f;
                if (i == 1) lv = on ? 0.1f : 0.8f;
                if (i == 2) lv = input_mode == 0 ? 0.9f : 0.15f;
                if (i == 3) lv = input_mode == 1 ? 0.9f : 0.15f;
            }
            vibe_led_button(VB_F1 + i, C_AMBER, lv);
        }
        vibe_led_button(VB_PLAY, C_AMBER, running ? 1.0f : 0.12f);
        vibe_led_button(VB_STOP, C_ROSE, running ? 0.12f : 0.7f);
        if (page == PG_PULSE) {
            int pat = pgeti(P_PATTERN); if (pat < 0 || pat >= PULSE_PATTERNS) pat = 0;
            for (int k = 0; k < 16; ++k) {
                int on = pat_steps[pat][k] != 0;
                int hit = running && ui_step == k;
                vibe_led_pad(k, hit ? C_IVORY : C_AMBER, hit ? 1.0f : (on ? 0.65f : 0.05f));
            }
        } else {
            for (int k = 0; k < 16; ++k) {
                int lv = 0; uint32_t col = C_AMBER;
                if (k < 8) lv = (k == cur_preset) ? 95 : (k < NREGISTRATION ? 20 : 0);
                else { int s = k - 8; lv = slot_used[s] ? 55 : 0; col = C_COOL; if (s == save_page_sel - NREGISTRATION) lv = 95; }
                vibe_led_pad(k, col, lv / 100.0f);
            }
        }
    }

    /* FOCUS walk order: tabs, values, page controls, soft keys; sheets get their own controls */
    if (modal == MODAL_NONE) {
        vf_begin();
        for (int i = 0; i < PG_COUNT; ++i) vf_key(VB_K1 + i, R_TAB[i].x, R_TAB[i].y, R_TAB[i].w, R_TAB[i].h);
        for (int i = 0; i < 4; ++i) vf_encoder(VE_1 + i, R_PLATE[i].x, R_PLATE[i].y, R_PLATE[i].w, R_PLATE[i].h);
        if (page == PG_SOUND) {
            for (int k = 0; k < 4; ++k) if (stop_page * 4 + k < DIV_COUNT[division])
                vf_button(32 + k, R_STOP[k].x, R_STOP[k].y, R_STOP[k].w, R_STOP[k].h);
            for (int k = 0; k < 3; ++k) vf_button(41 + k, R_DIV[k].x, R_DIV[k].y, R_DIV[k].w, R_DIV[k].h);
            for (int k = 0; k < 5; ++k) vf_button(36 + k, R_CPL[k].x, R_CPL[k].y, R_CPL[k].w, R_CPL[k].h);
        } else if (page == PG_ROOM) {
            for (int k = 0; k < 6; ++k) vf_button(32 + k, R_ROOM[k].x, R_ROOM[k].y, R_ROOM[k].w, R_ROOM[k].h);
        } else if (page == PG_PULSE) {
            for (int k = 0; k < 16; ++k) vf_button(32 + k, R_STEP[k].x, R_STEP[k].y, R_STEP[k].w, R_STEP[k].h);
        } else if (page == PG_INPUT) {
            vf_button(32, R_INPUT_SW.x, R_INPUT_SW.y, R_INPUT_SW.w, R_INPUT_SW.h);
            vf_button(33, R_INPUT_LINE.x, R_INPUT_LINE.y, R_INPUT_LINE.w, R_INPUT_LINE.h);
            vf_button(34, R_INPUT_MIC.x, R_INPUT_MIC.y, R_INPUT_MIC.w, R_INPUT_MIC.h);
        } else if (page == PG_SAVE) {
            for (int k = 0; k < SLOTS_PER_PAGE; ++k) vf_button(32 + k, R_SLOT[k].x, R_SLOT[k].y, R_SLOT[k].w, R_SLOT[k].h);
        }
        for (int i = 0; i < 6; ++i) if (caps[i][0]) vf_key(VB_F1 + i, i * 80, 282, 80, 38);
        vf_end(C_AMBER);
    } else {
        vf_begin();
        if (modal == MODAL_VALUE) {
            vf_encoder(VE_1, MV_SLIDER_X, MV_SLIDER_Y - 12, MV_SLIDER_W, MV_SLIDER_H + 24);
            vf_button(64, MV_MINUS_X, MV_BTN_Y, MV_MINUS_W, MV_BTN_H);
            vf_button(65, MV_RESET_X, MV_BTN_Y, MV_RESET_W, MV_BTN_H);
            vf_button(66, MV_PLUS_X, MV_BTN_Y, MV_PLUS_W, MV_BTN_H);
            vf_button(67, MV_DONE_X, MV_DONE_Y, MV_DONE_W, MV_DONE_H);
        } else if (modal == MODAL_PATTERN) {
            for (int i = 0; i < 8; ++i)
                vf_button(64 + i, 40 + (i & 1) * 204, 110 + (i >> 1) * 40, 190, 34);
        } else if (modal == MODAL_CONFIRM) {
            vf_button(64, 60, 200, 160, 40);
            vf_button(65, 260, 200, 160, 40);
        }
        for (int i = 0; i < 6; ++i) if (caps[i][0]) vf_key(VB_F1 + i, i * 80, 282, 80, 38);
        vf_end(C_AMBER);
    }
}

#if AC_STAGE
/* ---- stage (832 x 468): optional large view; every function stays on the display ----------------------------- */
static float st_cos(float turns) { return vd_sin(turns + 0.25f); }

void vibe_on_stage(uint16_t *fb, int w, int h)
{
    (void)fb; (void)w; (void)h;
    stage_anim++;
    float anim = (float)stage_anim;
    float peak_l = ui_peak_l, peak_r = ui_peak_r;
    if (peak_l < 0.0f) peak_l = 0.0f; if (peak_l > 1.0f) peak_l = 1.0f;
    if (peak_r < 0.0f) peak_r = 0.0f; if (peak_r > 1.0f) peak_r = 1.0f;
    float peak = peak_l > peak_r ? peak_l : peak_r;
    int voices = ui_voices;
    uint32_t vmask = ui_voice_mask;
    int step = ui_step;
    float phase = ui_phase;
    if (phase < 0.0f) phase = 0.0f; if (phase > 1.0f) phase = 1.0f;

    vg_clear(C_BG);
    vg_rect(0, 236, STAGE_W, 232, 0x0D131D);
    vg_rect(0, 360, STAGE_W, 108, 0x090E16);

    /* star field */
    for (int i = 0; i < 96; ++i) {
        int sx = (i * 197 + 43) % STAGE_W;
        int sy = (i * 89 + 17) % 220;
        uint32_t col = (i % 7 == 0) ? C_STEEL : ((i % 5 == 0) ? C_DIM : 0x2E3A4C);
        if ((i + stage_anim / 18) % 11 == 0) col = C_AMBER;
        vg_rect(sx, sy, 2, 2, col);
    }

    /* rose window */
    {
        float cx = STAGE_W * 0.5f, cy = 142.0f, R = 68.0f;
        vg_circle(cx, cy, R + 12.0f, C_PANEL);
        vg_circle(cx, cy, R + 6.0f, C_RULE);
        vg_circle(cx, cy, R, 0x131B27);
        vg_circle(cx, cy, R * 0.36f, 0x0D141E);
        float rot = anim * 0.0016f;
        for (int k = 0; k < 12; ++k) {
            float a = rot + (float)k / 12.0f;
            float a1 = a + 0.012f, a2 = a - 0.012f;
            float x0 = cx + st_cos(a) * R * 0.34f, y0 = cy + vd_sin(a) * R * 0.34f;
            float x1 = cx + st_cos(a1) * (R - 5.0f), y1 = cy + vd_sin(a1) * (R - 5.0f);
            float x2 = cx + st_cos(a2) * (R - 5.0f), y2 = cy + vd_sin(a2) * (R - 5.0f);
            uint32_t pc = (k % 3 == 0) ? C_AMBER : ((k % 3 == 1) ? C_ROSE : C_COOL);
            vg_tri(x0, y0, x1, y1, x2, y2, pc);
            float tx = cx + st_cos(a) * (R * 0.72f), ty = cy + vd_sin(a) * (R * 0.72f);
            vg_circle(tx, ty, 4.0f + 3.0f * peak, (k % 2 == 0) ? C_IVORY : C_AMBER);
        }
        vg_circle(cx, cy, R * 0.22f + 3.0f * peak, C_AMBER);
        vg_circle(cx, cy, R * 0.12f, C_BG);
    }

    /* organ facade: 24 pipes, symmetrical */
    {
        float baseY = 392.0f;
        for (int i = 0; i < 24; ++i) {
            int m = i < 12 ? i : 23 - i;
            float hgt = 84.0f + (float)m * 7.4f + (float)((i * 5) % 3) * 9.0f;
            float px = 76.0f + (float)i * 28.4f;
            float top = baseY - hgt;
            uint32_t body = C_PANEL2, edge = C_RULE;
            vg_round((int)px, (int)top, 22, (int)hgt, 4, body);
            vg_frame((int)px, (int)top, 22, (int)hgt, 1, edge);
            vg_circle(px + 11.0f, top, 9.0f, C_PANEL);
            vg_frame((int)px + 1, (int)top + 8, 20, (int)(hgt - 12.0f), 1, C_RULE);
            int active = 0;
            if (voices > 0) {
                int vb = (m * 5 + (i >= 12 ? 3 : 0)) % 12;
                active = voices >= 12 ? 1 : ((vmask >> vb) & 1u) != 0;
            }
            if (active) {
                uint32_t glow = (i % 4 == 0) ? C_ROSE : ((i % 4 == 1) ? C_AMBER : ((i % 4 == 2) ? C_COOL : C_AMBER));
                float wob = 4.0f + 5.0f * vd_sin(anim * 0.013f + (float)i * 0.21f);
                vg_rect((int)(px + 7.0f), (int)(top + 14.0f), 8, (int)(hgt - 30.0f), glow);
                vg_circle(px + 11.0f, top - 2.0f, wob, glow);
            }
            vg_rect((int)(px + 2.0f), (int)(baseY - 12.0f), 18, 10, 0x080C12);
            if (i == 0 || i == 23) {
                vg_round((int)px - 3, (int)top + 8, 28, (int)hgt - 16, 3, C_PANEL2);
            }
        }
        vg_rect(60, 390, 712, 8, 0x101824);
        vg_rect(60, 390, 712, 2, C_RULE);
    }

    /* side level meters: left and right channels independently */
    for (int side = 0; side < 2; ++side) {
        int x = side ? STAGE_W - 22 : 10;
        float chp = side ? peak_r : peak_l;
        int segs = (int)(chp * 11.0f + 0.5f);
        for (int s = 0; s < 12; ++s) {
            vg_rect(x, 374 - s * 12, 12, 8, s < segs ? (s > 8 ? C_ROSE : C_AMBER) : C_RULE);
        }
    }

    /* clock ring */
    {
        float cx = STAGE_W * 0.5f, cy = 418.0f, R = 26.0f;
        vg_circle(cx, cy, R + 8.0f, C_PANEL);
        vg_circle(cx, cy, R + 4.0f, C_RULE);
        vg_circle(cx, cy, R, C_BG);
        for (int s = 0; s < 16; ++s) {
            float a = (float)s / 16.0f;
            float r0 = R - 7.0f, r1 = R - 1.0f;
            if (s == step) { r0 = R - 11.0f; r1 = R; }
            vg_line(cx + st_cos(a) * r0, cy + vd_sin(a) * r0, cx + st_cos(a) * r1, cy + vd_sin(a) * r1,
                    s == step ? 3.0f : 1.5f, s == step ? C_IVORY : C_DIM);
        }
        float hand = ((step < 0 ? 0.0f : (float)step) + phase) / 16.0f;
        vg_line(cx, cy, cx + st_cos(hand) * (R - 6.0f), cy + vd_sin(hand) * (R - 6.0f), 2.5f, C_AMBER);
        vg_circle(cx, cy, 3.0f, C_AMBER);
    }

    /* live value slabs: drag to change, wheel over a slab also works */
    for (int i = 0; i < 4; ++i) {
        int sx = (i < 2) ? 26 : 610;
        int sy = 76 + (i & 1) * 60;
        int p = PAGE_PARAM[page][i];
        const vibe_param *d = &PARAMS[p];
        float v = vibe_param_get(p);
        float t = (v - d->min) / (d->max - d->min);
        if (t < 0.0f) t = 0.0f; if (t > 1.0f) t = 1.0f;
        char buf[24];
        format_value(p, buf, sizeof buf);
        vg_round(sx, sy, 196, 50, 6, C_PANEL);
        vg_frame(sx, sy, 196, 50, 1, stage_drag_param == i ? C_AMBER : C_RULE);
        vg_text(d->name, sx + 12, sy + 8, VG_SMALL, C_STEEL, VG_LEFT);
        vg_text(buf, sx + 12, sy + 22, VG_BIG, C_IVORY, VG_LEFT);
        vg_rect(sx + 12, sy + 43, 172, 4, C_RULE);
        vg_rect(sx + 12, sy + 43, (int)(172.0f * t), 4, C_AMBER);
    }

    /* title and preset */
    vg_text("ASTRAL CATHEDRAL", 26, 16, VG_MED | VG_X2, C_IVORY, VG_LEFT);
    vg_text(REGISTRATIONS[cur_preset].name, STAGE_W - 26, 20, VG_BIG, C_AMBER, VG_RIGHT);

    /* bottom tap strip: PRESET, DIVISION, PATTERN */
    {
        char pn[24], dn[16], patn[16];
        char *w = pn; sapp(&w, "PRESET "); sapp(&w, REGISTRATIONS[cur_preset].name);
        w = dn; sapp(&w, "DIVISION "); sapp(&w, DIV_NAMES[division]);
        int pat = pgeti(P_PATTERN); if (pat < 0) pat = 0; if (pat > 7) pat = 7;
        w = patn; sapp(&w, "PATTERN "); sapp(&w, PULSE_NAMES[pat]);
        const char *labs[3] = { pn, dn, patn };
        for (int i = 0; i < 3; ++i) {
            int x0 = i * 277 + (i == 0 ? 10 : 0);
            int x1 = (i + 1) * 277 - (i == 2 ? 10 : 0);
            vg_round(x0, 432, x1 - x0, 30, 5, C_PANEL);
            vg_frame(x0, 432, x1 - x0, 30, 1, C_RULE);
            vg_text(labs[i], (x0 + x1) / 2, 440, VG_BOLD, C_IVORY, VG_CENTER);
        }
    }
}
#endif
