/* SPDX-License-Identifier: GPL-3.0-only */
#include <stdio.h>
#include <string.h>
#include "../firmware/src/ahae.h"

#define CHECK(x) do { if (!(x)) { \
    fprintf(stderr, "ahae_test:%d: %s FAIL\n", __LINE__, #x); return 1; \
} } while (0)

int main(void)
{
    ahae_activity_t activity;
    ahae_assessment_t assessment;
    ahae_cost_profile_t profile;
    ahae_state_t state;
    ahae_decision_t decision;

    memset(&state, 0, sizeof(state));
    activity.frequency_risk = 0;
    activity.modulation_risk = 0;
    activity.nonlinear_risk = 0;
    assessment = ahae_assess(&activity);
    CHECK(assessment.activity == 0);
    CHECK(assessment.preferred_quality == AHAE_Q0);

    activity.frequency_risk = 0;
    activity.modulation_risk = 32767;
    activity.nonlinear_risk = 32767;
    assessment = ahae_assess(&activity);
    CHECK(assessment.activity > 20000);
    CHECK(assessment.preferred_quality == AHAE_Q3);

    profile.cycles[AHAE_Q0] = 100;
    profile.cycles[AHAE_Q1] = 200;
    profile.cycles[AHAE_Q2] = 400;
    profile.cycles[AHAE_Q3] = 800;
    profile.minimum_quality = AHAE_Q1;
    profile.preferred_quality = AHAE_Q3;

    decision = ahae_choose(&state, &profile, 500);
    CHECK(decision.quality == AHAE_Q2);
    CHECK(decision.budget_overrun == 0);
    CHECK(decision.estimated_cycles == 400);

    /* A quality increase is immediate. A budget shortfall must also fall
       back immediately: hysteresis must never keep an over-budget path live. */
    decision = ahae_choose(&state, &profile, 900);
    CHECK(decision.quality == AHAE_Q3);
    decision = ahae_choose(&state, &profile, 250);
    CHECK(decision.quality == AHAE_Q1);
    CHECK(decision.budget_overrun == 0);

    /* The standalone hysteresis helper is for non-emergency preferences. */
    memset(&state, 0, sizeof(state));
    CHECK(ahae_hysteresis(&state, AHAE_Q3) == AHAE_Q3);
    CHECK(ahae_hysteresis(&state, AHAE_Q1) == AHAE_Q3);
    CHECK(ahae_hysteresis(&state, AHAE_Q1) == AHAE_Q1);

    /* Never silently fall below the configured minimum. */
    decision = ahae_choose(&state, &profile, 50);
    CHECK(decision.quality == AHAE_Q1);
    CHECK(decision.budget_overrun == 1);
    CHECK(state.budget_overrun == 1);

    CHECK(ahae_clamp_q15(-1) == 0);
    CHECK(ahae_clamp_q15(32768) == 32767);
    puts("AHAE estimator, budget selection, and hysteresis ok");
    return 0;
}
