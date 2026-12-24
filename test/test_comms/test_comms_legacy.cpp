#include "../test_utils.h"
#include "test_stream.h"
#include "comms.h"
#include "comms_legacy.h"
#include "globals.h"
#include "statuses.h"
#include "scheduler_fuel_controller.h"
#include "logger.h"
#include "decoder_init.h"
#include "pages.h"
#include "page_crc.h"
#include "storage.h"
#include "fake_storage.h"
#include "sensors.h"

extern void sendValuesLegacy(Stream &serial, const statuses &current);
extern void sendToothLog_legacy(Stream &serial, byte startOffset);
extern void sendCompositeLog_legacy(Stream &serial, byte startOffset);
extern void sendPage(Stream &serial, uint8_t pageNum);
extern void legacySerialCommand(char cmd, Stream &serial);
extern byte buildEngineStatus(const statuses &current);

static SerialStatus selectPageOne(void)
{
  LegacyTestStream<7> input;
  input.readBuffer = {0U, 1U, 0U, 0U, 1U, 0U, 0xA1U};
  input.inputLength = 7U;
  SerialStatus status = SERIAL_INACTIVE;
  legacySerialHandler('M', input, status);
  return status;
}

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

  TEST_ASSERT_EQUAL_UINT16(114U, serial.writeIndex);
  TEST_ASSERT_EQUAL_UINT8(0x00U, serial.writeBuffer[0]);
  TEST_ASSERT_EQUAL_UINT8(0x5AU, serial.writeBuffer[1]);
  TEST_ASSERT_EQUAL_UINT8(0x12U, serial.writeBuffer[2]);
  TEST_ASSERT_EQUAL_UINT8(0x34U, serial.writeBuffer[3]);
  TEST_ASSERT_EQUAL_UINT8(0x56U, serial.writeBuffer[4]);
  TEST_ASSERT_EQUAL_UINT8(0x78U, serial.writeBuffer[5]);
  TEST_ASSERT_EQUAL_UINT8(0x04U, serial.writeBuffer[6]);
  TEST_ASSERT_EQUAL_UINT8(0xD2U, serial.writeBuffer[7]);
  TEST_ASSERT_EQUAL_UINT8(0x00U, serial.writeBuffer[8]);
  TEST_ASSERT_EQUAL_UINT8(0xFAU, serial.writeBuffer[9]);
  TEST_ASSERT_EQUAL_UINT8(3U, serial.writeBuffer[10]);
  TEST_ASSERT_EQUAL_UINT8(buildEngineStatus(current), serial.writeBuffer[11]);
  TEST_ASSERT_EQUAL_UINT8(147U, serial.writeBuffer[12]);
  TEST_ASSERT_EQUAL_UINT8(147U, serial.writeBuffer[13]);
  TEST_ASSERT_EQUAL_UINT8(99U, serial.writeBuffer[14]);
  TEST_ASSERT_EQUAL_UINT8(99U, serial.writeBuffer[15]);

  TEST_ASSERT_EQUAL_UINT8(0x03U, serial.writeBuffer[16]);
  TEST_ASSERT_EQUAL_UINT8(0xF2U, serial.writeBuffer[17]);
  TEST_ASSERT_EQUAL_UINT8(0x09U, serial.writeBuffer[18]);
  TEST_ASSERT_EQUAL_UINT8(0x60U, serial.writeBuffer[19]);
  TEST_ASSERT_EQUAL_UINT8(0x01U, serial.writeBuffer[20]);
  TEST_ASSERT_EQUAL_UINT8(0x5EU, serial.writeBuffer[21]);
  TEST_ASSERT_EQUAL_UINT8(0x03U, serial.writeBuffer[22]);
  TEST_ASSERT_EQUAL_UINT8(0x84U, serial.writeBuffer[23]);
  TEST_ASSERT_EQUAL_UINT8(0x02U, serial.writeBuffer[24]);
  TEST_ASSERT_EQUAL_UINT8(0xEEU, serial.writeBuffer[25]);

  TEST_ASSERT_EQUAL_UINT8(0xFFU, serial.writeBuffer[58]);
  TEST_ASSERT_EQUAL_UINT8(0x85U, serial.writeBuffer[59]);
  TEST_ASSERT_EQUAL_UINT8(0x01U, serial.writeBuffer[60]);
  TEST_ASSERT_EQUAL_UINT8(0xC8U, serial.writeBuffer[61]);
  TEST_ASSERT_EQUAL_UINT8(0x00U, serial.writeBuffer[62]);
  TEST_ASSERT_EQUAL_UINT8(0x96U, serial.writeBuffer[63]);
  TEST_ASSERT_EQUAL_UINT8(99U, serial.writeBuffer[64]);
  TEST_ASSERT_EQUAL_UINT8(99U, serial.writeBuffer[65]);
  TEST_ASSERT_EQUAL_UINT8(0x36U, serial.writeBuffer[66]);
  TEST_ASSERT_EQUAL_UINT8(99U, serial.writeBuffer[67]);
  TEST_ASSERT_EQUAL_UINT8(99U, serial.writeBuffer[68]);
  TEST_ASSERT_EQUAL_UINT8(99U, serial.writeBuffer[69]);
  TEST_ASSERT_EQUAL_UINT8(0x00U, serial.writeBuffer[70]);
  TEST_ASSERT_EQUAL_UINT8(0xC8U, serial.writeBuffer[71]);
  TEST_ASSERT_EQUAL_UINT8(0x00U, serial.writeBuffer[72]);
  TEST_ASSERT_EQUAL_UINT8(0xD2U, serial.writeBuffer[73]);

  for (size_t i = 74; i < serial.writeIndex; ++i)
  {
    TEST_ASSERT_EQUAL_UINT8(99U, serial.writeBuffer[i]);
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

  TEST_ASSERT_EQUAL_UINT16(3U, serial.writeIndex);
  TEST_ASSERT_EQUAL_UINT8(0x14U, serial.writeBuffer[0]);
  TEST_ASSERT_EQUAL_UINT8(0x15U, serial.writeBuffer[1]);
  TEST_ASSERT_EQUAL_UINT8(0x16U, serial.writeBuffer[2]);
  TEST_ASSERT_EQUAL(SERIAL_INACTIVE, status);
  TEST_ASSERT_FALSE(firstCommsRequest);
  TEST_ASSERT_EQUAL_UINT8(0U, currentStatus.secl);
  TEST_ASSERT_FALSE(currentStatus.vssUiRefresh);
}

static void test_sendPage_none(void)
{
  LegacyTestStream<16> serial;
  sendPage(serial, 0);

  TEST_ASSERT_EQUAL_UINT16(0, serial.writeIndex);
}

static void test_sendPage_struct(void)
{
  configPage2.aseTaperTime = 0xA1U;
  configPage2.aeColdPct = 0xB2U;
  configPage2.reqFuel = 0xC3U;

  LegacyTestStream<sizeof(configPage2)> serial;
  sendPage(serial, veSetPage);

  TEST_ASSERT_EQUAL_UINT16(sizeof(configPage2), serial.writeIndex);
  TEST_ASSERT_EQUAL_MEMORY(&configPage2, serial.writeBuffer.data(), sizeof(configPage2));
  TEST_ASSERT_EQUAL_UINT8(0xA1U, serial.writeBuffer[0]);
  TEST_ASSERT_EQUAL_UINT8(0xB2U, serial.writeBuffer[1]);
  TEST_ASSERT_EQUAL_UINT8(0xC3U, serial.writeBuffer[24]);
}

