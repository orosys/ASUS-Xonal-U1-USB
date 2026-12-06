// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef XONAR_VOLUME_STEPS_H
#define XONAR_VOLUME_STEPS_H
#include <math.h>
#include <stdbool.h>
typedef struct { bool valid; float desired, observed; } XonarVolumeSteps;
// Retain sub-hardware-step movement, including at 100%. Resync after changes
// made with the system slider. Call commit only after a successful device write.
static inline float xonarVolumeNext(XonarVolumeSteps *state, float actual,
                                    float minimum, float maximum, float delta) {
    actual = isfinite(actual) ? fmaxf(minimum, fminf(maximum, actual)) :
             (actual > 0 ? maximum : minimum);
    if (!state->valid || fabsf(actual - state->observed) > 0.0001f)
        state->desired = actual;
    state->valid = true;
    state->observed = actual;
    state->desired = fmaxf(minimum, fminf(maximum, state->desired + delta));
    return state->desired;
}
static inline void xonarVolumeCommit(XonarVolumeSteps *state, float actual) {
    if (isfinite(actual)) state->observed = actual;
}
#endif
