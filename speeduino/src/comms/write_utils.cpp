#include "write_utils.h"

#pragma GCC optimize ("Os") 

void writeByteReliableBlocking(Stream &serial, byte value) 
{
  // Some platforms (I'm looking at you Teensy 3.5) do not mimic the Arduino 1.0
  // contract which synchronously blocks. 
  // https://github.com/PaulStoffregen/cores/blob/master/teensy3/usb_primarySerial.c#L215
  do
  {
    // LCOV_EXCL_BR_START
    // Hardware backpressure is outside the framed-stream tests.
    while (!serial.availableForWrite()) { /* Wait for the buffer to free up space */ }
    // LCOV_EXCL_BR_STOP
  } while (serial.write(value) != 1U);
}

uint32_t writeLittleEndian(Stream &serial, uint32_t value)
{
  writeByteReliableBlocking(serial, static_cast<byte>(value));
  writeByteReliableBlocking(serial, static_cast<byte>(value >> 8U));
  writeByteReliableBlocking(serial, static_cast<byte>(value >> 16U));
  writeByteReliableBlocking(serial, static_cast<byte>(value >> 24U));
  return value;
}

uint16_t writeLittleEndian(Stream &serial, uint16_t value)
{
  writeByteReliableBlocking(serial, static_cast<byte>(value));
  writeByteReliableBlocking(serial, static_cast<byte>(value >> 8U));
  return value;
}

int16_t writeLittleEndian(Stream &serial, int16_t value)
{
  writeByteReliableBlocking(serial, static_cast<byte>(value));
  writeByteReliableBlocking(serial, static_cast<byte>(value >> 8U));
  return value;
}

void fill(Stream &serial, uint16_t count, char fill)
{
  while (count>0)
  {
    writeByteReliableBlocking(serial, fill);
    --count;
  }
}