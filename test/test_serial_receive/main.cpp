#include "../test_harness_device.h"
#include "../test_harness_native.h"
#include "../test_utils.h"
#include "globals.h"
#include "comms.h"
#include "comms_legacy.h"
#include "pages.h"
#include "sensors.h"

#include <array>
#include <initializer_list>
#include <FastCRC.h>

extern uint32_t serialReceiveStartTime;
extern void writeByteReliableBlocking(Stream &serial, byte value);

class packet_stream_t : public Stream
{
public:
    // Largest test payload is one byte beyond the target's receive capacity.
    std::array<uint8_t, TS_SERIAL_BUFFER_SIZE + 7U> input;
    std::array<uint8_t, 16U> output;
    size_t inputSize = 0;
    size_t outputSize = 0;
    size_t cursor = 0;
    size_t received = 0;
    uint8_t rejectedWrites = 0;
    int available(void) override { return received - cursor; }
    int availableForWrite(void) override { return output.size() - outputSize; }
    int peek(void) override { return available() ? input[cursor] : -1; }
    int read(void) override { return available() ? input[cursor++] : -1; }
    void flush(void) override {}
    size_t write(uint8_t value) override
    {
        if (rejectedWrites != 0U)
        {
            --rejectedWrites;
            return 0;
        }
        if (outputSize >= output.size()) { return 0; }
        output[outputSize++] = value;
        return 1;
    }
    void frame(const uint8_t *payload, size_t payloadSize)
    {
        TEST_ASSERT_TRUE(payloadSize + 6U <= input.size());
        outputSize = 0;
        cursor = 0;
        input[0] = payloadSize >> 8;
        input[1] = payloadSize;
        for (size_t i = 0; i < payloadSize; ++i) { input[i + 2U] = payload[i]; }
        FastCRC32 crc;
        uint8_t empty = 0;
        uint32_t checksum = crc.crc32(payloadSize == 0 ? &empty : payload, payloadSize);
        inputSize = payloadSize + 6U;
        for (uint8_t i = 0; i < 4U; ++i)
        {
            input[payloadSize + 2U + i] = checksum >> (24U - 8U * i);
        }
        received = inputSize;
    }
    void frame(std::initializer_list<uint8_t> payload)
    {
        frame(payload.begin(), payload.size());
    }
    template<size_t N>
    void frame(const std::array<uint8_t, N> &payload, size_t payloadSize = N)
    {
        TEST_ASSERT_TRUE(payloadSize <= N);
        frame(payload.data(), payloadSize);
    }
    void pump(void)
    {
        pPrimarySerial = this;
        currentStatus.allowLegacyComms = false;
        serialReceive();
        pPrimarySerial = &Serial;
    }
    void expect(uint8_t code)
    {
        TEST_ASSERT_TRUE(outputSize >= 3);
        TEST_ASSERT_EQUAL_UINT8(code, output[2]);
        TEST_ASSERT_EQUAL(SERIAL_INACTIVE, serialStatusFlag);
    }
};

static void test_reliable_write_retries(void)
{
    packet_stream_t port;
    port.rejectedWrites = 1U;
    writeByteReliableBlocking(port, 0x5A);
    TEST_ASSERT_EQUAL_UINT(1U, port.outputSize);
    TEST_ASSERT_EQUAL_UINT8(0x5A, port.output[0]);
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
    port.frame(payload, TS_SERIAL_BUFFER_SIZE); port.pump(); port.expect(0);
    port.frame(payload); port.pump(); port.expect(0x84);
    TEST_ASSERT_EQUAL_UINT(port.inputSize, port.cursor);
    port.frame({'C'}); port.pump(); port.expect(0);
}

static void test_fragmented_oversized_frame(void)
{
    packet_stream_t port;
    std::array<uint8_t, TS_SERIAL_BUFFER_SIZE + 1U> payload;
    payload.fill(0xFF);
    port.frame(payload);
    port.received = 66;
    port.pump();
    TEST_ASSERT_TRUE(port.outputSize == 0);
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
    port.input[port.inputSize - 1U] ^= 1U;
    port.pump(); port.expect(0x82);
    TEST_ASSERT_EQUAL_UINT8(previous, getPageValue(veSetPage, 0));
    port.frame({'C'}); port.pump(); port.expect(0);
}

static void test_oversized_frame_timeout_recovers(void)
{
    packet_stream_t port;
    std::array<uint8_t, TS_SERIAL_BUFFER_SIZE + 1U> payload;
    payload.fill(0xFF);
    port.frame(payload);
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
    port.frame(payload); port.pump(); port.expect(0);
    for (uint8_t i = 0; i < 8; ++i)
    {
        TEST_ASSERT_EQUAL_UINT8(0x55, o2CalibrationTable.values[i]);
        TEST_ASSERT_EQUAL_UINT16(i * 32U, o2CalibrationTable.axis[i]);
    }
}

void runAllTests(void)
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
}
TEST_HARNESS(runAllTests)
