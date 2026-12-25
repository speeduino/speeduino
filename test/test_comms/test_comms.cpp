#include "../test_utils.h"
#include "test_stream.h"
#include "comms.h"
#include "comms_legacy.h"
#include "globals.h"

extern void sendToothLog(Stream &serial);
extern void sendCompositeLog(Stream &serial);

static void test_sendToothLog_full(void)
{
  StreamFake<sizeof(decoders::tooth_logger::tooth_log_t::toothHistory) + 7U> serial;
  currentStatus.toothLog.toothHistory[0] = 0x12345678UL;
  currentStatus.toothLog.toothHistory[1] = 0x9ABCDEF0UL;
  currentStatus.toothLog.toothHistoryIndex = decoders::tooth_logger::tooth_log_t::TOOTH_LOG_SIZE;
  currentStatus.toothLog.isToothLog1Full = true;
  logItemsTransmitted = 0U;

  sendToothLog(serial);

  TEST_ASSERT_EQUAL_UINT16(sizeof(decoders::tooth_logger::tooth_log_t::toothHistory) + 7U, serial.writeIndex);
  TEST_ASSERT_FALSE(currentStatus.toothLog.isToothLog1Full);
  TEST_ASSERT_EQUAL_UINT16(0U, currentStatus.toothLog.toothHistoryIndex);
  TEST_ASSERT_EQUAL_UINT16(0U, logItemsTransmitted);
  TEST_ASSERT_EQUAL(SERIAL_INACTIVE, serialStatusFlag);

  TEST_ASSERT_EQUAL_UINT8(0U, serial.writeBuffer[0]); // Return code
  TEST_ASSERT_EQUAL_UINT8(sizeof(decoders::tooth_logger::tooth_log_t::toothHistory) + 1U, serial.writeBuffer[1]); // Packet size
  // Data
  TEST_ASSERT_EQUAL_UINT8(0U, serial.writeBuffer[2]);
  TEST_ASSERT_EQUAL_UINT8(0x12U, serial.writeBuffer[3]);
  TEST_ASSERT_EQUAL_UINT8(0x34U, serial.writeBuffer[4]);
  TEST_ASSERT_EQUAL_UINT8(0x56U, serial.writeBuffer[5]);
  TEST_ASSERT_EQUAL_UINT8(0x78U, serial.writeBuffer[6]);
  TEST_ASSERT_EQUAL_UINT8(0x9AU, serial.writeBuffer[7]);
  TEST_ASSERT_EQUAL_UINT8(0xBCU, serial.writeBuffer[8]);
  TEST_ASSERT_EQUAL_UINT8(0xDEU, serial.writeBuffer[9]);
  TEST_ASSERT_EQUAL_UINT8(0xF0U, serial.writeBuffer[10]);
  // CRC`
  const uint32_t crc = 0x64FF712BU;
  TEST_ASSERT_EQUAL_MEMORY(&crc, serial.writeBuffer.data()+11, sizeof(crc));
}

static void test_sendToothLog_pads_incomplete_log(void)
{
  StreamFake<sizeof(decoders::tooth_logger::tooth_log_t::toothHistory) + 7U> serial;
  currentStatus.toothLog.toothHistory[0] = 0xA1B2C3D4UL;
  currentStatus.toothLog.toothHistoryIndex = 1U;
  currentStatus.toothLog.isToothLog1Full = false;
  logItemsTransmitted = 0U;

  sendToothLog(serial);

  TEST_ASSERT_EQUAL_UINT16(sizeof(decoders::tooth_logger::tooth_log_t::toothHistory) + 7U, serial.writeIndex);
  TEST_ASSERT_FALSE(currentStatus.toothLog.isToothLog1Full);
  TEST_ASSERT_EQUAL_UINT16(0U, currentStatus.toothLog.toothHistoryIndex);
  TEST_ASSERT_EQUAL(SERIAL_INACTIVE, serialStatusFlag);

  TEST_ASSERT_EQUAL_UINT8(0U, serial.writeBuffer[0]); // Return code
  TEST_ASSERT_EQUAL_UINT8(sizeof(decoders::tooth_logger::tooth_log_t::toothHistory) + 1U, serial.writeBuffer[1]); // Packet size
  // Data
  TEST_ASSERT_EQUAL_UINT8(0U, serial.writeBuffer[2]);
  TEST_ASSERT_EQUAL_UINT8(0xA1U, serial.writeBuffer[3]);
  TEST_ASSERT_EQUAL_UINT8(0xB2U, serial.writeBuffer[4]);
  TEST_ASSERT_EQUAL_UINT8(0xC3U, serial.writeBuffer[5]);
  TEST_ASSERT_EQUAL_UINT8(0xD4U, serial.writeBuffer[6]);
  TEST_ASSERT_EQUAL_UINT8(0U, serial.writeBuffer[7]);
  TEST_ASSERT_EQUAL_UINT8(0U, serial.writeBuffer[8]);
  TEST_ASSERT_EQUAL_UINT8(0U, serial.writeBuffer[9]);
  TEST_ASSERT_EQUAL_UINT8(0U, serial.writeBuffer[10]);
  // CRC
  const uint32_t crc = 0xB6180DDCU;
  TEST_ASSERT_EQUAL_MEMORY(&crc, serial.writeBuffer.data()+11, sizeof(crc));
}

