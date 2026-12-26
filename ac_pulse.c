/* Astral Cathedral: clockwork pulse sequencer emits note events for the organ engine. */
#include "ac_pulse.h"

const char *const PULSE_NAMES[PULSE_PATTERNS] = {
    "ASTRAL", "PIPE 8", "PIPE 16", "DOTTED", "ARP UP", "ARP DOWN", "PEDAL", "SPARSE"
};

/* 0 off, 1 clock note (G4/C5), 2..9 manual note (C3..E4), 10..15 bass note (C2..C3) */
static const uint8_t PULSE_PAT[PULSE_PATTERNS][PULSE_STEPS] = {
    { 14,0,4,6, 7,0,6,4, 13,0,3,5, 14,0,4,6 },
    { 1,0,1,0,1,0,1,0, 1,0,1,0,1,0,1,0 },
    { 1,0,1,1,1,0,1,1, 1,0,1,1,1,0,1,1 },
    { 1,0,0,1,0,0,1,0, 1,0,0,1,0,0,1,0 },
    { 2,0,4,0,5,0,7,0, 8,0,7,0,5,0,4,0 },
    { 8,0,7,0,5,0,4,0, 2,0,4,0,5,0,7,0 },
    { 2,0,2,1,2,0,2,0, 2,0,2,1,2,0,2,0 },
    { 0,0,2,0,0,0,0,0, 0,1,0,0,5,0,0,0 },
};

static const int PULSE_DEGREE[8] = { 0, 2, 4, 7, 9, 12, 14, 16 };

void pulse_init(struct pulse_state *p, int sample_rate)
{
    p->fs = sample_rate > 0 ? sample_rate : 48000;
    p->int_pos = 0.0f;
    p->int_step = -1;
    p->int_prev_on = 0;
    p->host_step = -1;
    p->host_prev_playing = 0;
    p->active_note = -1;
    p->gate_left = 0;
    p->was_running = 0;
    p->step_out = -1;
    p->phase_out = 0.0f;
}

void pulse_defaults(uint8_t out[PULSE_PATTERNS][PULSE_STEPS])
{
    for (int p = 0; p < PULSE_PATTERNS; ++p)
        for (int s = 0; s < PULSE_STEPS; ++s)
            out[p][s] = PULSE_PAT[p][s];
}

static int swung_step(double p, double sw, double *phase)
{
    if (p < 0.0) p = 0.0;
    double pair = p * 0.5;
    int m = (int)pair;
    double within = p - 2.0 * (double)m;
    int odd = within >= (1.0 + sw) ? 1 : 0;
    if (phase) {
        double q = within - (odd ? 1.0 + sw : 0.0);
        if (q < 0.0) q = 0.0;
        if (q > 1.0) q = 1.0;
        *phase = q;
    }
    return m * 2 + odd;
}

static void emit_ev(struct pulse_ev *out, int max_ev, int *n, int note, int on, int pedal, int accent)
{
    if (*n >= max_ev) return;
    struct pulse_ev *e = &out[(*n)++];
    e->note = (int8_t)note;
    e->on = (uint8_t)(on ? 1 : 0);
    e->pedal = (uint8_t)(pedal ? 1 : 0);
    e->accent = (uint8_t)accent;
}

int pulse_step_block(struct pulse_state *p, int frames,
                     const uint8_t *pat, float tempo,
                     int host_has, int host_playing, double host_beat, float host_bpm,
                     int internal_on, float swing,
                     struct pulse_ev *out, int max_ev)
{
    if (frames < 0) frames = 0;
    if (tempo < 20.0f) tempo = 20.0f;
    if (tempo > 300.0f) tempo = 300.0f;
    if (swing < 0.0f) swing = 0.0f;
    if (swing > 0.70f) swing = 0.70f;
    if (host_has && host_bpm <= 0.0f) host_bpm = tempo;
    double sw = (double)swing;
    int n = 0;

