#include "globals.h"
#include "logger.h"
#include "decoders.h"
#include "init.h"
#include "src/hal/board_definition.h" 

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