static void test_sendToothLog_resumes_after_partial_write(void)
{
  StreamFake<sizeof(decoders::tooth_logger::tooth_log_t::toothHistory) + 7U> serial;
  currentStatus.toothLog.toothHistory[0] = 0x12345678UL;
  currentStatus.toothLog.toothHistory[1] = 0x9ABCDEF0UL;
  currentStatus.toothLog.toothHistoryIndex = decoders::tooth_logger::tooth_log_t::TOOTH_LOG_SIZE;
  currentStatus.toothLog.isToothLog1Full = true;
  logItemsTransmitted = 0U;

  constexpr uint16_t WRITE_PREFIX_SIZE = 3;
  constexpr uint16_t ONE_ITEM_SIZE = WRITE_PREFIX_SIZE + sizeof(currentStatus.toothLog.toothHistory[0]);
  {
    StreamFake<ONE_ITEM_SIZE> serial;
    sendToothLog(serial);

    TEST_ASSERT_EQUAL_UINT16(7U, serial.writeIndex);
    TEST_ASSERT_EQUAL_UINT8(1U, logItemsTransmitted);
    TEST_ASSERT_EQUAL(SERIAL_TRANSMIT_TOOTH_INPROGRESS, serialStatusFlag);
    TEST_ASSERT_TRUE(currentStatus.toothLog.isToothLog1Full);
  }

  constexpr uint16_t WRITE_POSTFIX_SIZE = sizeof(uint32_t);
  constexpr uint16_t ALL_ITEM_SIZE = WRITE_PREFIX_SIZE + sizeof(currentStatus.toothLog.toothHistory) + WRITE_POSTFIX_SIZE;
  {
    StreamFake<ALL_ITEM_SIZE-ONE_ITEM_SIZE> serial;
    sendToothLog(serial);

    TEST_ASSERT_EQUAL_UINT16(serial.writeBuffer.size(), serial.writeIndex);
    TEST_ASSERT_FALSE(currentStatus.toothLog.isToothLog1Full);
    TEST_ASSERT_EQUAL_UINT16(0U, currentStatus.toothLog.toothHistoryIndex);
    TEST_ASSERT_EQUAL_UINT16(0U, logItemsTransmitted);
    TEST_ASSERT_EQUAL(SERIAL_INACTIVE, serialStatusFlag);
  }
}