    int running = (host_has ? host_playing : internal_on) ? 1 : 0;
    if (!running && p->was_running) {
        if (p->active_note >= 0) {
            emit_ev(out, max_ev, &n, p->active_note, 0, 0, 0);
            p->active_note = -1;
            p->gate_left = 0;
        }
    }
    p->was_running = running;

    if (host_has) {
        if (!host_playing) {
            p->host_prev_playing = 0;
            p->host_step = -1;
        } else if (!p->host_prev_playing) {
            p->host_prev_playing = 1;
            p->host_step = -2;
        }
    } else {
        if (!internal_on) {
            p->int_prev_on = 0;
            p->int_step = -1;
            p->int_pos = 0.0f;
        } else if (!p->int_prev_on) {
            p->int_prev_on = 1;
            p->int_pos = 0.0f;
            p->int_step = -1;
        }
    }

    double host_sp = host_has && host_playing ? host_beat * 4.0 : 0.0;
    double host_inc = host_has && host_playing ? (double)host_bpm / 60.0 / (double)p->fs * 4.0 : 0.0;
    double int_inc = (double)tempo / 60.0 / (double)p->fs * 4.0;
    float gate_bpm = (host_has && host_playing) ? host_bpm : tempo;
    int step_frames = (int)((double)p->fs * 60.0 / ((double)gate_bpm * 4.0) + 0.5);
    if (step_frames < 1) step_frames = 1;

    for (int i = 0; i < frames; ++i) {
        int trig_step = -1;
        double ph = 0.0;
        if (host_has) {
            if (host_playing) {
                int cur = swung_step(host_sp, sw, &ph);
                if (cur != p->host_step) {
                    trig_step = cur & 15;
                    p->host_step = cur;
                }
                p->step_out = cur & 15;
                p->phase_out = (float)ph;
            } else {
                p->phase_out = 0.0f;
            }
        } else if (internal_on) {
            int cur = swung_step((double)p->int_pos, sw, &ph);
            if (cur != p->int_step) {
                trig_step = cur & 15;
                p->int_step = cur;
            }
            p->step_out = cur & 15;
            p->phase_out = (float)ph;
        } else {
            p->phase_out = 0.0f;
        }

        if (trig_step >= 0 && pat) {
            if (p->active_note >= 0) {
                emit_ev(out, max_ev, &n, p->active_note, 0, 0, 0);
                p->active_note = -1;
                p->gate_left = 0;
            }
            uint8_t v = pat[trig_step];
            if (v) {
                int note = -1, pedal = 0, gate_pct = 70, accent = 86;
                if (v == 1) {
                    note = (trig_step & 1) ? 72 : 67;
                    gate_pct = 45;
                    accent = 78;
                } else if (v >= 2 && v <= 9) {
                    note = 48 + PULSE_DEGREE[(v - 2) & 7];
                    gate_pct = 70;
                    accent = ((trig_step & 3) == 0) ? 104 : 86;
                } else if (v >= 10 && v <= 15) {
                    note = 36 + PULSE_DEGREE[(v - 10) & 7];
                    pedal = 1;
                    gate_pct = 85;
                    accent = 115;
                }
                if (note >= 0) {
                    emit_ev(out, max_ev, &n, note, 1, pedal, accent);
                    p->active_note = note;
                    int gate = (step_frames * gate_pct) / 100;
                    if (gate < 1) gate = 1;
                    p->gate_left = gate;
                }
            }
        }

        if (p->active_note >= 0) {
            if (p->gate_left <= 1) {
                emit_ev(out, max_ev, &n, p->active_note, 0, 0, 0);
                p->active_note = -1;
                p->gate_left = 0;
            } else {
                --p->gate_left;
            }
        }

        if (host_has && host_playing) host_sp += host_inc;
        else if (!host_has && internal_on) {
            p->int_pos += (float)int_inc;
            if (p->int_pos >= (float)PULSE_STEPS) p->int_pos -= (float)PULSE_STEPS;
        }
    }
    return n;
}
