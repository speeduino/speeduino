#include "tooth_logs.h"
#include "write_utils.h"
#include "globals.h"

// Code is not performance critical, so minimize flash usage
#pragma GCC optimize ("Os") 

using namespace decoders::tooth_logger;

static void clearToothLog(tooth_log_t &toothLog, uint8_t &startIndex)
{
  startIndex = 0;
  toothLog.clear();
}

static bool writeToothLogEntry(Stream &serial, const log_entry_t &entry)
{
  //Check whether the tx buffer still has space
  bool canWrite = (uint16_t)serial.availableForWrite() >= tooth_log_t::TOOTH_LOG_ITEM_BYTES;

  if (canWrite)
  {
    (void)writeBigEndian(serial, entry.toothTime);
  }

  return canWrite;
}

static bool writeCompositeLogEntry(Stream &serial, const log_entry_t &entry)
{
  //Check whether the tx buffer still has space
  bool canWrite = (uint16_t)serial.availableForWrite() >= tooth_log_t::COMPOSITE_LOG_ITEM_BYTES;

  if (canWrite)
  {
    (void)writeBigEndian(serial, entry.toothTime);
    writeByteReliableBlocking(serial, entry.flags);
  }

  return canWrite;
}

static bool writeLogEntry(Stream &serial, const log_entry_t &entry, LogType type)
{
  return isComposite(type) ? writeCompositeLogEntry(serial, entry) : writeToothLogEntry(serial, entry);
}

SerialStatus writeToothLog(Stream &serial, tooth_log_t &toothLog, uint8_t &startIndex)
{
  while ((startIndex < toothLog.log.size()) && writeLogEntry(serial, toothLog.log[startIndex], toothLog.logType))
  {
    ++startIndex;
  }

  if (startIndex < toothLog.log.size())
  {
    return SERIAL_TRANSMIT_TOOTH_INPROGRESS;
  }
  clearToothLog(toothLog, startIndex);
  return SERIAL_INACTIVE;
}
