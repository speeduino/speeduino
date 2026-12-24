#pragma once

#include <array>
#include <stdint.h>

template <uint16_t ReadBufferSize, uint16_t WriteBufferSize=ReadBufferSize>
class LegacyTestStream : public Stream
{
public:
  std::array<uint8_t, WriteBufferSize> writeBuffer;
  std::array<uint8_t, ReadBufferSize> readBuffer{};
  uint16_t writeIndex=0;
  uint16_t readIndex=0;
  
  size_t write(uint8_t value) override
  {
    if (writeIndex<writeBuffer.size())
    {
      writeBuffer[writeIndex] = value;
    }
    ++writeIndex;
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

  int availableForWrite() override { return writeBuffer.size()-writeIndex; }
  int available() override { return readBuffer.size() - readIndex; }
  int read() override { return readIndex < readBuffer.size() ? readBuffer[readIndex++] : -1; }
  int peek() override { return readIndex < readBuffer.size() ? readBuffer[readIndex] : -1; }
  void flush() override {}
};
