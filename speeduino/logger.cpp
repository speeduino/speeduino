#include "globals.h"
#include "logger.h"
#include "decoders.h"
#include "init.h"
#include "maths.h"
#include "preprocessor.h"
#include "units.h"
#include "src/hal/board_definition.h" 
#include "decoder_init.h"
#include "scheduledIO_inj.h"
#include "src/controllers/reset/resetControl.h"
#include "scheduler_fuel_controller.h"
#include "src/controllers/progammableIO/programmableIOControl.h"
#include "src/tslogging/tsStatus.h"

// LCOV_EXCL_START
byte getTSLogEntry(uint16_t byteNum)
{
  return getPrimaryTSLogEntry(currentStatus, byteNum);
}
// LCOV_EXCL_STOP

// LCOV_EXCL_START
int16_t getReadableLogEntry(uint16_t logIndex)
{
  return getMultiByteTSLogEntry(currentStatus, logIndex);
}
// LCOV_EXCL_STOP

#if defined(FPU_MAX_SIZE) && FPU_MAX_SIZE >= 32 //cppcheck-suppress misra-c2012-20.9
TESTABLE_STATIC float getReadableFloatLogEntry(const statuses &current, uint16_t logIndex)
{
  float statusValue = 0.0;

  switch(logIndex)
  {
    case 8: statusValue = current.battery10 / 10.0; break; //battery voltage
    case 9: statusValue = current.O2 / 10.0; break;
    case 18: statusValue = current.afrTarget / 10.0; break;
    case 21: statusValue = current.TPS / 2.0; break; // TPS (0% to 100% = 0 to 200)
    case 33: statusValue = current.O2_2 / 10.0; break; //O2

    case 53: statusValue = fuelSchedule1.pw / 1000.0; break; //Pulsewidth 1 Have to convert from uS to mS.
#if (INJ_CHANNELS >= 2)
    case 54: statusValue = fuelSchedule2.pw / 1000.0; break; //Pulsewidth 2 Have to convert from uS to mS.
#endif
#if (INJ_CHANNELS >= 3)
    case 55: statusValue = fuelSchedule3.pw / 1000.0; break; //Pulsewidth 3 Have to convert from uS to mS.
#endif
#if (INJ_CHANNELS >= 4)
    case 56: statusValue = fuelSchedule4.pw / 1000.0; break; //Pulsewidth 4 Have to convert from uS to mS.
#endif

    default: statusValue = getMultiByteTSLogEntry(current, logIndex); break; //If logIndex value is NOT a float based one, use the regular function
  }

  return statusValue;
}

// LCOV_EXCL_START
float getReadableFloatLogEntry(uint16_t logIndex)
{
  return getReadableFloatLogEntry(currentStatus, logIndex);
}
// LCOV_EXCL_STOP

#endif

// LCOV_EXCL_START
uint8_t getLegacySecondarySerialLogEntry(uint16_t byteNum)
{
  return getSecondaryTSLogEntry(currentStatus, byteNum);
}
// LCOV_EXCL_STOP

/** 
 * Searches the log 2 byte array to determine whether a given index is a regular single byte or a 2 byte field
 * Uses a boundless binary search for improved performance, but requires the fsIntIndex to remain in order
 * 
 * @param key - Index in the log array to check
 * @return True if the index is a 2 byte log field. False if it is a single byte
 */
bool is2ByteEntry(uint8_t key)
{
  // This array indicates which index values from the log are 2 byte values
  // This array MUST remain in ascending order
  // !!!! WARNING: If any value above 255 is required in this array, changes MUST be made to is2ByteEntry() function !!!!
  static constexpr byte PROGMEM fsIntIndex[] = {4, 14, 17, 22, 26, 28, 33, 42, 44, 46, 48, 50, 52, 54, 56, 58, 60, 62, 64, 66, 68, 70, 72, 76, 78, 80, 82, 86, 88, 90, 93, 95, 99, 104, 111, 121, 125, 130, 132, 134, 136 };

  unsigned int bot = 0U;
  unsigned int mid = _countof(fsIntIndex);
  
  while (mid > 1U)
  {  
    if (key >= pgm_read_byte( &fsIntIndex[bot + mid / 2U]) )
    {
      bot += mid++ / 2U;
    }
    mid /= 2U;
  }

  return key == pgm_read_byte(&fsIntIndex[bot]);
}

static inline void attachLoggerInterrupt(uint8_t pin, void (*loggerISR)(void))
{
  detachInterrupt( digitalPinToInterrupt(pin) );
  attachInterrupt( digitalPinToInterrupt(pin), loggerISR, CHANGE );
}

