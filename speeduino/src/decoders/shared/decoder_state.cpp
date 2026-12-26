#include "decoder_state.h"
#include "atomic.h"
#include "elapsed_time.h"
#include "src/math/FractionalMath.h"
#include "config_pages.h"
#include "scheduler.h"

namespace decoders {

namespace shared {

void state_t::setFilter(unsigned long curGap, const config4 &page4)
{
    switch(page4.triggerFilter)
    {
        case TRIGGER_FILTER_LITE: 
        triggerFilterTime = curGap * ONE_QUARTER;
        break;
        case TRIGGER_FILTER_MEDIUM: 
        triggerFilterTime = curGap * ONE_HALF;
        break;
        case TRIGGER_FILTER_AGGRESSIVE: 
        triggerFilterTime = curGap * THREE_QUARTERS;
        break;
        case TRIGGER_FILTER_OFF: 
        default:
        triggerFilterTime = 0;
        break;
    }
}

void __attribute__((optimize("Os"))) state_t::reset(void) 
{
  toothLastSecToothTime = 0;
  toothLastToothTime = 0;
  toothSystemCount = 0;
  secondaryToothCount = 0;
  syncStatus = SyncStatus::None;
  triggerFilterTime = 0;
  validTrigger = false;
}

bool state_t::toothWithinMaxStallTime(uint32_t curTime)
{
  uint32_t lastToothTime = std::get<0>(atomic_copy(toothLastToothTime));

  // lastToothTime can be slightly ahead of curTime if a pulse occurred after
  // curTime was sampled. Accept that race only within the stall interval; an
  // unconditional ordering check would mistake a real counter rollover for it.
  return (timeElapsed(curTime, lastToothTime) < MAX_STALL_TIME)
      || (timeElapsed(lastToothTime, curTime) < MAX_STALL_TIME);
}

void __attribute__((optimize("Os"))) state_t::setTriggerToothAngle(uint16_t angle)
{
    triggerToothAngle = angle;
#ifdef USE_LIBDIVIDE
    // ATM we need signed math here - see usage of divTriggerToothAngle
    // LCOV_EXCL_BR_START
    divTriggerToothAngle = libdivide::libdivide_s16_gen((int16_t)angle);
    // LCOV_EXCL_BR_STOP
#endif
}

uint16_t state_t::clampToActualTeeth(const config4 &page4, uint16_t toothNum, uint8_t toothAdder) const {
  if(toothNum > triggerActualTeeth && toothNum <= page4.triggerTeeth) { toothNum = triggerActualTeeth; }
  return (std::min)(toothNum, (uint16_t)(triggerActualTeeth + toothAdder));
}

int16_t state_t::toothNumFromScheduleAngles(const config4 &page4, const IgnitionSchedule &schedule) const {
  int16_t angle = schedule.dischargeAngle - page4.triggerAngle;
#ifdef USE_LIBDIVIDE
  // LCOV_EXCL_BR_START
  return libdivide::libdivide_s16_do(angle, &divTriggerToothAngle);
  // LCOV_EXCL_BR_STOP
#else
  return angle / (int16_t)triggerToothAngle;
#endif
}


}
}
