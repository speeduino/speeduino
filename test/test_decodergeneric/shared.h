#pragma once

#include "src/pins/boardInputPin.h"
#include "src/decoders/shared/decoder_state.h"

void configureStateForPrimaryTrigger(uint8_t decoderNum);
void configurePinState(boardInputPin_t &p, uint8_t edge);