static void test_sendPage_table(void)
{
  std::fill(std::begin(fuelTable.axisX), std::end(fuelTable.axisX), 'a');
  std::fill(std::begin(fuelTable.axisY), std::end(fuelTable.axisY), 'b');
  std::fill(std::begin(fuelTable.values), std::end(fuelTable.values), 'c');

  constexpr uint16_t TABLE_DATA_SIZE = sizeof(fuelTable.values);
  constexpr uint16_t TABLE_X_SIZE = sizeof(fuelTable.axisX);
  constexpr uint16_t TABLE_Y_SIZE = sizeof(fuelTable.axisY);
  constexpr uint16_t TABLE_SIZE = TABLE_DATA_SIZE + TABLE_X_SIZE + TABLE_Y_SIZE;
  
  LegacyTestStream<TABLE_SIZE> serial;
  sendPage(serial, veMapPage);

  TEST_ASSERT_EQUAL_UINT16(TABLE_SIZE, serial.writeIndex);
  TEST_ASSERT_EQUAL_MEMORY(fuelTable.values.data(), serial.writeBuffer.data(), TABLE_DATA_SIZE);
  TEST_ASSERT_EQUAL_MEMORY(fuelTable.axisX.data(), serial.writeBuffer.data()+TABLE_DATA_SIZE, TABLE_X_SIZE);
  TEST_ASSERT_EQUAL_MEMORY(fuelTable.axisY.data(), serial.writeBuffer.data()+TABLE_DATA_SIZE+TABLE_X_SIZE, TABLE_Y_SIZE);
}

static void test_legacySerialHandler_chunk_write(void)
{
  TEST_ASSERT_EQUAL(SERIAL_INACTIVE, selectPageOne());
  TEST_ASSERT_EQUAL_UINT8(0xA1U, configPage2.aseTaperTime);
}

static void test_legacySerialHandler_b_and_B(void)
{
  for (byte cmd : { 'b', 'B' })
  {
    LegacyTestStream<2> input;
    input.readBuffer = {0U, veSetPage};
    input.inputLength = 2U;
    SerialStatus status = SERIAL_INACTIVE;

    legacySerialHandler(cmd, input, status);

    TEST_ASSERT_EQUAL(SERIAL_INACTIVE, status);
  }
}

static void test_legacySerialHandler_d(void)
{
  for (uint16_t offset = 0U; offset < getPageSize(veSetPage); ++offset)
  {
    setPageValue(veSetPage, offset, static_cast<byte>('X' + (offset & 0x1FU)));
  }

  LegacyTestStream<4> output;
  output.readBuffer = {0U, veSetPage};
  output.inputLength = 2U;
  SerialStatus status = SERIAL_INACTIVE;

  legacySerialHandler('d', output, status);

  const uint32_t crc = calculatePageCRC32(veSetPage);
  TEST_ASSERT_EQUAL(SERIAL_INACTIVE, status);
  TEST_ASSERT_EQUAL_UINT16(4U, output.writeIndex);
  TEST_ASSERT_EQUAL_UINT8((crc >> 24) & 0xFFU, output.writeBuffer[0]);
  TEST_ASSERT_EQUAL_UINT8((crc >> 16) & 0xFFU, output.writeBuffer[1]);
  TEST_ASSERT_EQUAL_UINT8((crc >> 8) & 0xFFU, output.writeBuffer[2]);
  TEST_ASSERT_EQUAL_UINT8(crc & 0xFFU, output.writeBuffer[3]);
}

static void test_legacySerialHandler_M(void)
{
  LegacyTestStream<9> input;
  input.readBuffer = {0U, veSetPage, 0U, 0U, 3U, 0U, 0x11U, 0x22U, 0x33U};
  input.inputLength = 9U;
  SerialStatus status = SERIAL_INACTIVE;

  legacySerialHandler('M', input, status);

  TEST_ASSERT_EQUAL(SERIAL_INACTIVE, status);
  TEST_ASSERT_EQUAL_UINT8(0x11U, getPageValue(veSetPage, 0U));
  TEST_ASSERT_EQUAL_UINT8(0x22U, getPageValue(veSetPage, 1U));
  TEST_ASSERT_EQUAL_UINT8(0x33U, getPageValue(veSetPage, 2U));
}

static void test_legacySerialHandler_p(void)
{
  setPageValue(veSetPage, 24U, 0xC3U);
  LegacyTestStream<6> input;
  input.readBuffer = {0U, veSetPage, 24U, 0U, 1U, 0U};
  input.inputLength = 6U;
  SerialStatus status = SERIAL_INACTIVE;

  legacySerialHandler('p', input, status);

  TEST_ASSERT_EQUAL(SERIAL_INACTIVE, status);
  TEST_ASSERT_EQUAL_UINT16(1U, input.writeIndex);
  TEST_ASSERT_EQUAL_UINT8(0xC3U, input.writeBuffer[0]);
}

static void test_legacySerialHandler_r(void)
{
  LegacyTestStream<6> input;
  input.readBuffer = {0U, 0x30U, 0U, 0U, 3U, 0U};
  input.inputLength = 6U;
  SerialStatus status = SERIAL_INACTIVE;

  legacySerialHandler('r', input, status);

  TEST_ASSERT_EQUAL(SERIAL_INACTIVE, status);
  TEST_ASSERT_EQUAL_UINT16(3U, input.writeIndex);
}

static void test_legacySerialCommand_c(void)
{
  LegacyTestStream<2> serial;
  currentStatus.loopsPerSecond = 0x1234U;

  legacySerialCommand('c', serial);

  TEST_ASSERT_EQUAL_UINT16(2U, serial.writeIndex);
  TEST_ASSERT_EQUAL_UINT8(0x34U, serial.writeBuffer[0]);
  TEST_ASSERT_EQUAL_UINT8(0x12U, serial.writeBuffer[1]);
}

static void test_legacySerialCommand_C(void)
{
  LegacyTestStream<1> serial;

  legacySerialCommand('C', serial);

  TEST_ASSERT_EQUAL_UINT16(1U, serial.writeIndex);
  TEST_ASSERT_EQUAL_UINT8(0x1U, serial.writeBuffer[0]);

}

static void test_legacySerialCommand_m(void)
{
  LegacyTestStream<2> serial;

  legacySerialCommand('m', serial);

  TEST_ASSERT_EQUAL_UINT16(2U, serial.writeIndex);
}

static void test_legacySerialCommand_A(void)
{
  LegacyTestStream<LOG_ENTRY_SIZE> serial;
  serial.readBuffer = {0xA5U, 0x5AU};
  serial.inputLength = 2U;
  serialStatusFlag = SERIAL_INACTIVE;
  firstCommsRequest = true;
  currentStatus.secl = 42U;
  currentStatus.vssUiRefresh = true;
  std::array<uint8_t, LOG_ENTRY_SIZE> expected;
  currentStatus.secl = 0U;
  for (uint16_t i = 0U; i < LOG_ENTRY_SIZE; ++i)
  {
    expected[i] = getTSLogEntry(i);
  }
  currentStatus.secl = 42U;

  legacySerialCommand('A', serial);

  TEST_ASSERT_EQUAL_UINT16(LOG_ENTRY_SIZE, serial.writeIndex);
  for (uint16_t i = 0U; i < LOG_ENTRY_SIZE; ++i)
  {
    if ((i == 28U) || (i == 29U)) { continue; }
    TEST_ASSERT_EQUAL_UINT8(expected[i], serial.writeBuffer[i]);
  }
  TEST_ASSERT_EQUAL_UINT16(2U, serial.readIndex);
  TEST_ASSERT_FALSE(firstCommsRequest);
  TEST_ASSERT_EQUAL_UINT8(0U, currentStatus.secl);
  TEST_ASSERT_FALSE(currentStatus.vssUiRefresh);
  TEST_ASSERT_EQUAL(SERIAL_INACTIVE, serialStatusFlag);
}

