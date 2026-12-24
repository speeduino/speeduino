#include <type_traits>
#include "read_utils.h"
#include "timeout.h"

#pragma GCC optimize ("Os") 

uint16_t readU16BigEndian(Stream &serial)
{
  byte hi = (byte)serial.read();
  return makeWord(hi, serial.read());
}

static void readSerialTimeout(Stream &serial, char *buffer, size_t length) {
  // Teensy 3.5: Serial.available() should only be used as a boolean test
  // See https://www.pjrc.com/teensy/td_serial.html#singlebytepackets
  while( (length > 0U) && (!hasReceiveTimedOut()) )
  {
    if(serial.available() != 0) { buffer[--length] = (byte)serial.read(); } 
  }
}

/**
 * @brief Reads an integral value in native byte order, with timeout
 *
 * @tparam TIntegral The integral type, e.g. uint16_t
 * @param serial The stream to read from
 * @return The value read, or 0 on timeout (check hasReceiveTimedOut())
 */
template <typename TIntegral>
static TIntegral readSerialIntegralTimeout(Stream &serial)
{
  static_assert(std::is_integral<TIntegral>::value, "integral types only");
  TIntegral value{};
  readSerialTimeout(serial, reinterpret_cast<char*>(&value), sizeof(value));
  return hasReceiveTimedOut() ? TIntegral() : value;
}

uint16_t readU16BigEndianTimeout(Stream &serial)
{
  return readSerialIntegralTimeout<uint16_t>(serial);
}

uint32_t readU32BigEndianTimeout(Stream &serial)
{
  return readSerialIntegralTimeout<uint32_t>(serial);
}

void drain(Stream &serial, uint16_t count)
{
  while (count>0)
  {
    (void)serial.read();
    --count;
  }
}

void flushRXbuffer(Stream &serial)
{
  while (serial.available() > 0) { (void)serial.read(); }
}
