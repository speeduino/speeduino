#include "read_utils.h"

#pragma GCC optimize ("Os") 

uint16_t readU16BigEndian(Stream &serial)
{
  byte hi = (byte)serial.read();
  return makeWord(hi, serial.read());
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
