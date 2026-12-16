#pragma once

#include "shared/decoder_state.h"

struct statuses;

namespace decoders {
namespace optispark8 {
void initialise(shared::state_t &state);
void reset(statuses &current, shared::state_t &state);
void triggerPrimary(uint32_t now, statuses &current, shared::state_t &state, const config4 &page4);
uint32_t getRevolutionTime(const statuses &current, const shared::state_t &state);
int16_t getCrankAngle(uint32_t now, const statuses &current, const shared::state_t &state, const config4 &page4, int16_t cycleAngle);
}
}
