#include <iterator>
#include "statuses.h"
#include "config_pages.h"
#include "scheduler_ignition_controller.h"
#include "decoder_state.h"

namespace decoders {

namespace shared {

void checkPerToothTiming(const statuses &current, const state_t &decoderState, const config4 &page4, int16_t crankAngle, uint16_t currentTooth)
{
  if ( !current.isFixedCrankingIgnitionTimingActive(page4) 
    && (current.rotationStatus!=EngineRotationStatus::Stopped))
  {
    uint8_t index = std::distance(std::begin(decoderState.ignitionEndTeeth),
                                  std::find(std::begin(decoderState.ignitionEndTeeth), std::end(decoderState.ignitionEndTeeth), currentTooth));
    if (index<_countof(ignitionSchedules))
    {
      adjustCrankAngle(current, ignitionSchedules[index], crankAngle);
    }
  }
}

}
}