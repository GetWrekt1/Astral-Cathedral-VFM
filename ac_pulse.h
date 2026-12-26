/* Astral Cathedral: pure-event clockwork pulse sequencer. No audio synthesis here. */
#ifndef AC_PULSE_H
#define AC_PULSE_H

#include <stdint.h>

enum { PULSE_STEPS = 16, PULSE_PATTERNS = 8 };

extern const char *const PULSE_NAMES[PULSE_PATTERNS];

struct pulse_ev {
    int8_t note;     /* MIDI note 0..127, or -1 if none */
    uint8_t on;      /* 1 = note on, 0 = note off */
    uint8_t pedal;   /* 1 = low bass step (nibble 10..15) */
    uint8_t accent;  /* 0..127 velocity/level scale */
};

struct pulse_state {
    int fs;
    float int_pos;                 /* internal step position (0..15) */
    int int_step;
    int int_prev_on;
    int host_step;
    int host_prev_playing;
    int active_note;               /* -1 when none */
    int gate_left;                 /* samples until note off */
    int was_running;
    int step_out;
    float phase_out;
};

void pulse_init(struct pulse_state *p, int sample_rate);
void pulse_defaults(uint8_t out[PULSE_PATTERNS][PULSE_STEPS]);
int pulse_step_block(struct pulse_state *p, int frames,
                     const uint8_t *pattern, float tempo,
                     int host_has, int host_playing, double host_beat, float host_bpm,
                     int internal_on, float swing,
                     struct pulse_ev *out, int max_ev);

#endif