void startToothLogger(void)
{
  currentStatus.toothLogEnabled = true;
  currentStatus.compositeTriggerUsed = 0U; //Safety first (Should never be required)
  currentStatus.isToothLog1Full = false;
  toothHistoryIndex = 0U;

  //Disconnect the standard interrupt and add the logger version
  attachLoggerInterrupt( pinNumbers.pinTrigger, loggerPrimaryISR );

  if(VSS_USES_RPM2() != true)
  {
    attachLoggerInterrupt( pinNumbers.pinTrigger2, loggerSecondaryISR );
  }
}

static inline void detachLoggerInterrupt(uint8_t pin, interrupt_t &decoderInterrupt)
{
  detachInterrupt( digitalPinToInterrupt(pin) );
 (void)decoderInterrupt.attach(pin);
}

void stopToothLogger(void)
{
  currentStatus.toothLogEnabled = false;

  //Disconnect the logger interrupts and attach the normal ones
  detachLoggerInterrupt( pinNumbers.pinTrigger, currentStatus.decoder.primary );

  if(VSS_USES_RPM2() != true)
  {
    detachLoggerInterrupt( pinNumbers.pinTrigger2, currentStatus.decoder.secondary );
  }
}

void startCompositeLogger(void)
{
  currentStatus.compositeTriggerUsed = 2U;
  currentStatus.toothLogEnabled = false; //Safety first (Should never be required)
  currentStatus.isToothLog1Full = false;
  toothHistoryIndex = 0U;

  //Disconnect the standard interrupt and add the logger version
  attachLoggerInterrupt( pinNumbers.pinTrigger, loggerPrimaryISR );

  if( (VSS_USES_RPM2() != true) && (FLEX_USES_RPM2() != true) )
  {
    attachLoggerInterrupt( pinNumbers.pinTrigger2, loggerSecondaryISR );
  }
}

void stopCompositeLogger(void)
{
  currentStatus.compositeTriggerUsed = 0U;

  //Disconnect the logger interrupts and attach the normal ones
  detachLoggerInterrupt( pinNumbers.pinTrigger, currentStatus.decoder.primary );

  if( (VSS_USES_RPM2() != true) && (FLEX_USES_RPM2() != true) )
  {
    detachLoggerInterrupt( pinNumbers.pinTrigger2, currentStatus.decoder.secondary );
  }
}

void startCompositeLoggerTertiary(void)
{
  currentStatus.compositeTriggerUsed = 3U;
  currentStatus.toothLogEnabled = false; //Safety first (Should never be required)
  currentStatus.isToothLog1Full = false;
  toothHistoryIndex = 0U;

  //Disconnect the standard interrupt and add the logger version
  attachLoggerInterrupt( pinNumbers.pinTrigger, loggerPrimaryISR );
  attachLoggerInterrupt( pinNumbers.pinTrigger3, loggerTertiaryISR );
}

void stopCompositeLoggerTertiary(void)
{
  currentStatus.compositeTriggerUsed = 0;

  //Disconnect the logger interrupts and attach the normal ones
  detachLoggerInterrupt( pinNumbers.pinTrigger, currentStatus.decoder.primary );
  detachLoggerInterrupt( pinNumbers.pinTrigger3, currentStatus.decoder.tertiary );
}


void startCompositeLoggerCams(void)
{
  currentStatus.compositeTriggerUsed = 4;
  currentStatus.toothLogEnabled = false; //Safety first (Should never be required)
  currentStatus.isToothLog1Full = false;
  toothHistoryIndex = 0;

  //Disconnect the standard interrupt and add the logger version
  if( (VSS_USES_RPM2() != true) && (FLEX_USES_RPM2() != true) )
  {
    attachLoggerInterrupt( pinNumbers.pinTrigger2, loggerSecondaryISR );
  }

  attachLoggerInterrupt( pinNumbers.pinTrigger3, loggerTertiaryISR );
}

void stopCompositeLoggerCams(void)
{
  currentStatus.compositeTriggerUsed = false;

  //Disconnect the logger interrupts and attach the normal ones
  if( (VSS_USES_RPM2() != true) && (FLEX_USES_RPM2() != true) )
  {
    detachLoggerInterrupt( pinNumbers.pinTrigger2, currentStatus.decoder.secondary );
  }

  detachLoggerInterrupt( pinNumbers.pinTrigger3, currentStatus.decoder.tertiary );
}