static void test_legacySerialCommand_d_complete_request(void)
{
  for (uint16_t offset = 0U; offset < getPageSize(veSetPage); ++offset)
  {
    setPageValue(veSetPage, offset, static_cast<byte>('A' + (offset & 0x1FU)));
  }
  const uint32_t crc = calculatePageCRC32(veSetPage);
  LegacyTestStream<4> serial;
  serial.readBuffer = {0U, veSetPage};
  serial.inputLength = 2U;
  serialStatusFlag = SERIAL_INACTIVE;

  legacySerialCommand('d', serial);

  TEST_ASSERT_EQUAL_UINT16(2U, serial.readIndex);
  TEST_ASSERT_EQUAL_UINT16(4U, serial.writeIndex);
  TEST_ASSERT_EQUAL_UINT8((crc >> 24) & 0xFFU, serial.writeBuffer[0]);
  TEST_ASSERT_EQUAL_UINT8((crc >> 16) & 0xFFU, serial.writeBuffer[1]);
  TEST_ASSERT_EQUAL_UINT8((crc >> 8) & 0xFFU, serial.writeBuffer[2]);
  TEST_ASSERT_EQUAL_UINT8(crc & 0xFFU, serial.writeBuffer[3]);
  TEST_ASSERT_EQUAL(SERIAL_INACTIVE, serialStatusFlag);
}

static void test_legacySerialCommand_d_incomplete_request(void)
{
  LegacyTestStream<4> serial;
  serial.readBuffer[0] = 0U;
  serial.inputLength = 1U;
  serialStatusFlag = SERIAL_INACTIVE;

  legacySerialCommand('d', serial);

  TEST_ASSERT_EQUAL_UINT16(0U, serial.readIndex);
  TEST_ASSERT_EQUAL_UINT16(0U, serial.writeIndex);
  TEST_ASSERT_EQUAL(SERIAL_COMMAND_INPROGRESS_LEGACY, serialStatusFlag);
}

static void test_legacySerialCommand_E_incomplete_request(void)
{
  LegacyTestStream<1> serial;
  serial.readBuffer[0] = 1U;
  serial.inputLength = 1U;
  serialStatusFlag = SERIAL_INACTIVE;

  legacySerialCommand('E', serial);

  TEST_ASSERT_EQUAL_UINT16(0U, serial.readIndex);
  TEST_ASSERT_EQUAL(SERIAL_COMMAND_INPROGRESS_LEGACY, serialStatusFlag);
}

static void test_legacySerialCommand_E_enable_test_mode(void)
{
  LegacyTestStream<2> serial;
  serial.readBuffer = {1U, 1U};
  serial.inputLength = 2U;
  currentStatus.RPM = 0U;
  currentStatus.isTestModeActive = false;
  serialStatusFlag = SERIAL_INACTIVE;

  legacySerialCommand('E', serial);

  TEST_ASSERT_EQUAL_UINT16(2U, serial.readIndex);
  TEST_ASSERT_TRUE(currentStatus.isTestModeActive);
  TEST_ASSERT_EQUAL(SERIAL_INACTIVE, serialStatusFlag);
}

static void test_legacySerialCommand_E_disable_test_mode(void)
{
  LegacyTestStream<2> serial;
  serial.readBuffer = {1U, 0U};
  serial.inputLength = 2U;
  currentStatus.RPM = 0U;
  currentStatus.isTestModeActive = true;
  serialStatusFlag = SERIAL_INACTIVE;

  legacySerialCommand('E', serial);

  TEST_ASSERT_EQUAL_UINT16(2U, serial.readIndex);
  TEST_ASSERT_FALSE(currentStatus.isTestModeActive);
  TEST_ASSERT_EQUAL(SERIAL_INACTIVE, serialStatusFlag);
}

static void test_legacySerialCommand_b(void)
{
  configPage2.aseTaperTime = 0xA1U;
  currentStatus.commCompat = false;
  LegacyTestStream<2> serial;
  serial.readBuffer = {0U, veSetPage};
  serial.inputLength = 2U;
  serialStatusFlag = SERIAL_INACTIVE;

  legacySerialCommand('b', serial);

  TEST_ASSERT_EQUAL_UINT16(1U, serial.readIndex);
  TEST_ASSERT_EQUAL_UINT16(1U, serial.available());
  TEST_ASSERT_EQUAL_UINT8(0xA1U, configPage2.aseTaperTime);
  TEST_ASSERT_FALSE(currentStatus.commCompat);
  TEST_ASSERT_EQUAL(SERIAL_INACTIVE, serialStatusFlag);
}

static void test_legacySerialCommand_B(void)
{
  configPage2.aseTaperTime = 0xA1U;
  currentStatus.commCompat = false;
  LegacyTestStream<2> serial;
  serial.readBuffer = {0U, veSetPage};
  serial.inputLength = 2U;
  serialStatusFlag = SERIAL_INACTIVE;

  legacySerialCommand('B', serial);

  TEST_ASSERT_EQUAL_UINT16(1U, serial.readIndex);
  TEST_ASSERT_EQUAL_UINT16(1U, serial.available());
  TEST_ASSERT_EQUAL_UINT8(0xA1U, configPage2.aseTaperTime);
  TEST_ASSERT_TRUE(currentStatus.commCompat);
  TEST_ASSERT_EQUAL(SERIAL_INACTIVE, serialStatusFlag);
}

static void prepareToothLoggerCommandTest(void)
{
  configPage4.triggerTeeth = 6U;
  configPage2.nCylinders = 4U;
  currentStatus.initialisationComplete = true;
  pinNumbers.pinTrigger = 18U;
  pinNumbers.pinTrigger2 = 19U;
  pinNumbers.pinTrigger3 = 20U;
  currentStatus.decoder = buildDecoder(DECODER_MISSING_TOOTH);
  currentStatus.decoder.primary.edge = CHANGE;
  currentStatus.decoder.secondary.edge = CHANGE;
}

static void test_legacySerialCommand_H(void)
{
  prepareToothLoggerCommandTest();
  toothHistoryIndex = 2U;
  currentStatus.toothLogEnabled = false;
  currentStatus.compositeTriggerUsed = 3U;
  currentStatus.isToothLog1Full = true;
  LegacyTestStream<1> serial;

  legacySerialCommand('H', serial);

  TEST_ASSERT_TRUE(currentStatus.toothLogEnabled);
  TEST_ASSERT_EQUAL_UINT8(0U, currentStatus.compositeTriggerUsed);
  TEST_ASSERT_FALSE(currentStatus.isToothLog1Full);
  TEST_ASSERT_EQUAL_UINT16(0U, toothHistoryIndex);
  TEST_ASSERT_EQUAL_UINT16(1U, serial.writeIndex);
  TEST_ASSERT_EQUAL_UINT8(1U, serial.writeBuffer[0]);
}

static void test_legacySerialCommand_h(void)
{
  prepareToothLoggerCommandTest();
  startToothLogger();
  LegacyTestStream<1> serial;

  legacySerialCommand('h', serial);

  TEST_ASSERT_FALSE(currentStatus.toothLogEnabled);
  TEST_ASSERT_EQUAL_UINT16(0U, serial.writeIndex);
}

