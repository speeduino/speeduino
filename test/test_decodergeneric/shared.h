#pragma once

#include "statuses.h"
#include "src/pins/boardInputPin.h"

void configureStateForPrimaryTrigger(uint8_t decoder, statuses &current);
void configurePinState(boardInputPin_t &p, uint8_t edge);