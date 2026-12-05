#pragma once

#include "shared/decoder_state.h"

struct statuses;

namespace decoders {
namespace optispark8 {
void reset(statuses &current, shared::state_t &state);
void triggerPrimary(uint32_t now, bool pinHigh, statuses &current, shared::state_t &state, const config4 &page4);
uint32_t getRevolutionTime(const shared::state_t &state);
int16_t getCrankAngle(uint32_t now, const shared::state_t &state, const config4 &page4, uint16_t cycleAngle);
}
}
