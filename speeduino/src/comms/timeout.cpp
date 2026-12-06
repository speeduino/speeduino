#include <Arduino.h>
#include "unit_testing.h"
#include "elapsed_time.h"

#pragma GCC optimize ("Os") 

// The time in milliseconds at which the serial receive started. Used for calculating whether a timeout has occurred
TESTABLE_STATIC uint32_t serialReceiveStartTime = 0; 

void startReceiveOperation(void)
{
  serialReceiveStartTime = millis();
}

bool hasReceiveTimedOut(void)
{
  static constexpr uint32_t SERIAL_TIMEOUT = 400; //!< Timeout threshold in milliseconds
  return hasIntervalElapsed(millis(), serialReceiveStartTime, SERIAL_TIMEOUT);
}