static void test_legacySerialCommand_J(void)
{
  prepareToothLoggerCommandTest();
  toothHistoryIndex = 2U;
  currentStatus.toothLogEnabled = true;
  currentStatus.compositeTriggerUsed = 0U;
  currentStatus.isToothLog1Full = true;
  LegacyTestStream<1> serial;

  legacySerialCommand('J', serial);

  TEST_ASSERT_EQUAL_UINT8(2U, currentStatus.compositeTriggerUsed);
  TEST_ASSERT_FALSE(currentStatus.toothLogEnabled);
  TEST_ASSERT_FALSE(currentStatus.isToothLog1Full);
  TEST_ASSERT_EQUAL_UINT16(0U, toothHistoryIndex);
  TEST_ASSERT_EQUAL_UINT16(1U, serial.writeIndex);
  TEST_ASSERT_EQUAL_UINT8(1U, serial.writeBuffer[0]);
}

static void test_legacySerialCommand_j(void)
{
  prepareToothLoggerCommandTest();
  startCompositeLogger();
  LegacyTestStream<1> serial;

  legacySerialCommand('j', serial);

  TEST_ASSERT_EQUAL_UINT8(0U, currentStatus.compositeTriggerUsed);
  TEST_ASSERT_EQUAL_UINT16(0U, serial.writeIndex);
}

static void test_legacySerialCommand_O(void)
{
  prepareToothLoggerCommandTest();
  toothHistoryIndex = 2U;
  currentStatus.toothLogEnabled = true;
  currentStatus.compositeTriggerUsed = 0U;
  currentStatus.isToothLog1Full = true;
  LegacyTestStream<1> serial;

  legacySerialCommand('O', serial);

  TEST_ASSERT_EQUAL_UINT8(3U, currentStatus.compositeTriggerUsed);
  TEST_ASSERT_FALSE(currentStatus.toothLogEnabled);
  TEST_ASSERT_FALSE(currentStatus.isToothLog1Full);
  TEST_ASSERT_EQUAL_UINT16(0U, toothHistoryIndex);
  TEST_ASSERT_EQUAL_UINT16(1U, serial.writeIndex);
  TEST_ASSERT_EQUAL_UINT8(1U, serial.writeBuffer[0]);
}

static void test_legacySerialCommand_o(void)
{
  prepareToothLoggerCommandTest();
  startCompositeLoggerTertiary();
  LegacyTestStream<1> serial;

  legacySerialCommand('o', serial);

  TEST_ASSERT_EQUAL_UINT8(0U, currentStatus.compositeTriggerUsed);
  TEST_ASSERT_EQUAL_UINT16(0U, serial.writeIndex);
}

static void test_legacySerialCommand_X(void)
{
  prepareToothLoggerCommandTest();
  toothHistoryIndex = 2U;
  currentStatus.toothLogEnabled = true;
  currentStatus.compositeTriggerUsed = 0U;
  currentStatus.isToothLog1Full = true;
  LegacyTestStream<1> serial;

  legacySerialCommand('X', serial);

  TEST_ASSERT_EQUAL_UINT8(4U, currentStatus.compositeTriggerUsed);
  TEST_ASSERT_FALSE(currentStatus.toothLogEnabled);
  TEST_ASSERT_FALSE(currentStatus.isToothLog1Full);
  TEST_ASSERT_EQUAL_UINT16(0U, toothHistoryIndex);
  TEST_ASSERT_EQUAL_UINT16(1U, serial.writeIndex);
  TEST_ASSERT_EQUAL_UINT8(1U, serial.writeBuffer[0]);
}

static void test_legacySerialCommand_x(void)
{
  prepareToothLoggerCommandTest();
  startCompositeLoggerCams();
  LegacyTestStream<1> serial;

  legacySerialCommand('x', serial);

  TEST_ASSERT_EQUAL_UINT8(0U, currentStatus.compositeTriggerUsed);
  TEST_ASSERT_EQUAL_UINT16(0U, serial.writeIndex);
}

static void test_legacySerialCommand_a_complete_request(void)
{
  LegacyTestStream<114> serial;
  serial.readBuffer = {0U, 6U};
  serial.inputLength = 2U;
  serialStatusFlag = SERIAL_INACTIVE;
  currentStatus.secl = 0x5AU;
  currentStatus.RPM = 0x9ABCU;
  fuelSchedule1.pw = 0x1234U;
  fuelSchedule2.pw = 0x5678U;

  legacySerialCommand('a', serial);

  TEST_ASSERT_EQUAL_UINT16(2U, serial.readIndex);
  TEST_ASSERT_EQUAL_UINT16(114U, serial.writeIndex);
  TEST_ASSERT_EQUAL_UINT8(0x00U, serial.writeBuffer[0]);
  TEST_ASSERT_EQUAL_UINT8(0x5AU, serial.writeBuffer[1]);
  TEST_ASSERT_EQUAL_UINT8(0x12U, serial.writeBuffer[2]);
  TEST_ASSERT_EQUAL_UINT8(0x34U, serial.writeBuffer[3]);
  TEST_ASSERT_EQUAL_UINT8(0x56U, serial.writeBuffer[4]);
  TEST_ASSERT_EQUAL_UINT8(0x78U, serial.writeBuffer[5]);
  TEST_ASSERT_EQUAL_UINT8(0x9AU, serial.writeBuffer[6]);
  TEST_ASSERT_EQUAL_UINT8(0xBCU, serial.writeBuffer[7]);
  TEST_ASSERT_EQUAL(SERIAL_INACTIVE, serialStatusFlag);
}

static void test_legacySerialCommand_a_incomplete_request(void)
{
  LegacyTestStream<114> serial;
  serial.readBuffer[0] = 0U;
  serial.inputLength = 1U;
  serialStatusFlag = SERIAL_INACTIVE;

  legacySerialCommand('a', serial);

  TEST_ASSERT_EQUAL_UINT16(0U, serial.readIndex);
  TEST_ASSERT_EQUAL_UINT16(0U, serial.writeIndex);
  TEST_ASSERT_EQUAL(SERIAL_COMMAND_INPROGRESS_LEGACY, serialStatusFlag);
}

static void test_legacySerialCommand_M(void)
{
  LegacyTestStream<7> serial;
  serial.readBuffer = {0U, veSetPage, 0U, 0U, 1U, 0U, 0xA1U};
  serial.inputLength = 7U;
  serialStatusFlag = SERIAL_INACTIVE;

  legacySerialCommand('M', serial);

  TEST_ASSERT_EQUAL_UINT8(0xA1U, getPageValue(veSetPage, 0U));
  TEST_ASSERT_EQUAL(SERIAL_INACTIVE, serialStatusFlag);
}

static void test_legacySerialCommand_w_incomplete_header(void)
{
  LegacyTestStream<6> serial;
  serial.readBuffer = {0U, veMapPage, 0U, 0U, 1U, 0U};
  serial.inputLength = 6U;

  legacySerialCommand('w', serial);

  TEST_ASSERT_EQUAL_UINT16(0U, serial.readIndex);
  TEST_ASSERT_EQUAL_UINT16(0U, serial.writeIndex);
}

