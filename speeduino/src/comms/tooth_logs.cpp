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

static bool writeLogEntry(Stream &serial, const log_entry_t &entry, LogType type)
{
  const bool composite = isComposite(type);
  const uint16_t needed = composite ? tooth_log_t::COMPOSITE_LOG_ITEM_BYTES
                               : tooth_log_t::TOOTH_LOG_ITEM_BYTES;
  if (serial.availableForWrite() < (int)needed) { return false; }

  (void)writeBigEndian(serial, entry.toothTime);
  if (composite) { writeByteReliableBlocking(serial, entry.flags); }
  return true;
}

SerialStatus writeToothLog(Stream &serial, tooth_log_t &toothLog, uint8_t &startIndex)
{
  static_assert(tooth_log_t::TOOTH_LOG_SIZE<UINT8_MAX, "Tooth log is too big");
  static_assert(tooth_log_t::TOOTH_LOG_ITEM_BYTES == sizeof(log_entry_t::toothTime), "size mismatch");
  static_assert(tooth_log_t::COMPOSITE_LOG_ITEM_BYTES == sizeof(log_entry_t::toothTime) + sizeof(log_entry_t::flags), "size mismatch");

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
