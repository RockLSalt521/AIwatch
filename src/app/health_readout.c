#include "health_readout.h"

void health_readout_update(struct health_readout *out, const struct heart_rate_round *round,
                           enum heart_rate_round_state state, uint32_t now)
{
    if (state == HEART_RATE_ROUND_NO_CONTACT) {
        if (out->contact && (out->last_bpm || out->last_spo2)) {
            out->holding = true;
            out->removed_at = now;
        }
        if (out->holding && now - out->removed_at < 4000u) {
            out->state = state;
            out->oxygen = BLOOD_OXYGEN_ROUND_IDLE;
            out->contact = false;
            out->bpm = out->last_bpm;
            out->spo2 = out->last_spo2;
            return;
        }
    }

    if (state != HEART_RATE_ROUND_MEASURING && state != HEART_RATE_ROUND_VALID &&
        state != HEART_RATE_ROUND_UNSTABLE) {
        /* 未接触、启动、错误及离页统一清空，不把旧值带到下一次接触。 */
        *out = (struct health_readout){ .state = state };
        return;
    }

    const unsigned revision = atomic_load(&round->blood_oxygen_revision);
    const bool paired = !out->contact || out->revision != revision;
    if (!out->contact) *out = (struct health_readout){ .contact = true };

    if (!out->last_bpm || paired) {
        out->state = state;
        out->bpm = state == HEART_RATE_ROUND_VALID ? atomic_load(&round->bpm) : 0;
        if (out->bpm) out->last_bpm = out->bpm;
    }

    const enum blood_oxygen_round_state oxygen = atomic_load(&round->blood_oxygen_state);
    if (paired || out->oxygen != oxygen) {
        out->oxygen = oxygen;
        out->spo2 = oxygen == BLOOD_OXYGEN_ROUND_VALID ?
            atomic_load(&round->blood_oxygen_spo2_percent) : 0;
        if (out->spo2) out->last_spo2 = out->spo2;
    }
    out->revision = revision;
}