static void test_legacySerialCommand_w_complete_header(void)
{
  setPageValue(veMapPage, 0U, 0xA1U);
  LegacyTestStream<7> serial;
  serial.readBuffer = {0U, veMapPage, 0U, 0U, 1U, 0U, 0xFFU};
  serial.inputLength = 7U;

  legacySerialCommand('w', serial);

  TEST_ASSERT_EQUAL_UINT16(6U, serial.readIndex);
  TEST_ASSERT_EQUAL_UINT16(1U, serial.available());
  TEST_ASSERT_EQUAL_UINT16(0U, serial.writeIndex);
  TEST_ASSERT_EQUAL_UINT8(0xA1U, getPageValue(veMapPage, 0U));

  LegacyTestStream<2048> pageOutput;
  legacySerialCommand('V', pageOutput);
  TEST_ASSERT_EQUAL_UINT16(getPageSize(veMapPage), pageOutput.writeIndex);
}

static void test_legacySerialCommand_p(void)
{
  setPageValue(veSetPage, 24U, 0xC3U);
  LegacyTestStream<6> serial;
  serial.readBuffer = {0U, veSetPage, 24U, 0U, 1U, 0U};
  serial.inputLength = 6U;
  serialStatusFlag = SERIAL_INACTIVE;

  legacySerialCommand('p', serial);

  TEST_ASSERT_EQUAL_UINT16(1U, serial.writeIndex);
  TEST_ASSERT_EQUAL_UINT8(0xC3U, serial.writeBuffer[0]);
  TEST_ASSERT_EQUAL(SERIAL_INACTIVE, serialStatusFlag);
}

static void test_legacySerialCommand_p_incomplete_request(void)
{
  LegacyTestStream<5> serial;
  serial.readBuffer = {0U, veSetPage, 24U, 0U, 1U};
  serial.inputLength = 5U;
  serialStatusFlag = SERIAL_INACTIVE;

  legacySerialCommand('p', serial);

  TEST_ASSERT_EQUAL_UINT16(0U, serial.readIndex);
  TEST_ASSERT_EQUAL_UINT16(0U, serial.writeIndex);
  TEST_ASSERT_EQUAL(SERIAL_COMMAND_INPROGRESS_LEGACY, serialStatusFlag);
}

static void test_legacySerialCommand_p_reads_multiple_values(void)
{
  setPageValue(veSetPage, 24U, 0xC1U);
  setPageValue(veSetPage, 25U, 0xC2U);
  setPageValue(veSetPage, 26U, 0xC3U);
  LegacyTestStream<6> serial;
  serial.readBuffer = {0U, veSetPage, 24U, 0U, 3U, 0U};
  serial.inputLength = 6U;
  serialStatusFlag = SERIAL_INACTIVE;

  legacySerialCommand('p', serial);

  TEST_ASSERT_EQUAL_UINT16(3U, serial.writeIndex);
  TEST_ASSERT_EQUAL_UINT8(0xC1U, serial.writeBuffer[0]);
  TEST_ASSERT_EQUAL_UINT8(0xC2U, serial.writeBuffer[1]);
  TEST_ASSERT_EQUAL_UINT8(0xC3U, serial.writeBuffer[2]);
  TEST_ASSERT_EQUAL(SERIAL_INACTIVE, serialStatusFlag);
}

static void test_legacySerialCommand_p_zero_length(void)
{
  LegacyTestStream<6> serial;
  serial.readBuffer = {0U, veSetPage, 24U, 0U, 0U, 0U};
  serial.inputLength = 6U;
  serialStatusFlag = SERIAL_INACTIVE;

  legacySerialCommand('p', serial);

  TEST_ASSERT_EQUAL_UINT16(0U, serial.writeIndex);
  TEST_ASSERT_EQUAL(SERIAL_INACTIVE, serialStatusFlag);
}

static void test_legacySerialCommand_r_incomplete_request(void)
{
  LegacyTestStream<5> serial;
  serial.readBuffer = {0U, 0x30U, 4U, 0U, 3U};
  serial.inputLength = 5U;
  serialStatusFlag = SERIAL_INACTIVE;

  legacySerialCommand('r', serial);

  TEST_ASSERT_EQUAL_UINT16(0U, serial.readIndex);
  TEST_ASSERT_EQUAL_UINT16(0U, serial.writeIndex);
  TEST_ASSERT_EQUAL(SERIAL_COMMAND_INPROGRESS_LEGACY, serialStatusFlag);
}

static void test_legacySerialCommand_r_output_channels(void)
{
  LegacyTestStream<6> serial;
  serial.readBuffer = {0U, 0x30U, 4U, 0U, 3U, 0U};
  serial.inputLength = 6U;
  serialStatusFlag = SERIAL_INACTIVE;

  legacySerialCommand('r', serial);

  TEST_ASSERT_EQUAL_UINT16(6U, serial.readIndex);
  TEST_ASSERT_EQUAL_UINT16(3U, serial.writeIndex);
  TEST_ASSERT_EQUAL(SERIAL_INACTIVE, serialStatusFlag);
}

static void test_legacySerialCommand_r_unsupported_command(void)
{
  LegacyTestStream<6> serial;
  serial.readBuffer = {0U, 0x31U, 4U, 0U, 3U, 0U};
  serial.inputLength = 6U;
  serialStatusFlag = SERIAL_INACTIVE;

  legacySerialCommand('r', serial);

  TEST_ASSERT_EQUAL_UINT16(6U, serial.readIndex);
  TEST_ASSERT_EQUAL_UINT16(0U, serial.writeIndex);
  TEST_ASSERT_EQUAL(SERIAL_INACTIVE, serialStatusFlag);
}

static void test_legacySerialCommand_P_and_V(void)
{
  LegacyTestStream<1> pageInput;
  pageInput.readBuffer[0] = '1';
  pageInput.inputLength = 1U;
  serialStatusFlag = SERIAL_INACTIVE;

  legacySerialCommand('P', pageInput);

  TEST_ASSERT_EQUAL_UINT16(1U, pageInput.readIndex);
  TEST_ASSERT_EQUAL(SERIAL_INACTIVE, serialStatusFlag);

  configPage2.aseTaperTime = 0xA1U;
  configPage2.aeColdPct = 0xB2U;
  configPage2.reqFuel = 0xC3U;
  LegacyTestStream<sizeof(configPage2)> pageOutput;
  legacySerialCommand('V', pageOutput);

  TEST_ASSERT_EQUAL_UINT16(sizeof(configPage2), pageOutput.writeIndex);
  TEST_ASSERT_EQUAL_MEMORY(&configPage2, pageOutput.writeBuffer.data(), sizeof(configPage2));
}

static void test_legacySerialCommand_P_hexadecimal(void)
{
  for (char asciiPage : { 'a', 'A' })
  {
    LegacyTestStream<1> pageInput;
    pageInput.readBuffer[0] = static_cast<uint8_t>(asciiPage);
    pageInput.inputLength = 1U;
    serialStatusFlag = SERIAL_INACTIVE;

    legacySerialCommand('P', pageInput);

    TEST_ASSERT_EQUAL_UINT16(1U, pageInput.readIndex);
    TEST_ASSERT_EQUAL(SERIAL_INACTIVE, serialStatusFlag);

    LegacyTestStream<2048> pageOutput;
    legacySerialCommand('V', pageOutput);
    TEST_ASSERT_EQUAL_UINT16(getPageSize(warmupPage), pageOutput.writeIndex);
  }
}

static void test_legacySerialCommand_P_incomplete_request(void)
{
  LegacyTestStream<1> pageInput;
  serialStatusFlag = SERIAL_INACTIVE;

  legacySerialCommand('P', pageInput);

  TEST_ASSERT_EQUAL_UINT16(0U, pageInput.readIndex);
  TEST_ASSERT_EQUAL(SERIAL_COMMAND_INPROGRESS_LEGACY, serialStatusFlag);
}

