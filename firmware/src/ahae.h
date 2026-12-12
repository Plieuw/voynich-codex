/* SPDX-License-Identifier: GPL-3.0-only */
/* AHAE: Adaptive Hybrid Anti-Aliasing Engine.
 *
 * FM-1 constraints:
 * - C99, fixed-point Q15 control values, no allocation or floating point.
 * - Called by the audio owner at block boundaries, never from an ISR-side
 *   blocking path.
 * - This header does not replace dsp_prim.h: pr_saw() already provides
 *   PolyBLEP and pf_sine_adaa() already provides first-order ADAA.
 * - Cost tables must be measured on the target; host timings are not valid
 *   substitutes for FM-1 cycle measurements.
 */
#ifndef VOYNICH_AHAE_H
#define VOYNICH_AHAE_H

#include <stdint.h>

enum {
    AHAE_Q0 = 0, /* native-rate / existing lightweight path */
    AHAE_Q1 = 1, /* module-specific enhanced path */
    AHAE_Q2 = 2, /* module-specific high-quality path */
    AHAE_Q3 = 3, /* module-specific maximum-quality path */
    AHAE_QUALITY_COUNT = 4
};

typedef struct {
    uint16_t frequency_risk;   /* Q15, normalized distance toward Nyquist */
    uint16_t modulation_risk;  /* Q15, modulation rate x depth estimate */
    uint16_t nonlinear_risk;   /* Q15, folding/shaping/feedback estimate */
} ahae_activity_t;

typedef struct {
    uint16_t activity;         /* Q15 heuristic, not a spectral measurement */
    uint8_t preferred_quality;
} ahae_assessment_t;

typedef struct {
    uint32_t cycles[AHAE_QUALITY_COUNT]; /* measured cycles per audio block */
    uint8_t minimum_quality;
    uint8_t preferred_quality;
} ahae_cost_profile_t;

typedef struct {
    uint8_t current_quality;
    uint8_t pending_quality;
    uint8_t lower_count;
    uint8_t initialized;
    uint8_t budget_overrun;
} ahae_state_t;

typedef struct {
    uint8_t quality;
    uint8_t budget_overrun;
    uint32_t estimated_cycles;
} ahae_decision_t;

static inline uint16_t ahae_clamp_q15(int32_t x)
{
    if (x < 0) return 0;
    if (x > 32767) return 32767;
    return (uint16_t)x;
}

/* Weighted heuristic: nonlinear and modulation activity matter more than
 * carrier pitch alone. Inputs are supplied by each module in Q15. */
static inline ahae_assessment_t ahae_assess(const ahae_activity_t *in)
{
    uint32_t score;
    ahae_assessment_t out;
    score = (uint32_t)in->frequency_risk * 6554u
          + (uint32_t)in->modulation_risk * 13107u
          + (uint32_t)in->nonlinear_risk * 13107u;
    out.activity = (uint16_t)(score >> 15);
    if (out.activity > 32767u) out.activity = 32767u;

    if (out.activity >= 23592u) out.preferred_quality = AHAE_Q3;
    else if (out.activity >= 13763u) out.preferred_quality = AHAE_Q2;
    else if (out.activity >= 4915u) out.preferred_quality = AHAE_Q1;
    else out.preferred_quality = AHAE_Q0;
    return out;
}

/* Apply a small downward hysteresis. Quality increases take effect at the
 * next caller-selected block boundary; decreases require two consecutive
 * requests, avoiding rapid quality-profile chatter. */
static inline uint8_t ahae_hysteresis(ahae_state_t *state, uint8_t requested)
{
    if (requested > AHAE_Q3) requested = AHAE_Q3;
    if (!state->initialized) {
        state->current_quality = requested;
        state->pending_quality = requested;
        state->lower_count = 0;
        state->initialized = 1;
        return requested;
    }

    if (requested > state->current_quality) {
        state->current_quality = requested;
        state->pending_quality = requested;
        state->lower_count = 0;
    } else if (requested < state->current_quality) {
        if (requested != state->pending_quality) {
            state->pending_quality = requested;
            state->lower_count = 1;
        } else if (state->lower_count < 2) {
            ++state->lower_count;
        }
        if (state->lower_count >= 2) {
            state->current_quality = requested;
            state->lower_count = 0;
        }
    } else {
        state->pending_quality = requested;
        state->lower_count = 0;
    }
    return state->current_quality;
}

/* Select the highest quality whose measured cost fits the remaining block
 * budget, but never silently violate minimum_quality. If the minimum does
 * not fit, report overrun so the voice/resource manager can make an explicit
 * policy decision (for example, reduce optional FX or polyphony). */
static inline ahae_decision_t ahae_choose(
    ahae_state_t *state,
    const ahae_cost_profile_t *profile,
    uint32_t available_cycles)
{
    int q;
    uint8_t requested;
    ahae_decision_t out;

    if (profile->minimum_quality > AHAE_Q3 ||
        profile->preferred_quality > AHAE_Q3 ||
        profile->minimum_quality > profile->preferred_quality) {
        out.quality = AHAE_Q0;
        out.budget_overrun = 1;
        out.estimated_cycles = 0;
        state->budget_overrun = 1;
        return out;
    }

    requested = profile->minimum_quality;
    for (q = (int)profile->preferred_quality;
         q >= (int)profile->minimum_quality; --q) {
        if (profile->cycles[q] <= available_cycles) {
            requested = (uint8_t)q;
            break;
        }
    }

    out.budget_overrun =
        (profile->cycles[profile->minimum_quality] > available_cycles) ? 1u : 0u;

    /* A real budget shortfall is not a cosmetic quality preference: apply
     * the safest fitting profile immediately rather than waiting through
     * hysteresis while the audio deadline is already threatened. */
    if (out.budget_overrun ||
        (state->initialized &&
         profile->cycles[state->current_quality] > available_cycles)) {
        state->current_quality = requested;
        state->pending_quality = requested;
        state->lower_count = 0;
        state->initialized = 1;
        out.quality = requested;
    } else {
        out.quality = ahae_hysteresis(state, requested);
    }
    out.estimated_cycles = profile->cycles[out.quality];
    state->budget_overrun = out.budget_overrun;
    return out;
}

#endif /* VOYNICH_AHAE_H */
