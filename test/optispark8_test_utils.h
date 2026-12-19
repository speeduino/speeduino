#pragma once

#include "globals.h"
#include "src/decoders/optispark8.h"

extern decoders::shared::state_t _decoderState;

inline void setOptispark8Input(bool high)
{
  auto &pin = currentStatus.decoder.primary._pin._pin;
  if (high) { pin.setPinHigh(); }
  else { pin.setPinLow(); }
}

inline void feedOptispark8Edge(uint32_t now, bool high)
{
  setOptispark8Input(high);
  decoders::optispark8::triggerPrimary(now, currentStatus, _decoderState, configPage4);
}

inline void primeOptispark8BeforeNextEdge(uint32_t now)
{
  const bool nextHigh = currentStatus.decoder.primary.isPinHigh();
  feedOptispark8Edge(now - 9000U, !nextHigh);
  setOptispark8Input(nextHigh);
}
