#pragma once

#include <array>
#include <stdint.h>

template <uint16_t BufferSize>
class LegacyTestStream : public Stream
{
public:
  std::array<uint8_t, BufferSize> writeBuffer;
  std::array<uint8_t, BufferSize> readBuffer{};
  uint16_t writeIndex=0;
  uint16_t readIndex=0;
  uint16_t inputLength=0;
  uint16_t writable=1024;

  size_t write(uint8_t value) override
  {
    if (writeIndex<writeBuffer.size())
    {
      writeBuffer[writeIndex] = value;
    }
    ++writeIndex;
    if (writable > 0) { --writable; }
    return 1;
  }

  size_t write(const uint8_t *buffer, size_t size) override
  {
    for (size_t i = 0U; i < size; ++i)
    {
      write(buffer[i]);
    }
    return size;
  }

  int availableForWrite() override { return writable; }
  int available() override { return inputLength - readIndex; }
  int read() override { return readIndex < inputLength ? readBuffer[readIndex++] : -1; }
  int peek() override { return readIndex < inputLength ? readBuffer[readIndex] : -1; }
  void flush() override {}
};