static void test_legacySerialCommand_W_is_read_only(void)
{
  configPage2.aseTaperTime = 0xA1U;
  LegacyTestStream<2> serial;
  serial.readBuffer = {0U, 0xFFU};
  serial.inputLength = 2U;
  serialStatusFlag = SERIAL_INACTIVE;

  legacySerialCommand('W', serial);

  TEST_ASSERT_EQUAL_UINT16(1U, serial.readIndex);
  TEST_ASSERT_EQUAL_UINT8(0xA1U, configPage2.aseTaperTime);
  TEST_ASSERT_EQUAL(SERIAL_INACTIVE, serialStatusFlag);
}

static void test_legacySerialCommand_bootloader_caps(void)
{
  LegacyTestStream<1> serial;
  serial.readBuffer[0] = 0x5AU;
  serial.inputLength = 1U;
  serialStatusFlag = SERIAL_INACTIVE;

  legacySerialCommand('`', serial);

  TEST_ASSERT_EQUAL_UINT8(0x5AU, configPage4.bootloaderCaps);
  TEST_ASSERT_EQUAL(SERIAL_INACTIVE, serialStatusFlag);
}

static void test_legacySerialCommand_G(void)
{
  constexpr uint16_t EEPROM_LENGTH = 3;
  constexpr char BUFFER_MARKER = 'z';
  setStorageAPI(getOneByteStorageApi(EEPROM_LENGTH, 1, BUFFER_MARKER));

  constexpr uint16_t BUFFER_SIZE = EEPROM_LENGTH + 3;
  LegacyTestStream<BUFFER_SIZE> serial;

  legacySerialCommand('G', serial);

  TEST_ASSERT_EQUAL(BUFFER_SIZE, serial.writeIndex);
  TEST_ASSERT_EQUAL_UINT8(lowByte(EEPROM_LENGTH), serial.writeBuffer[0]);
  TEST_ASSERT_EQUAL_UINT8(highByte(EEPROM_LENGTH), serial.writeBuffer[1]);
  TEST_ASSERT_EQUAL_UINT8(',', serial.writeBuffer[2]);
}

static void test_legacySerialCommand_g(void)
{
  constexpr uint16_t EEPROM_LENGTH = 3;
  constexpr char BUFFER_MARKER = 'z';
  setStorageAPI(getOneByteStorageApi(EEPROM_LENGTH, 1, BUFFER_MARKER));

  constexpr uint16_t BUFFER_SIZE = EEPROM_LENGTH + 2;
  LegacyTestStream<BUFFER_SIZE> serial;
  serial.inputLength = BUFFER_SIZE;
  serial.readBuffer[0] = lowByte(EEPROM_LENGTH);
  serial.readBuffer[1] = highByte(EEPROM_LENGTH);

  legacySerialCommand('g', serial);

  TEST_ASSERT_EQUAL(BUFFER_SIZE, serial.readIndex);
  TEST_ASSERT_EQUAL(0, serial.writeIndex);
}

static void test_legacySerialCommand_g_misnatch(void)
{
  constexpr uint16_t EEPROM_LENGTH = 3;
  constexpr char BUFFER_MARKER = 'z';
  setStorageAPI(getOneByteStorageApi(EEPROM_LENGTH, 1, BUFFER_MARKER));

  constexpr uint16_t BUFFER_SIZE = EEPROM_LENGTH + 2;
  LegacyTestStream<BUFFER_SIZE> serial;
  serial.inputLength = BUFFER_SIZE;
  serial.readBuffer[0] = lowByte(16);
  serial.readBuffer[1] = highByte(16);

  legacySerialCommand('g', serial);

  TEST_ASSERT_EQUAL(2, serial.readIndex);
  TEST_ASSERT_EQUAL(0, serial.writeIndex);
}

static void test_sendToothLog_legacy_full(void)
{
  LegacyTestStream<sizeof(toothHistory)> serial;
  toothHistory[0] = 0xAABBCCDDUL;
  toothHistory[1] = 0x12345678UL;
  toothHistoryIndex = 2U;
  currentStatus.isToothLog1Full = true;

  sendToothLog_legacy(serial, 1U);

  TEST_ASSERT_EQUAL_UINT16(4U, serial.writeIndex);
  TEST_ASSERT_EQUAL_UINT8(0x12U, serial.writeBuffer[0]);
  TEST_ASSERT_EQUAL_UINT8(0x34U, serial.writeBuffer[1]);
  TEST_ASSERT_EQUAL_UINT8(0x56U, serial.writeBuffer[2]);
  TEST_ASSERT_EQUAL_UINT8(0x78U, serial.writeBuffer[3]);
  TEST_ASSERT_FALSE(currentStatus.isToothLog1Full);
  TEST_ASSERT_EQUAL_UINT16(0U, toothHistoryIndex);
  TEST_ASSERT_EQUAL(SERIAL_INACTIVE, serialStatusFlag);
}

static void test_sendToothLog_legacy_empty(void)
{
  LegacyTestStream<sizeof(toothHistory)> serial;
  currentStatus.isToothLog1Full = false;

  sendToothLog_legacy(serial, 0U);

  TEST_ASSERT_EQUAL_UINT16(sizeof(toothHistory), serial.writeIndex);
  for (uint16_t i = 0U; i < serial.writeIndex; ++i)
  {
    TEST_ASSERT_EQUAL_UINT8(0U, serial.writeBuffer[i]);
  }
  TEST_ASSERT_EQUAL(SERIAL_INACTIVE, serialStatusFlag);
}

static void test_legacySerialCommand_z_full(void)
{
  LegacyTestStream<sizeof(toothHistory)> serial;
  Stream *previousPrimarySerial = pPrimarySerial;
  pPrimarySerial = &serial;
  toothHistory[0] = 0xAABBCCDDUL;
  toothHistoryIndex = 1U;
  currentStatus.isToothLog1Full = true;
  serialStatusFlag = SERIAL_INACTIVE;

  legacySerialCommand('z', serial);

  TEST_ASSERT_EQUAL_UINT16(sizeof(toothHistory), serial.writeIndex);
  TEST_ASSERT_EQUAL_UINT8(0xAAU, serial.writeBuffer[0]);
  TEST_ASSERT_EQUAL_UINT8(0xBBU, serial.writeBuffer[1]);
  TEST_ASSERT_EQUAL_UINT8(0xCCU, serial.writeBuffer[2]);
  TEST_ASSERT_EQUAL_UINT8(0xDDU, serial.writeBuffer[3]);
  TEST_ASSERT_FALSE(currentStatus.isToothLog1Full);
  TEST_ASSERT_EQUAL_UINT16(0U, toothHistoryIndex);
  TEST_ASSERT_EQUAL(SERIAL_INACTIVE, serialStatusFlag);
  pPrimarySerial = previousPrimarySerial;
}

static void test_legacySerialCommand_z_empty(void)
{
  LegacyTestStream<sizeof(toothHistory)> serial;
  Stream *previousPrimarySerial = pPrimarySerial;
  pPrimarySerial = &serial;
  currentStatus.isToothLog1Full = false;
  serialStatusFlag = SERIAL_INACTIVE;

  legacySerialCommand('z', serial);

  TEST_ASSERT_EQUAL_UINT16(sizeof(toothHistory), serial.writeIndex);
  for (uint16_t i = 0U; i < serial.writeIndex; ++i)
  {
    TEST_ASSERT_EQUAL_UINT8(0U, serial.writeBuffer[i]);
  }
  TEST_ASSERT_EQUAL(SERIAL_INACTIVE, serialStatusFlag);
  pPrimarySerial = previousPrimarySerial;
}