static void test_sendCompositeLog_full(void)
{
  StreamFake<sizeof(decoders::tooth_logger::tooth_log_t::toothHistory) + sizeof(decoders::tooth_logger::tooth_log_t::compositeLogHistory) + 7U> serial;
  currentStatus.toothLog.toothHistory[0] = 0x01020304UL;
  currentStatus.toothLog.toothHistory[1] = 0x11223344UL;
  currentStatus.toothLog.compositeLogHistory[0] = 0xA5U;
  currentStatus.toothLog.compositeLogHistory[1] = 0x5AU;
  currentStatus.toothLog.toothHistoryIndex = decoders::tooth_logger::tooth_log_t::TOOTH_LOG_SIZE;
  currentStatus.toothLog.isToothLog1Full = true;
  logItemsTransmitted = 0U;

  sendCompositeLog(serial);

  TEST_ASSERT_EQUAL_UINT16(sizeof(decoders::tooth_logger::tooth_log_t::toothHistory) + sizeof(decoders::tooth_logger::tooth_log_t::compositeLogHistory) + 7U, serial.writeIndex);
  TEST_ASSERT_FALSE(currentStatus.toothLog.isToothLog1Full);
  TEST_ASSERT_EQUAL_UINT16(0U, currentStatus.toothLog.toothHistoryIndex);
  TEST_ASSERT_EQUAL_UINT16(0U, logItemsTransmitted);
  TEST_ASSERT_EQUAL(SERIAL_INACTIVE, serialStatusFlag);

  TEST_ASSERT_EQUAL_UINT8(0U, serial.writeBuffer[0]); // Return code
  TEST_ASSERT_EQUAL_UINT8(sizeof(decoders::tooth_logger::tooth_log_t::toothHistory) + sizeof(decoders::tooth_logger::tooth_log_t::compositeLogHistory) + 1U, serial.writeBuffer[1]); // Packet size
  // Data
  TEST_ASSERT_EQUAL_UINT8(0U, serial.writeBuffer[2]);
  TEST_ASSERT_EQUAL_UINT8(0x01U, serial.writeBuffer[3]);
  TEST_ASSERT_EQUAL_UINT8(0x02U, serial.writeBuffer[4]);
  TEST_ASSERT_EQUAL_UINT8(0x03U, serial.writeBuffer[5]);
  TEST_ASSERT_EQUAL_UINT8(0x04U, serial.writeBuffer[6]);
  TEST_ASSERT_EQUAL_UINT8(0xA5U, serial.writeBuffer[7]);
  TEST_ASSERT_EQUAL_UINT8(0x11U, serial.writeBuffer[8]);
  TEST_ASSERT_EQUAL_UINT8(0x22U, serial.writeBuffer[9]);
  TEST_ASSERT_EQUAL_UINT8(0x33U, serial.writeBuffer[10]);
  TEST_ASSERT_EQUAL_UINT8(0x44U, serial.writeBuffer[11]);
  TEST_ASSERT_EQUAL_UINT8(0x5AU, serial.writeBuffer[12]);
  // CRC
  const uint32_t crc = 0x5CE19FF7U;
  TEST_ASSERT_EQUAL_MEMORY(&crc, serial.writeBuffer.data()+13, sizeof(crc));
}

static void test_sendCompositeLog_pads_incomplete_log(void)
{
  StreamFake<sizeof(decoders::tooth_logger::tooth_log_t::toothHistory) + sizeof(decoders::tooth_logger::tooth_log_t::compositeLogHistory) + 7U> serial;
  currentStatus.toothLog.toothHistory[0] = 0xA1B2C3D4UL;
  currentStatus.toothLog.toothHistoryIndex = 1U;
  currentStatus.toothLog.compositeLogHistory[0] = 0x7EU;
  currentStatus.toothLog.isToothLog1Full = false;
  logItemsTransmitted = 0U;

  sendCompositeLog(serial);
  
  TEST_ASSERT_FALSE(currentStatus.toothLog.isToothLog1Full);
  TEST_ASSERT_EQUAL_UINT16(0U, currentStatus.toothLog.toothHistoryIndex);
  TEST_ASSERT_EQUAL(SERIAL_INACTIVE, serialStatusFlag);
  TEST_ASSERT_EQUAL_UINT16(sizeof(decoders::tooth_logger::tooth_log_t::toothHistory) + sizeof(decoders::tooth_logger::tooth_log_t::compositeLogHistory) + 7U, serial.writeIndex);

  TEST_ASSERT_EQUAL_UINT8(0U, serial.writeBuffer[0]); // Return code
  TEST_ASSERT_EQUAL_UINT8(sizeof(decoders::tooth_logger::tooth_log_t::toothHistory) + sizeof(decoders::tooth_logger::tooth_log_t::compositeLogHistory) + 1U, serial.writeBuffer[1]); // Packet size
  // Data
  TEST_ASSERT_EQUAL_UINT8(0x0U, serial.writeBuffer[2]);
  TEST_ASSERT_EQUAL_UINT8(0xA1U, serial.writeBuffer[3]);
  TEST_ASSERT_EQUAL_UINT8(0xB2U, serial.writeBuffer[4]);
  TEST_ASSERT_EQUAL_UINT8(0xC3U, serial.writeBuffer[5]);
  TEST_ASSERT_EQUAL_UINT8(0xD4U, serial.writeBuffer[6]);
  TEST_ASSERT_EQUAL_UINT8(0x7EU, serial.writeBuffer[7]);
  TEST_ASSERT_EQUAL_UINT8(0xA1U, serial.writeBuffer[8]);
  TEST_ASSERT_EQUAL_UINT8(0xB2U, serial.writeBuffer[9]);
  TEST_ASSERT_EQUAL_UINT8(0xC3U, serial.writeBuffer[10]);
  TEST_ASSERT_EQUAL_UINT8(0xD4U, serial.writeBuffer[11]);
  TEST_ASSERT_EQUAL_UINT8(0U, serial.writeBuffer[12]);

  // CRC
  const uint32_t crc = 0x1E2B835DU;
  TEST_ASSERT_EQUAL_MEMORY(&crc, serial.writeBuffer.data()+13, sizeof(crc));
}

