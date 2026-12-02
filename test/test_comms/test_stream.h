#pragma once

#include <array>
#include <stdint.h>

template <uint16_t BufferSize>
class LegacyTestStream : public Stream
{
public:
  std::array<uint8_t, BufferSize> bytes;
  std::array<uint8_t, BufferSize> inputBytes{};
  uint16_t index=0;
  uint16_t inputIndex=0;
  uint16_t inputLength=0;
  uint16_t writable=1024;

  size_t write(uint8_t value) override
  {
    if (index<bytes.size())
    {
      bytes[index] = value;
    }
    ++index;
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
  int available() override { return inputLength - inputIndex; }
  int read() override { return inputIndex < inputLength ? inputBytes[inputIndex++] : -1; }
  int peek() override { return inputIndex < inputLength ? inputBytes[inputIndex] : -1; }
  void flush() override {}
};
