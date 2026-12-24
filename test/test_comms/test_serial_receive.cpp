#include "../test_utils.h"
#include "globals.h"
#include "comms.h"
#include "src/comms/write_utils.h"
#include "comms_legacy.h"
#include "pages.h"
#include "sensors.h"
#include "test_stream.h"
#include <array>
#include <initializer_list>
#include <FastCRC.h>

extern uint32_t serialReceiveStartTime;

class packet_stream_t : public StreamFake<TS_SERIAL_BUFFER_SIZE + 7U, 16>
{
public:
    size_t inputSize = 0;
    size_t received = 0;
    int available(void) override { return received - readIndex; }

    template <typename TIter>
    void frame(TIter payloadBegin, TIter payloadEnd)
    {
      auto payloadSize = std::distance(payloadBegin, payloadEnd);
      inputSize = payloadSize + 6U;

      TEST_ASSERT_TRUE(inputSize <= readBuffer.size());
        writeIndex = 0;
        readIndex = 0;
        readBuffer[0] = payloadSize >> 8;
        readBuffer[1] = payloadSize;

      std::copy(payloadBegin, payloadEnd, std::next(readBuffer.begin(), 2));

        FastCRC32 crc;
        uint8_t empty = 0;
      uint32_t checksum = crc.crc32(payloadSize == 0 ? &empty : payloadBegin, payloadSize);
        for (uint8_t i = 0; i < 4U; ++i)
        {
            readBuffer[payloadSize + 2U + i] = checksum >> (24U - 8U * i);
        }
        received = inputSize;
    }
    void frame(std::initializer_list<uint8_t> payload)
    {
        frame(payload.begin(), payload.end());
    }

    void pump(void)
    {
        currentStatus.allowLegacyComms = false;
        serialReceive(*this); 
    }
    void expect(uint8_t code)
    {
        TEST_ASSERT_TRUE(writeIndex >= 3);
        TEST_ASSERT_EQUAL_UINT8(code, writeBuffer[2]);
        TEST_ASSERT_EQUAL(SERIAL_INACTIVE, serialStatusFlag);
    }
};

static void test_reliable_write_retries(void)
{
    packet_stream_t port;
    port.rejectedWrites = 1U;
    writeByteReliableBlocking(port, 0x5A);
    TEST_ASSERT_EQUAL_UINT(1U, port.writeIndex);
    TEST_ASSERT_EQUAL_UINT8(0x5A, port.writeBuffer[0]);
    TEST_ASSERT_EQUAL_UINT8(0U, port.rejectedWrites);
}

static void test_empty_frame(void)
{
    packet_stream_t port;
    port.frame({}); port.pump(); port.expect(0x84);
}

static void test_capacity_boundary(void)
{
    packet_stream_t port;
    std::array<uint8_t, TS_SERIAL_BUFFER_SIZE + 1U> payload {};
    payload[0] = 'C';
    port.frame(std::begin(payload), std::next(std::begin(payload), TS_SERIAL_BUFFER_SIZE)); port.pump(); port.expect(0);
    
    port.frame(std::begin(payload), std::end(payload)); port.pump(); port.expect(0x84);
    TEST_ASSERT_EQUAL_UINT(port.inputSize, port.readIndex);
    port.frame({'C'}); port.pump(); port.expect(0);
}

static void test_fragmented_oversized_frame(void)
{
    packet_stream_t port;
    std::array<uint8_t, TS_SERIAL_BUFFER_SIZE + 1U> payload;
    payload.fill(0xFF);
    port.frame(std::begin(payload), std::end(payload));
    port.received = 66;
    port.pump();
    TEST_ASSERT_TRUE(port.writeIndex == 0);
    TEST_ASSERT_EQUAL(SERIAL_RECEIVE_INPROGRESS, serialStatusFlag);
    port.received = port.inputSize;
    port.pump(); port.expect(0x84);
    port.frame({'C'}); port.pump(); port.expect(0);
}

static void test_bad_crc_does_not_write_and_recovers(void)
{
    packet_stream_t port;
    const uint8_t previous = getPageValue(veSetPage, 0);
    port.frame({'M', 0, veSetPage, 0, 0, 1, 0, static_cast<uint8_t>(previous ^ 0xFF)});
    port.readBuffer[port.inputSize - 1U] ^= 1U;
    port.pump(); port.expect(0x82);
    TEST_ASSERT_EQUAL_UINT8(previous, getPageValue(veSetPage, 0));
    port.frame({'C'}); port.pump(); port.expect(0);
}

static void test_oversized_frame_timeout_recovers(void)
{
    packet_stream_t port;
    std::array<uint8_t, TS_SERIAL_BUFFER_SIZE + 1U> payload;
    payload.fill(0xFF);
    port.frame(std::begin(payload), std::end(payload));
    port.received = 66;
    port.pump();
    TEST_ASSERT_EQUAL(SERIAL_RECEIVE_INPROGRESS, serialStatusFlag);
    // Expire the existing 400 ms receive timeout without a wall-clock sleep.
    serialReceiveStartTime = millis() - 401U;
    port.pump(); port.expect(0x80);
    port.frame({'C'}); port.pump(); port.expect(0);
}

static void test_short_command_headers(void)
{
    packet_stream_t port;
    const char commands[] = {'b', 'B', 'd', 'E', 'k', 'M', 'p', 'r', 't', 'w'};
    for (char command : commands)
    {
        port.frame({static_cast<uint8_t>(command)});
        port.pump(); port.expect(0x84);
    }
}

