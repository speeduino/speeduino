#include "tooth_logs.h"
#include "write_utils.h"
#include "globals.h"

// Code is not performance critical, so minimize flash usage
#pragma GCC optimize ("Os") 

static void clearToothLog(statuses &current, uint8_t &startIndex)
{
  startIndex = 0;
  current.toothLog.clear();
}

SerialStatus writeCompositeLog(Stream &serial, statuses &current, uint8_t &startIndex)
{
  for (; startIndex < decoders::tooth_logger::tooth_log_t::TOOTH_LOG_SIZE; startIndex++)
  {
    //Check whether the tx buffer still has space
    if((uint16_t)serial.availableForWrite() < decoders::tooth_logger::tooth_log_t::COMPOSITE_LOG_ITEM_BYTES) 
    { 
      //tx buffer is full. Store the current state so it can be resumed later
      return SERIAL_TRANSMIT_COMPOSITE_INPROGRESS;
    }

    (void)writeBigEndian(serial, current.toothLog.log[startIndex].toothTime); //This combined runtime (in us) that the log was going for by this record
    //The status byte (Indicates the trigger edge, whether it was a pri/sec pulse, the sync status)
    writeByteReliableBlocking(serial, current.toothLog.log[startIndex].flags);
  }
  clearToothLog(current, startIndex);
  return SERIAL_INACTIVE;
}

SerialStatus writeToothLog(Stream &serial, statuses &current, uint8_t &startIndex)
{  
  for (; startIndex < decoders::tooth_logger::tooth_log_t::TOOTH_LOG_SIZE; ++startIndex)
  {
    //Check whether the tx buffer still has space
    if((uint16_t)serial.availableForWrite() < decoders::tooth_logger::tooth_log_t::TOOTH_LOG_ITEM_BYTES) 
    { 
      //tx buffer is full. Store the current state so it can be resumed later
      return SERIAL_TRANSMIT_TOOTH_INPROGRESS;
    }

    //Transmit the tooth time
    (void)writeBigEndian(serial, current.toothLog.log[startIndex].toothTime);
  }
  clearToothLog(current, startIndex);
  return SERIAL_INACTIVE;
}