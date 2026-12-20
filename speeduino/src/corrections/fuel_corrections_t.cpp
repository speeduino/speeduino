#include <algorithm>
#include "fuel_corrections_t.h"
#include "config_pages.h"
#include "statuses.h"
#include "preprocessor.h"

static inline uint32_t combineCorrections(uint32_t sumCorrections, uint16_t correction) {
  if (correction == NO_FUEL_CORRECTION) {
    return sumCorrections;
  }
  return percentage(correction, sumCorrections);
}

BEGIN_LTO_ALWAYS_INLINE(uint16_t) fuel_corrections_t::calculatePWCorrection(const config2 &page2, const statuses &current) const
{
  // multiply by the AE amount in case of multiplier AE mode or Decel
  uint16_t appliedAccel = ( (page2.aeApplyMode == AE_MODE_MULTIPLIER) || (current.isDeceleratingTPS) ) ? acceleration : NO_FUEL_CORRECTION;

  uint32_t sumCorrections = combineCorrections(wue, ase);
  sumCorrections = combineCorrections(sumCorrections, cranking);
  sumCorrections = combineCorrections(sumCorrections, appliedAccel);
  sumCorrections = combineCorrections(sumCorrections, floodClear);
  sumCorrections = combineCorrections(sumCorrections, closedLoopAFR);
  sumCorrections = combineCorrections(sumCorrections, iat);
  sumCorrections = combineCorrections(sumCorrections, baro);
  sumCorrections = combineCorrections(sumCorrections, flex);
  sumCorrections = combineCorrections(sumCorrections, fuelTemp);
  sumCorrections = combineCorrections(sumCorrections, launch);
  sumCorrections = combineCorrections(sumCorrections, dfco);

  //This is the maximum allowable increase
  return (std::min)((uint16_t)1500U, (uint16_t)sumCorrections);
}