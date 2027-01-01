#ifndef AIWATCH_HEALTH_READOUT_H
#define AIWATCH_HEALTH_READOUT_H

#include "heart_rate_round.h"

/* GUI 线程持有。首个心率立即显示，之后随血氧窗口同步更新。 */
struct health_readout {
    enum heart_rate_round_state state;
    enum blood_oxygen_round_state oxygen;
    unsigned bpm, spo2;
    unsigned last_bpm, last_spo2, revision;
    uint32_t removed_at;
    bool contact, holding;
};

void health_readout_update(struct health_readout *out, const struct heart_rate_round *round,
                           enum heart_rate_round_state state, uint32_t now);

#endif