static void test_sendCompositeLog_resumes_after_partial_write(void)
{
  StreamFake<sizeof(decoders::tooth_logger::tooth_log_t::toothHistory) + sizeof(decoders::tooth_logger::tooth_log_t::compositeLogHistory) + 7U> serial;
  currentStatus.toothLog.toothHistory[0] = 0x01020304UL;
  currentStatus.toothLog.toothHistory[1] = 0x11223344UL;
  currentStatus.toothLog.compositeLogHistory[0] = 0xA5U;
  currentStatus.toothLog.compositeLogHistory[1] = 0x5AU;
  currentStatus.toothLog.toothHistoryIndex = decoders::tooth_logger::tooth_log_t::TOOTH_LOG_SIZE;
  currentStatus.toothLog.isToothLog1Full = true;
  logItemsTransmitted = 0U;

  constexpr uint16_t WRITE_PREFIX_SIZE = 3;
  constexpr uint16_t ONE_ITEM_SIZE = WRITE_PREFIX_SIZE + sizeof(currentStatus.toothLog.toothHistory[0]) + sizeof(currentStatus.toothLog.compositeLogHistory[0]);
  {
    StreamFake<ONE_ITEM_SIZE> serial;

    sendCompositeLog(serial);

    TEST_ASSERT_EQUAL_UINT16(serial.writeBuffer.size(), serial.writeIndex);
    TEST_ASSERT_EQUAL_UINT8(1U, logItemsTransmitted);
    TEST_ASSERT_EQUAL(SERIAL_TRANSMIT_COMPOSITE_INPROGRESS, serialStatusFlag);
    TEST_ASSERT_TRUE(currentStatus.toothLog.isToothLog1Full);
  }

  constexpr uint16_t WRITE_POSTFIX_SIZE = sizeof(uint32_t);
  constexpr uint16_t ALL_ITEM_SIZE = WRITE_PREFIX_SIZE + sizeof(currentStatus.toothLog.toothHistory) + sizeof(currentStatus.toothLog.compositeLogHistory) + WRITE_POSTFIX_SIZE;
  {
    StreamFake<ALL_ITEM_SIZE-ONE_ITEM_SIZE> serial;
    sendCompositeLog(serial);

    TEST_ASSERT_EQUAL_UINT16(serial.writeBuffer.size(), serial.writeIndex);
    TEST_ASSERT_FALSE(currentStatus.toothLog.isToothLog1Full);
    TEST_ASSERT_EQUAL_UINT16(0U, currentStatus.toothLog.toothHistoryIndex);
    TEST_ASSERT_EQUAL_UINT16(0U, logItemsTransmitted);
    TEST_ASSERT_EQUAL(SERIAL_INACTIVE, serialStatusFlag);
  }
}

void testComms(void)
{
  SET_UNITY_FILENAME()
  {
    RUN_TEST_P(test_sendToothLog_full);
    RUN_TEST_P(test_sendToothLog_pads_incomplete_log);
    RUN_TEST_P(test_sendToothLog_resumes_after_partial_write);
    RUN_TEST_P(test_sendCompositeLog_full);
    RUN_TEST_P(test_sendCompositeLog_pads_incomplete_log);
    RUN_TEST_P(test_sendCompositeLog_resumes_after_partial_write);
  }
}