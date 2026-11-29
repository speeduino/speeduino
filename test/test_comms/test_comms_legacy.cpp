#include <array>
#include "../test_utils.h"
#include "comms.h"
#include "comms_legacy.h"
#include "globals.h"
#include "statuses.h"
#include "scheduler_fuel_controller.h"
#include "logger.h"

extern void sendValuesLegacy(Stream &serial, const statuses &current);

template <uint16_t BufferSize>
class LegacyTestStream : public Stream
{
public:
  std::array<uint8_t, BufferSize> bytes;
  uint16_t index=0;
  int writable=1024;

  size_t write(uint8_t value) override
  {
    bytes[index] = value;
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
  int available() override { return 0; }
  int read() override { return -1; }
  int peek() override { return -1; }
  void flush() override {}
};

static void test_sendValuesLegacy(void)
{
  statuses current;
  current.secl = 0x5AU;
  current.RPM = 1234U;
  current.advance = 25;
  current.nSquirts = 3U;
  current.afrTarget = 147U;
  current.baro = 101U;
  current.MAP = 240U;
  current.IAT = 35U;
  current.coolant = 90U;
  current.TPS = 75U;
  current.battery10 = 145U;
  current.O2 = 128U;
  current.O2_2 = 129U;
  current.egoCorrection = 105U;
  current.iatCorrection = 110U;
  current.wueCorrection = 115U;
  current.corrections = 98U;
  current.VE = 82U;
  current.VE2 = 83U;
  current.tpsDOT = -123;
  current.mapDOT = 456;
  current.dwell = 15U;
  current.fuelLoad = 287U;
  current.advance1 = 20;
  current.advance2 = 21;

  fuelSchedule1.pw = 0x1234U;
  fuelSchedule2.pw = 0x5678U;

  LegacyTestStream<120> serial;
  sendValuesLegacy(serial, current);

  TEST_ASSERT_EQUAL_UINT16(114U, serial.index);
  TEST_ASSERT_EQUAL_UINT8(0x00U, serial.bytes[0]);
  TEST_ASSERT_EQUAL_UINT8(0x5AU, serial.bytes[1]);
  TEST_ASSERT_EQUAL_UINT8(0x12U, serial.bytes[2]);
  TEST_ASSERT_EQUAL_UINT8(0x34U, serial.bytes[3]);
  TEST_ASSERT_EQUAL_UINT8(0x56U, serial.bytes[4]);
  TEST_ASSERT_EQUAL_UINT8(0x78U, serial.bytes[5]);
  TEST_ASSERT_EQUAL_UINT8(0x04U, serial.bytes[6]);
  TEST_ASSERT_EQUAL_UINT8(0xD2U, serial.bytes[7]);
  TEST_ASSERT_EQUAL_UINT8(0x00U, serial.bytes[8]);
  TEST_ASSERT_EQUAL_UINT8(0xFAU, serial.bytes[9]);
  TEST_ASSERT_EQUAL_UINT8(3U, serial.bytes[10]);
  TEST_ASSERT_EQUAL_UINT8(buildEngineStatus(current), serial.bytes[11]);
  TEST_ASSERT_EQUAL_UINT8(147U, serial.bytes[12]);
  TEST_ASSERT_EQUAL_UINT8(147U, serial.bytes[13]);
  TEST_ASSERT_EQUAL_UINT8(99U, serial.bytes[14]);
  TEST_ASSERT_EQUAL_UINT8(99U, serial.bytes[15]);

  TEST_ASSERT_EQUAL_UINT8(0x03U, serial.bytes[16]);
  TEST_ASSERT_EQUAL_UINT8(0xF2U, serial.bytes[17]);
  TEST_ASSERT_EQUAL_UINT8(0x09U, serial.bytes[18]);
  TEST_ASSERT_EQUAL_UINT8(0x60U, serial.bytes[19]);
  TEST_ASSERT_EQUAL_UINT8(0x01U, serial.bytes[20]);
  TEST_ASSERT_EQUAL_UINT8(0x5EU, serial.bytes[21]);
  TEST_ASSERT_EQUAL_UINT8(0x03U, serial.bytes[22]);
  TEST_ASSERT_EQUAL_UINT8(0x84U, serial.bytes[23]);
  TEST_ASSERT_EQUAL_UINT8(0x02U, serial.bytes[24]);
  TEST_ASSERT_EQUAL_UINT8(0xEEU, serial.bytes[25]);

  TEST_ASSERT_EQUAL_UINT8(0xFFU, serial.bytes[58]);
  TEST_ASSERT_EQUAL_UINT8(0x85U, serial.bytes[59]);
  TEST_ASSERT_EQUAL_UINT8(0x01U, serial.bytes[60]);
  TEST_ASSERT_EQUAL_UINT8(0xC8U, serial.bytes[61]);
  TEST_ASSERT_EQUAL_UINT8(0x00U, serial.bytes[62]);
  TEST_ASSERT_EQUAL_UINT8(0x96U, serial.bytes[63]);
  TEST_ASSERT_EQUAL_UINT8(99U, serial.bytes[64]);
  TEST_ASSERT_EQUAL_UINT8(99U, serial.bytes[65]);
  TEST_ASSERT_EQUAL_UINT8(0x36U, serial.bytes[66]);
  TEST_ASSERT_EQUAL_UINT8(99U, serial.bytes[67]);
  TEST_ASSERT_EQUAL_UINT8(99U, serial.bytes[68]);
  TEST_ASSERT_EQUAL_UINT8(99U, serial.bytes[69]);
  TEST_ASSERT_EQUAL_UINT8(0x00U, serial.bytes[70]);
  TEST_ASSERT_EQUAL_UINT8(0xC8U, serial.bytes[71]);
  TEST_ASSERT_EQUAL_UINT8(0x00U, serial.bytes[72]);
  TEST_ASSERT_EQUAL_UINT8(0xD2U, serial.bytes[73]);

  for (size_t i = 74; i < serial.index; ++i)
  {
    TEST_ASSERT_EQUAL_UINT8(99U, serial.bytes[i]);
  }
}

static uint8_t testLogValue(uint16_t offset)
{
  return static_cast<uint8_t>(offset + 0x10U);
}

static void test_sendValues(void)
{
  LegacyTestStream<8> serial;
  SerialStatus status = SERIAL_COMMAND_INPROGRESS_LEGACY;
  firstCommsRequest = true;
  currentStatus.secl = 42U;
  currentStatus.vssUiRefresh = true;

  sendValues(4U, 3U, 0x31U, serial, status, testLogValue);

  TEST_ASSERT_EQUAL_UINT16(3U, serial.index);
  TEST_ASSERT_EQUAL_UINT8(0x14U, serial.bytes[0]);
  TEST_ASSERT_EQUAL_UINT8(0x15U, serial.bytes[1]);
  TEST_ASSERT_EQUAL_UINT8(0x16U, serial.bytes[2]);
  TEST_ASSERT_EQUAL(SERIAL_INACTIVE, status);
  TEST_ASSERT_FALSE(firstCommsRequest);
  TEST_ASSERT_EQUAL_UINT8(0U, currentStatus.secl);
  TEST_ASSERT_FALSE(currentStatus.vssUiRefresh);
}

static void test_sendPage(void)
{
  configPage2.aseTaperTime = 0xA1U;
  configPage2.aeColdPct = 0xB2U;
  configPage2.reqFuel = 0xC3U;

  LegacyTestStream<sizeof(configPage2)> serial;
  Stream * const previousPrimarySerial = pPrimarySerial;
  pPrimarySerial = &serial;
  sendPage();
  pPrimarySerial = previousPrimarySerial;

  TEST_ASSERT_EQUAL_UINT16(sizeof(configPage2), serial.index);
  TEST_ASSERT_EQUAL_MEMORY(&configPage2, serial.bytes.data(), sizeof(configPage2));
  TEST_ASSERT_EQUAL_UINT8(0xA1U, serial.bytes[0]);
  TEST_ASSERT_EQUAL_UINT8(0xB2U, serial.bytes[1]);
  TEST_ASSERT_EQUAL_UINT8(0xC3U, serial.bytes[24]);
}

static void test_sendToothLog_legacy_full(void)
{
  LegacyTestStream<sizeof(toothHistory)> serial;
  toothHistory[0] = 0xAABBCCDDUL;
  toothHistory[1] = 0x12345678UL;
  toothHistoryIndex = 2U;
  currentStatus.isToothLog1Full = true;

  Stream * const previousPrimarySerial = pPrimarySerial;
  pPrimarySerial = &serial;
  sendToothLog_legacy(1U);
  pPrimarySerial = previousPrimarySerial;

  TEST_ASSERT_EQUAL_UINT16(4U, serial.index);
  TEST_ASSERT_EQUAL_UINT8(0x12U, serial.bytes[0]);
  TEST_ASSERT_EQUAL_UINT8(0x34U, serial.bytes[1]);
  TEST_ASSERT_EQUAL_UINT8(0x56U, serial.bytes[2]);
  TEST_ASSERT_EQUAL_UINT8(0x78U, serial.bytes[3]);
  TEST_ASSERT_FALSE(currentStatus.isToothLog1Full);
  TEST_ASSERT_EQUAL_UINT16(0U, toothHistoryIndex);
  TEST_ASSERT_EQUAL(SERIAL_INACTIVE, serialStatusFlag);
}

static void test_sendToothLog_legacy_empty(void)
{
  LegacyTestStream<sizeof(toothHistory)> serial;
  currentStatus.isToothLog1Full = false;

  Stream * const previousPrimarySerial = pPrimarySerial;
  pPrimarySerial = &serial;
  sendToothLog_legacy(0U);
  pPrimarySerial = previousPrimarySerial;

  TEST_ASSERT_EQUAL_UINT16(sizeof(toothHistory), serial.index);
  for (uint16_t i = 0U; i < serial.index; ++i)
  {
    TEST_ASSERT_EQUAL_UINT8(0U, serial.bytes[i]);
  }
  TEST_ASSERT_EQUAL(SERIAL_INACTIVE, serialStatusFlag);
}

static void test_sendCompositeLog_legacy_resume(void)
{
  LegacyTestStream<5U * TOOTH_LOG_SIZE> serial;
  serial.writable = 5;
  toothHistory[0] = 0x01020304UL;
  toothHistory[1] = 0x11223344UL;
  compositeLogHistory[0] = 0xA5U;
  compositeLogHistory[1] = 0x5AU;
  toothHistoryIndex = 2U;
  currentStatus.isToothLog1Full = true;

  Stream * const previousPrimarySerial = pPrimarySerial;
  pPrimarySerial = &serial;
  sendCompositeLog_legacy(0U);
  const uint16_t partialWriteCount = serial.index;
  const byte resumeOffset = logItemsTransmitted;
  const SerialStatus partialStatus = serialStatusFlag;
  const bool partialLogFull = currentStatus.isToothLog1Full;
  const uint16_t partialToothHistoryIndex = toothHistoryIndex;

  serial.writable = 5;
  sendCompositeLog_legacy(resumeOffset);
  pPrimarySerial = previousPrimarySerial;

  TEST_ASSERT_EQUAL_UINT16(5U, partialWriteCount);
  TEST_ASSERT_EQUAL(1U, resumeOffset);
  TEST_ASSERT_EQUAL(SERIAL_TRANSMIT_COMPOSITE_INPROGRESS_LEGACY, partialStatus);
  TEST_ASSERT_TRUE(partialLogFull);
  TEST_ASSERT_EQUAL_UINT16(2U, partialToothHistoryIndex);
  TEST_ASSERT_EQUAL_UINT16(10U, serial.index);
  TEST_ASSERT_EQUAL_UINT8(0x01U, serial.bytes[0]);
  TEST_ASSERT_EQUAL_UINT8(0x02U, serial.bytes[1]);
  TEST_ASSERT_EQUAL_UINT8(0x03U, serial.bytes[2]);
  TEST_ASSERT_EQUAL_UINT8(0x04U, serial.bytes[3]);
  TEST_ASSERT_EQUAL_UINT8(0xA5U, serial.bytes[4]);
  TEST_ASSERT_EQUAL_UINT8(0x11U, serial.bytes[5]);
  TEST_ASSERT_EQUAL_UINT8(0x22U, serial.bytes[6]);
  TEST_ASSERT_EQUAL_UINT8(0x33U, serial.bytes[7]);
  TEST_ASSERT_EQUAL_UINT8(0x44U, serial.bytes[8]);
  TEST_ASSERT_EQUAL_UINT8(0x5AU, serial.bytes[9]);
  TEST_ASSERT_FALSE(currentStatus.isToothLog1Full);
  TEST_ASSERT_EQUAL_UINT16(0U, toothHistoryIndex);
  TEST_ASSERT_EQUAL(SERIAL_INACTIVE, serialStatusFlag);
}

static void test_sendCompositeLog_legacy_empty(void)
{
  LegacyTestStream<5U * TOOTH_LOG_SIZE> serial;
  currentStatus.isToothLog1Full = false;

  Stream * const previousPrimarySerial = pPrimarySerial;
  pPrimarySerial = &serial;
  sendCompositeLog_legacy(0U);
  pPrimarySerial = previousPrimarySerial;

  TEST_ASSERT_EQUAL_UINT16(5U * TOOTH_LOG_SIZE, serial.index);
  for (uint16_t i = 0U; i < serial.index; ++i)
  {
    TEST_ASSERT_EQUAL_UINT8(0U, serial.bytes[i]);
  }
  TEST_ASSERT_EQUAL(SERIAL_INACTIVE, serialStatusFlag);
}

void testLegacyComms(void)
{
  SET_UNITY_FILENAME()
  {
    RUN_TEST(test_sendValuesLegacy);
    RUN_TEST(test_sendValues);
    RUN_TEST(test_sendPage);
    RUN_TEST(test_sendToothLog_legacy_full);
    RUN_TEST(test_sendToothLog_legacy_empty);
    RUN_TEST(test_sendCompositeLog_legacy_resume);
    RUN_TEST(test_sendCompositeLog_legacy_empty);
  }
}
