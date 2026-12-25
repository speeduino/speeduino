#include "tooth_logs.h"
#include "write_utils.h"
#include "globals.h"

// Code is not performance critical, so minimize flash usage
#pragma GCC optimize ("Os") 

static void clearToothLog(statuses &current, uint8_t &startIndex)
{
  current.toothLog.isToothLog1Full = false;
  startIndex = 0;
  current.toothLog.toothHistoryIndex = 0;
}

SerialStatus writeCompositeLog(Stream &serial, statuses &current, uint8_t &startIndex)
{
  for (; startIndex < _countof(current.toothLog.toothHistory); startIndex++)
  {
    //Check whether the tx buffer still has space
    if((uint16_t)serial.availableForWrite() < sizeof(current.toothLog.toothHistory[startIndex])+sizeof(current.toothLog.compositeLogHistory[startIndex])) 
    { 
      //tx buffer is full. Store the current state so it can be resumed later
      return SERIAL_TRANSMIT_COMPOSITE_INPROGRESS;
    }

    (void)writeBigEndian(serial, current.toothLog.toothHistory[startIndex]); //This combined runtime (in us) that the log was going for by this record
    //The status byte (Indicates the trigger edge, whether it was a pri/sec pulse, the sync status)
    writeByteReliableBlocking(serial, current.toothLog.compositeLogHistory[startIndex]);
  }
  clearToothLog(current, startIndex);
  return SERIAL_INACTIVE;
}

SerialStatus writeToothLog(Stream &serial, statuses &current, uint8_t &startIndex)
{  
  for (; startIndex < _countof(current.toothLog.toothHistory); ++startIndex)
  {
    //Check whether the tx buffer still has space
    if(serial.availableForWrite() < 4) 
    { 
      //tx buffer is full. Store the current state so it can be resumed later
      return SERIAL_TRANSMIT_TOOTH_INPROGRESS;
    }

    //Transmit the tooth time
    (void)writeBigEndian(serial, current.toothLog.toothHistory[startIndex]);
  }
  clearToothLog(current, startIndex);
  return SERIAL_INACTIVE;
}