static void test_legacySerialCommand_t_temperature_calibration(void)
{
  const uint16_t payloadLength = 65U;
  LegacyTestStream<payloadLength> serial;
  serial.readBuffer[0] = 1U;
  for (uint16_t i = 1U; i < payloadLength; ++i)
  {
    serial.readBuffer[i] = static_cast<uint8_t>(i & 0xFFU);
  }
  serial.inputLength = payloadLength;
  const uint16_t originalAxis = cltCalibrationTable.axis[0];
  const uint16_t originalValue = cltCalibrationTable.values[0];
  serialStatusFlag = SERIAL_INACTIVE;

  legacySerialCommand('t', serial);

  TEST_ASSERT_EQUAL_UINT16(payloadLength, serial.readIndex);
  TEST_ASSERT_EQUAL_UINT16(0U, serial.writeIndex);
  TEST_ASSERT_EQUAL_UINT16(originalAxis, cltCalibrationTable.axis[0]);
  TEST_ASSERT_EQUAL_UINT16(originalValue, cltCalibrationTable.values[0]);
}

static void test_legacySerialCommand_t_o2_calibration(void)
{
  const uint16_t payloadLength = 1025U;
  LegacyTestStream<payloadLength> serial;
  serial.readBuffer[0] = 2U;
  for (uint16_t i = 1U; i < payloadLength; ++i)
  {
    serial.readBuffer[i] = static_cast<uint8_t>(i & 0xFFU);
  }
  serial.inputLength = payloadLength;
  const uint8_t originalValue = o2CalibrationTable.values[0];
  serialStatusFlag = SERIAL_INACTIVE;

  legacySerialCommand('t', serial);

  TEST_ASSERT_EQUAL_UINT16(payloadLength, serial.readIndex);
  TEST_ASSERT_EQUAL_UINT16(0U, serial.writeIndex);
  TEST_ASSERT_EQUAL_UINT8(originalValue, o2CalibrationTable.values[0]);
}

static void test_legacySerialCommand_T_incomplete_request(void)
{
  LegacyTestStream<5> serial;
  serial.readBuffer = {0U, 0U, 0U, 0U, 1U};
  serial.inputLength = 5U;
  serialStatusFlag = SERIAL_INACTIVE;

  legacySerialCommand('T', serial);

  TEST_ASSERT_EQUAL_UINT16(0U, serial.readIndex);
  TEST_ASSERT_EQUAL_UINT16(0U, serial.writeIndex);
  TEST_ASSERT_EQUAL(SERIAL_COMMAND_INPROGRESS_LEGACY, serialStatusFlag);
}

static void test_legacySerialCommand_T_tooth_log(void)
{
  LegacyTestStream<sizeof(toothHistory)> serial;
  Stream *previousPrimarySerial = pPrimarySerial;
  pPrimarySerial = &serial;
  serial.readBuffer = {0U, 0U, 0U, 0U, 1U, 0U};
  serial.inputLength = 6U;
  toothHistory[0] = 0xAABBCCDDUL;
  toothHistoryIndex = 1U;
  currentStatus.toothLogEnabled = true;
  currentStatus.compositeTriggerUsed = 0U;
  currentStatus.isToothLog1Full = true;
  serialStatusFlag = SERIAL_INACTIVE;

  legacySerialCommand('T', serial);

  TEST_ASSERT_EQUAL_UINT16(6U, serial.readIndex);
  TEST_ASSERT_EQUAL_UINT16(sizeof(toothHistory), serial.writeIndex);
  TEST_ASSERT_EQUAL_UINT8(0xAAU, serial.writeBuffer[0]);
  TEST_ASSERT_EQUAL_UINT8(0xBBU, serial.writeBuffer[1]);
  TEST_ASSERT_EQUAL_UINT8(0xCCU, serial.writeBuffer[2]);
  TEST_ASSERT_EQUAL_UINT8(0xDDU, serial.writeBuffer[3]);
  TEST_ASSERT_FALSE(currentStatus.isToothLog1Full);
  TEST_ASSERT_EQUAL_UINT16(0U, toothHistoryIndex);
  TEST_ASSERT_EQUAL(SERIAL_INACTIVE, serialStatusFlag);
  pPrimarySerial = previousPrimarySerial;
}

static void test_legacySerialCommand_T_composite_log(void)
{
  LegacyTestStream<5U * TOOTH_LOG_SIZE> serial;
  Stream *previousPrimarySerial = pPrimarySerial;
  pPrimarySerial = &serial;
  serial.readBuffer = {0U, 0U, 0U, 0U, 1U, 0U};
  serial.inputLength = 6U;
  toothHistory[0] = 0x01020304UL;
  compositeLogHistory[0] = 0xA5U;
  toothHistoryIndex = 1U;
  currentStatus.toothLogEnabled = false;
  currentStatus.compositeTriggerUsed = 2U;
  currentStatus.isToothLog1Full = true;
  serialStatusFlag = SERIAL_INACTIVE;

  legacySerialCommand('T', serial);

  TEST_ASSERT_EQUAL_UINT16(6U, serial.readIndex);
  TEST_ASSERT_EQUAL_UINT16(5U * TOOTH_LOG_SIZE, serial.writeIndex);
  TEST_ASSERT_EQUAL_UINT8(0x01U, serial.writeBuffer[0]);
  TEST_ASSERT_EQUAL_UINT8(0x02U, serial.writeBuffer[1]);
  TEST_ASSERT_EQUAL_UINT8(0x03U, serial.writeBuffer[2]);
  TEST_ASSERT_EQUAL_UINT8(0x04U, serial.writeBuffer[3]);
  TEST_ASSERT_EQUAL_UINT8(0xA5U, serial.writeBuffer[4]);
  TEST_ASSERT_FALSE(currentStatus.isToothLog1Full);
  TEST_ASSERT_EQUAL_UINT16(0U, toothHistoryIndex);
  TEST_ASSERT_EQUAL(SERIAL_INACTIVE, serialStatusFlag);
  pPrimarySerial = previousPrimarySerial;
}

static void test_legacySerialCommand_T_no_logger(void)
{
  LegacyTestStream<6> serial;
  serial.readBuffer = {0U, 0U, 0U, 0U, 1U, 0U};
  serial.inputLength = 6U;
  currentStatus.toothLogEnabled = false;
  currentStatus.compositeTriggerUsed = 0U;
  serialStatusFlag = SERIAL_INACTIVE;

  legacySerialCommand('T', serial);

  TEST_ASSERT_EQUAL_UINT16(6U, serial.readIndex);
  TEST_ASSERT_EQUAL_UINT16(0U, serial.writeIndex);
  TEST_ASSERT_EQUAL(SERIAL_INACTIVE, serialStatusFlag);
}