static void test_page_write_requires_received_bytes(void)
{
    packet_stream_t port;
    const uint8_t previous = getPageValue(veSetPage, 0);
    port.frame({'M', 0, veSetPage, 0, 0, 2, 0, 0x5A});
    port.pump(); port.expect(0x84);
    TEST_ASSERT_EQUAL_UINT8(previous, getPageValue(veSetPage, 0));
    port.frame({'M', 0, veSetPage, 0, 0, 1, 0, 0x5A});
    port.pump(); port.expect(0);
    TEST_ASSERT_EQUAL_UINT8(0x5A, getPageValue(veSetPage, 0));
    setPageValue(veSetPage, 0, previous);
}

static void test_calibration_bounds(void)
{
    packet_stream_t port;
    const uint8_t previous = o2CalibrationTable.values[0];
    port.frame({'t', 0, 2, 4, 0, 0, 1, 0x55}); // offset 1024, length 1
    port.pump(); port.expect(0x84);
    port.frame({'t', 0, 2, 3, 255, 0, 2, 0x55, 0x55}); // crosses 1024
    port.pump(); port.expect(0x84);
    port.frame({'t', 0, 2, 0, 0, 0, 0}); // empty calibration chunk
    port.pump(); port.expect(0x84);
    port.frame({'t', 0, 2, 0, 0, 0, 32}); // absent body
    port.pump(); port.expect(0x84);
    port.frame({'t', 0, 0, 0, 0, 0, 64}); // truncated CLT calibration
    port.pump(); port.expect(0x84);
    TEST_ASSERT_EQUAL_UINT8(previous, o2CalibrationTable.values[0]);
}

static void test_valid_first_calibration_chunk(void)
{
    packet_stream_t port;
    std::array<uint8_t, 263U> payload;
    payload.fill(0x55);
    payload[0] = 't'; payload[1] = 0; payload[2] = 2;
    payload[3] = 0; payload[4] = 0; payload[5] = 1; payload[6] = 0;
    port.frame(std::begin(payload), std::end(payload)); port.pump(); port.expect(0);
    for (uint8_t i = 0; i < 8; ++i)
    {
        TEST_ASSERT_EQUAL_UINT8(0x55, o2CalibrationTable.values[i]);
        TEST_ASSERT_EQUAL_UINT16(i * 32U, o2CalibrationTable.axis[i]);
    }
}

static void test_discard_DTR(void)
{
  StreamFake<1, 0> serial;
  serial.readBuffer[0] = 0xF0;

  serialStatusFlag = SERIAL_INACTIVE;
  serialReceive(serial);

  TEST_ASSERT_EQUAL_UINT8(1, serial.readIndex);
  TEST_ASSERT_EQUAL_UINT8(0, serial.writeIndex);
  TEST_ASSERT_EQUAL(SERIAL_INACTIVE, serialStatusFlag);
}

static void test_legacy_inprogress(void)
{
  currentStatus.allowLegacyComms = true;
  {
    StreamFake<1, 1> serial;
    serial.readBuffer[0] = 'd';
    serialReceive(serial);

    TEST_ASSERT_EQUAL_UINT8(1, serial.readIndex);
    TEST_ASSERT_EQUAL_UINT8(0, serial.writeIndex);
    TEST_ASSERT_EQUAL(SERIAL_COMMAND_INPROGRESS_LEGACY, serialStatusFlag);
  }

  {
    StreamFake<2, 4> serial;
    serial.readBuffer[0] = 0;
    serial.readBuffer[1] = 1;
    serialReceive(serial);
    TEST_ASSERT_EQUAL_UINT8(2, serial.readIndex);
    TEST_ASSERT_EQUAL_UINT8(4, serial.writeIndex);
    TEST_ASSERT_EQUAL(SERIAL_INACTIVE, serialStatusFlag);
  }
}

static void test_F(void)
{
  StreamFake<1, 3> serial;
  serial.readBuffer[0] = 'F';

  serialStatusFlag = SERIAL_INACTIVE;
  serialReceive(serial);

  TEST_ASSERT_EQUAL_UINT8(1, serial.readIndex);
  TEST_ASSERT_EQUAL_UINT8(3, serial.writeIndex);
  TEST_ASSERT_EQUAL(SERIAL_INACTIVE, serialStatusFlag);
  TEST_ASSERT_EQUAL_UINT8('0', serial.writeBuffer[0]);
  TEST_ASSERT_EQUAL_UINT8('0', serial.writeBuffer[1]);
  TEST_ASSERT_EQUAL_UINT8('2', serial.writeBuffer[2]);
}

void testSerialReceive(void)
{
  SET_UNITY_FILENAME()
  {
    RUN_TEST_P(test_reliable_write_retries);
    RUN_TEST_P(test_empty_frame);
    RUN_TEST_P(test_capacity_boundary);
    RUN_TEST_P(test_fragmented_oversized_frame);
    RUN_TEST_P(test_bad_crc_does_not_write_and_recovers);
    RUN_TEST_P(test_oversized_frame_timeout_recovers);
    RUN_TEST_P(test_short_command_headers);
    RUN_TEST_P(test_page_write_requires_received_bytes);
    RUN_TEST_P(test_calibration_bounds);
    RUN_TEST_P(test_valid_first_calibration_chunk);
    RUN_TEST_P(test_discard_DTR);
    RUN_TEST_P(test_legacy_inprogress);
    RUN_TEST_P(test_F);
  }
}
