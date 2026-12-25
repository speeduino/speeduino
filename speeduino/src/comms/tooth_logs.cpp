#include "tooth_logs.h"
#include "write_utils.h"
#include "globals.h"

SerialStatus writeCompositeLog(Stream &serial, statuses &current, uint8_t &startIndex)
{
  for (; startIndex < _countof(toothHistory); startIndex++)
  {
    //Check whether the tx buffer still has space
    if((uint16_t)serial.availableForWrite() < sizeof(toothHistory[startIndex])+sizeof(compositeLogHistory[startIndex])) 
    { 
      //tx buffer is full. Store the current state so it can be resumed later
      return SERIAL_TRANSMIT_COMPOSITE_INPROGRESS;
    }

    (void)writeBigEndian(serial, toothHistory[startIndex]); //This combined runtime (in us) that the log was going for by this record
    //The status byte (Indicates the trigger edge, whether it was a pri/sec pulse, the sync status)
    writeByteReliableBlocking(serial, compositeLogHistory[startIndex]);
  }
  current.isToothLog1Full = false;
  startIndex = 0;
  toothHistoryIndex = 0;
  return SERIAL_INACTIVE;
}