static void test_sendCompositeLog_legacy_resume(void)
{
  toothHistory[0] = 0x01020304UL;
  toothHistory[1] = 0x11223344UL;
  compositeLogHistory[0] = 0xA5U;
  compositeLogHistory[1] = 0x5AU;
  toothHistoryIndex = 2U;
  currentStatus.isToothLog1Full = true;

  constexpr uint16_t WRITE_PREFIX_SIZE = 0;
  constexpr uint16_t ONE_ITEM_SIZE = WRITE_PREFIX_SIZE + sizeof(toothHistory[0]) + sizeof(compositeLogHistory[0]);
  {
    LegacyTestStream<ONE_ITEM_SIZE> serial;
    sendCompositeLog_legacy(serial, 0U);

    TEST_ASSERT_EQUAL_UINT16(serial.writeBuffer.size(), serial.writeIndex);
    TEST_ASSERT_EQUAL_UINT8(0x01U, serial.writeBuffer[0]);
    TEST_ASSERT_EQUAL_UINT8(0x02U, serial.writeBuffer[1]);
    TEST_ASSERT_EQUAL_UINT8(0x03U, serial.writeBuffer[2]);
    TEST_ASSERT_EQUAL_UINT8(0x04U, serial.writeBuffer[3]);
    TEST_ASSERT_EQUAL_UINT8(0xA5U, serial.writeBuffer[4]);
    TEST_ASSERT_EQUAL(1U, logItemsTransmitted);
    TEST_ASSERT_EQUAL(SERIAL_TRANSMIT_COMPOSITE_INPROGRESS_LEGACY, serialStatusFlag);
    TEST_ASSERT_TRUE(currentStatus.isToothLog1Full);
    TEST_ASSERT_EQUAL_UINT16(2U, toothHistoryIndex);
  }

  constexpr uint16_t WRITE_POSTFIX_SIZE = 0;
  constexpr uint16_t ALL_ITEM_SIZE = WRITE_PREFIX_SIZE + sizeof(toothHistory) + sizeof(compositeLogHistory) + WRITE_POSTFIX_SIZE;
  {
    LegacyTestStream<ALL_ITEM_SIZE-ONE_ITEM_SIZE> serial;
    sendCompositeLog_legacy(serial, logItemsTransmitted);

    TEST_ASSERT_EQUAL_UINT16(serial.writeBuffer.size(), serial.writeIndex);
    TEST_ASSERT_EQUAL_UINT8(0x11U, serial.writeBuffer[0]);
    TEST_ASSERT_EQUAL_UINT8(0x22U, serial.writeBuffer[1]);
    TEST_ASSERT_EQUAL_UINT8(0x33U, serial.writeBuffer[2]);
    TEST_ASSERT_EQUAL_UINT8(0x44U, serial.writeBuffer[3]);
    TEST_ASSERT_EQUAL_UINT8(0x5AU, serial.writeBuffer[4]);
    TEST_ASSERT_FALSE(currentStatus.isToothLog1Full);
    TEST_ASSERT_EQUAL_UINT16(0U, toothHistoryIndex);
    TEST_ASSERT_EQUAL(SERIAL_INACTIVE, serialStatusFlag);
  }
}

static void test_sendCompositeLog_legacy_empty(void)
{
  LegacyTestStream<5U * TOOTH_LOG_SIZE> serial;
  currentStatus.isToothLog1Full = false;

  sendCompositeLog_legacy(serial, 0U);

  TEST_ASSERT_EQUAL_UINT16(5U * TOOTH_LOG_SIZE, serial.writeIndex);
  for (uint16_t i = 0U; i < serial.writeIndex; ++i)
  {
    TEST_ASSERT_EQUAL_UINT8(0U, serial.writeBuffer[i]);
  }
  TEST_ASSERT_EQUAL(SERIAL_INACTIVE, serialStatusFlag);
}

void testLegacyComms(void)
{
  SET_UNITY_FILENAME()
  {
    RUN_TEST_P(test_sendValuesLegacy);
    RUN_TEST_P(test_sendValues);
    RUN_TEST_P(test_legacySerialHandler_b_and_B);
    RUN_TEST_P(test_legacySerialHandler_d);
    RUN_TEST_P(test_legacySerialHandler_chunk_write);
    RUN_TEST_P(test_legacySerialHandler_M);
    RUN_TEST_P(test_legacySerialHandler_p);
    RUN_TEST_P(test_legacySerialHandler_r);
    RUN_TEST_P(test_legacySerialCommand_c);
    RUN_TEST_P(test_legacySerialCommand_C);
    RUN_TEST_P(test_legacySerialCommand_m);
    RUN_TEST_P(test_legacySerialCommand_A);
    RUN_TEST_P(test_legacySerialCommand_d_complete_request);
    RUN_TEST_P(test_legacySerialCommand_d_incomplete_request);
    RUN_TEST_P(test_legacySerialCommand_E_incomplete_request);
    RUN_TEST_P(test_legacySerialCommand_E_enable_test_mode);
    RUN_TEST_P(test_legacySerialCommand_E_disable_test_mode);
    RUN_TEST_P(test_legacySerialCommand_b);
    RUN_TEST_P(test_legacySerialCommand_B);
    RUN_TEST_P(test_legacySerialCommand_H);
    RUN_TEST_P(test_legacySerialCommand_h);
    RUN_TEST_P(test_legacySerialCommand_J);
    RUN_TEST_P(test_legacySerialCommand_j);
    RUN_TEST_P(test_legacySerialCommand_O);
    RUN_TEST_P(test_legacySerialCommand_o);
    RUN_TEST_P(test_legacySerialCommand_X);
    RUN_TEST_P(test_legacySerialCommand_x);
    RUN_TEST_P(test_legacySerialCommand_a_complete_request);
    RUN_TEST_P(test_legacySerialCommand_a_incomplete_request);
    RUN_TEST_P(test_legacySerialCommand_M);
    RUN_TEST_P(test_legacySerialCommand_w_incomplete_header);
    RUN_TEST_P(test_legacySerialCommand_w_complete_header);
    RUN_TEST_P(test_legacySerialCommand_p);
    RUN_TEST_P(test_legacySerialCommand_p_incomplete_request);
    RUN_TEST_P(test_legacySerialCommand_p_reads_multiple_values);
    RUN_TEST_P(test_legacySerialCommand_p_zero_length);
    RUN_TEST_P(test_legacySerialCommand_r_incomplete_request);
    RUN_TEST_P(test_legacySerialCommand_r_output_channels);
    RUN_TEST_P(test_legacySerialCommand_r_unsupported_command);
    RUN_TEST_P(test_legacySerialCommand_P_and_V);
    RUN_TEST_P(test_legacySerialCommand_P_hexadecimal);
    RUN_TEST_P(test_legacySerialCommand_P_incomplete_request);
    RUN_TEST_P(test_legacySerialCommand_W_is_read_only);
    RUN_TEST_P(test_legacySerialCommand_bootloader_caps);
    RUN_TEST_P(test_legacySerialCommand_G);
    RUN_TEST_P(test_legacySerialCommand_g);
    RUN_TEST_P(test_legacySerialCommand_g_misnatch);
    RUN_TEST_P(test_sendPage_none);
    RUN_TEST_P(test_sendPage_struct);
    RUN_TEST_P(test_sendPage_table);
    RUN_TEST_P(test_sendToothLog_legacy_full);
    RUN_TEST_P(test_sendToothLog_legacy_empty);
    RUN_TEST_P(test_legacySerialCommand_z_full);
    RUN_TEST_P(test_legacySerialCommand_z_empty);
    RUN_TEST_P(test_legacySerialCommand_t_temperature_calibration);
    RUN_TEST_P(test_legacySerialCommand_t_o2_calibration);
    RUN_TEST_P(test_legacySerialCommand_T_incomplete_request);
    RUN_TEST_P(test_legacySerialCommand_T_tooth_log);
    RUN_TEST_P(test_legacySerialCommand_T_composite_log);
    RUN_TEST_P(test_legacySerialCommand_T_no_logger);
    RUN_TEST_P(test_sendCompositeLog_legacy_resume);
    RUN_TEST_P(test_sendCompositeLog_legacy_empty);
  }
}
