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
 * @brief Reads an integral type, timing out if necessary
 * 
 * @tparam TIntegral The integral type. E.g. uint16_t 
 */
template <typename TIntegral>
static __attribute__((noinline)) TIntegral readSerialIntegralTimeout(Stream &serial) 
{
  // We use type punning to read into a buffer and convert to the appropriate type
  union {
    char raw[sizeof(TIntegral)];
    TIntegral value;
  } buffer;
  readSerialTimeout(serial, buffer.raw, sizeof(buffer.raw));

  if(hasReceiveTimedOut()) {
    return TIntegral();
  }
  return buffer.value;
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
  while (serial.available() > 0) { serial.read(); }
}
