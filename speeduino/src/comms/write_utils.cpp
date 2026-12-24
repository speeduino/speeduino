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


/** @brief Send as much data as possible without blocking the caller
 * @return Number of bytes sent
 */
uint16_t writeNonBlocking(Stream &serial, const byte *buffer, size_t length)
{
  uint16_t bytesTransmitted = 0;

  while (bytesTransmitted<length 
        && serial.availableForWrite() != 0 
        // Just in case
        && serial.write(buffer[bytesTransmitted]) == 1)
  {
    bytesTransmitted++;
  }

  return bytesTransmitted;

  // This doesn't work on Teensy.
  // See https://github.com/PaulStoffregen/cores/issues/10#issuecomment-61514955
  // size_t capacity = min((size_t)Serial.availableForWrite(), length);
  // return Serial.write(buffer, capacity);
}

/** @brief Write a uint32_t to Serial without blocking the caller
 * @return Number of bytes sent
 */
size_t writeNonBlocking(Stream &serial, size_t start, uint32_t value)
{
  value = reverse_bytes(value);
  const byte *pBuffer = (const byte*)&value;
  return writeNonBlocking(serial, pBuffer+start, sizeof(value)-start); //cppcheck-suppress misra-c2012-17.2
}
