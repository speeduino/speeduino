#include <unity.h>
#include "logger.h"
#include "../test_utils.h"
#include "globals.h"
#include "scheduler_fuel_controller.h"
#include "decoder_builder.h"

extern byte getTSLogEntry(const statuses &current, uint16_t byteNum);
extern int16_t getReadableLogEntry(const statuses &current, uint16_t logIndex);
extern float getReadableFloatLogEntry(const statuses &current, uint16_t logIndex);
extern uint8_t getLegacySecondarySerialLogEntry(const statuses &current, uint16_t byteNum);

// Mirror of the static fsIntIndex[] table inside is2ByteEntry().
// MUST be kept in sync with logger.cpp.
static constexpr uint8_t expected_2byte_keys[] = {
  4, 14, 17, 22, 26, 28, 33, 42, 44, 46, 48, 50, 52, 54, 56, 58, 60, 62,
  64, 66, 68, 70, 72, 76, 78, 80, 82, 86, 88, 90, 93, 95, 99, 104, 111,
  121, 125, 130, 132, 134, 136
};

static bool isInExpected(uint8_t key)
{
  for (uint8_t i = 0U; i < (sizeof(expected_2byte_keys) / sizeof(expected_2byte_keys[0])); ++i)
  {
    if (expected_2byte_keys[i] == key) { return true; }
  }
  return false;
}

static void test_is2ByteEntry_known_2byte_keys(void)
{
  for (uint8_t i = 0U; i < (sizeof(expected_2byte_keys) / sizeof(expected_2byte_keys[0])); ++i)
  {
    TEST_ASSERT_TRUE_MESSAGE(is2ByteEntry(expected_2byte_keys[i]),
                             "Expected key to be a 2-byte entry");
  }
}

static void test_is2ByteEntry_exhaustive_complement(void)
{
  // Validate every byte 0..254 against the known-good list.
  // (Skip 255 because it's outside the table's documented range.)
  for (uint16_t k = 0U; k < 255U; ++k)
  {
    bool actual = is2ByteEntry((uint8_t)k);
    bool expected = isInExpected((uint8_t)k);
    TEST_ASSERT_EQUAL_MESSAGE(expected, actual,
                              "is2ByteEntry mismatch for key");
  }
}

static void test_is2ByteEntry_edges(void)
{
  // First entry in the table
  TEST_ASSERT_TRUE(is2ByteEntry(4U));
  // Last entry in the table
  TEST_ASSERT_TRUE(is2ByteEntry(136U));
  // Just below the lowest entry
  TEST_ASSERT_FALSE(is2ByteEntry(0U));
  TEST_ASSERT_FALSE(is2ByteEntry(3U));
  // Just above the highest entry
  TEST_ASSERT_FALSE(is2ByteEntry(137U));
  TEST_ASSERT_FALSE(is2ByteEntry(200U));
}

static uint8_t nextFill(uint8_t &fill)
{
  ++fill;
  if (fill==0) { ++fill; }
  return fill;
}

template <typename T16>
static T16 nextFill(T16 &fill)
{
  ++fill;
  while(lowByte(fill)==0)
  {
    ++fill;
  }
  while(highByte(fill)==0)
  {
    fill += 0xFF;
  }
  return fill;
}

// ============================ getTSLogEntry sweep ===========================
//
// The TS log has one byte per index in [0, LOG_ENTRY_SIZE). Asserting every
// returned value would mean re-encoding the whole struct mapping, which is
// the implementation we're trying to test. So the sweep just checks every
// byte can be retrieved without crashing — that fires every case branch in
// the giant getTSLogEntry switch and pulls a lot of related helpers in too.

static statuses initialiseLogEntries(void)
{
  statuses current = {};

  uint8_t u8Fill = 1;
  int8_t i8Fill = 1;
  uint16_t u16Fill = 256;
  int16_t i16Fill = 256;
  uint32_t u32Fill = 65536UL;

  current.injPrimed = true;
  current.RPM = nextFill(u16Fill);
  current.RPMdiv100 = nextFill(u8Fill);
  current.baroADC = nextFill(u16Fill);
  current.MAP = nextFill(u16Fill);
  current.EMAP = nextFill(u16Fill);
  current.baro = nextFill(u8Fill);
  current.TPS = nextFill(u8Fill);
  current.tpsADC = nextFill(u8Fill);
  current.tpsDOT = nextFill(i16Fill);
  current.TPSlast = nextFill(u8Fill);
  current.mapDOT = nextFill(i16Fill);
  current.rpmDOT = nextFill(i16Fill);
  current.VE = nextFill(u8Fill);
  current.VE1 = nextFill(u8Fill);
  current.VE2 = nextFill(u8Fill);
  current.O2 = nextFill(u8Fill);
  current.O2_2 = nextFill(u8Fill);
  current.coolant = nextFill(i16Fill);
  current.cltADC = nextFill(u16Fill);
  current.IAT = nextFill(i16Fill);
  current.iatADC = nextFill(u16Fill);
  current.O2ADC = nextFill(u16Fill);
  current.O2_2ADC = nextFill(u16Fill);
  current.dwell = nextFill(u16Fill);
  current.actualDwell = nextFill(u16Fill);
  current.dwellCorrection = nextFill(u8Fill);
  current.battery10 = nextFill(u8Fill);
  current.advance = i8Fill++;
  current.advance1 = i8Fill++;
  current.advance2 = i8Fill++;
  current.totalFuelCorrectionPct = nextFill(u16Fill);
  current.fuelCorrections.acceleration = nextFill(u16Fill);
  current.fuelCorrections.closedLoopAFR = nextFill(u8Fill);
  current.fuelCorrections.wue = nextFill(u8Fill);
  current.fuelCorrections.battery = nextFill(u8Fill);
  current.fuelCorrections.iat = nextFill(u8Fill);
  current.fuelCorrections.baro = nextFill(u8Fill);
  current.fuelCorrections.launch = nextFill(u8Fill);
  current.fuelCorrections.flex = nextFill(u8Fill);
  current.fuelCorrections.fuelTemp = nextFill(u8Fill);
  current.flexIgnCorrection = i8Fill++;
  current.afrTarget = nextFill(u8Fill);
  current.CLIdleTarget = nextFill(u8Fill);
  current.idleUpActive = true;
  current.CTPSActive = true;
  current.ethanolPct = nextFill(u8Fill);
  current.fuelTemp = i8Fill++;
  current.AEStartTime = u32Fill++;
  current.isDFCOActive = true;
  current.isToothLog1Full = true;
  current.softLimitActive = true;
  current.idleOn = true;
  current.secondFuelTableActive = true;
  current.vssUiRefresh = true;
  current.wmiTankEmpty = true;
  current.burnPending = true;
  current.stagingActive = true;
  current.commCompat = true;
  current.allowLegacyComms = true;
  current.secondSparkTableActive = true;
  current.knockRetardActive = true;
  current.knockPulseDetected = true;
  current.aseIsActive = true;
  current.wueIsActive = true;
  current.isAcceleratingTPS = true;
  current.isDeceleratingTPS = true;
  // EngineRotationStatus rotationStatus
  current.runSecs = nextFill(u8Fill);
  current.secl = nextFill(u8Fill);
  current.loopsPerSecond = nextFill(u16Fill);
  current.startRevolutions = u32Fill++;
  current.boostTarget = nextFill(u16Fill);
  current.isTestModeActive = true;
  current.testActive = true;
  current.boostDuty = nextFill(u16Fill);
  current.idleLoad = nextFill(u8Fill);
  current.canin[0] = nextFill(u16Fill);
  current.canin[1] = nextFill(u16Fill);
  current.canin[2] = nextFill(u16Fill);
  current.canin[3] = nextFill(u16Fill);
  current.canin[4] = nextFill(u16Fill);
  current.canin[5] = nextFill(u16Fill);
  current.canin[6] = nextFill(u16Fill);
  current.canin[7] = nextFill(u16Fill);
  current.canin[8] = nextFill(u16Fill);
  current.canin[9] = nextFill(u16Fill);
  current.canin[10] = nextFill(u16Fill);
  current.canin[11] = nextFill(u16Fill);
  current.canin[12] = nextFill(u16Fill);
  current.canin[13] = nextFill(u16Fill);
  current.canin[14] = nextFill(u16Fill);
  current.canin[15] = nextFill(u16Fill);
  current.crankRPM = nextFill(u16Fill);
  current.flexBoostCorrection = nextFill(i16Fill);
  current.nitrousStatus = nextFill(u8Fill);
  current.nSquirts = nextFill(u8Fill);
  current.fuelLoad = nextFill(u16Fill);
  current.ignLoad = nextFill(u16Fill);
  current.syncLossCounter = nextFill(u8Fill);
  current.knockRetard = nextFill(u8Fill);
  current.knockCount = nextFill(u8Fill);
  current.toothLogEnabled = true;
  current.compositeTriggerUsed = nextFill(u8Fill);
  current.injAngle = nextFill(u16Fill);
  current.fuelCorrections.ase = nextFill(u8Fill);
  current.vss = nextFill(u16Fill);
  current.gear = nextFill(u8Fill);
  current.fuelPressure = nextFill(u8Fill);
  current.oilPressure = nextFill(u8Fill);
  current.engineProtect.rpm = true;
  current.engineProtect.coolant = true;
  current.engineProtect.boostCut = true;
  current.engineProtect.oil = true;
  current.engineProtect.afr = true;
  current.ioError = true;
  current.fanDuty = nextFill(u8Fill);
  current.wmiPW = nextFill(u8Fill);
  current.sdCardPresent = true;
  current.sdCardType = nextFill(u16Fill);
  current.sdCardReady = true;
  current.sdCardLogging = true;
  current.sdCardError = true;
  current.sdCardFS = nextFill(u16Fill);
  current.sdCardUnused = true;
  current.systemTemp = nextFill(u8Fill);
  current.revolutionTime = u32Fill++;
  current.maxIgnOutputs = nextFill(u8Fill);
  current.injLayout = nextFill(u8Fill);
  current.injOutputs = { 3, 1 };
  current.vvt1.angle = nextFill(i16Fill);
  current.vvt1.duty = nextFill(u8Fill);
  current.vvt1.targetAngle = nextFill(u8Fill);
  current.vvt2.angle = nextFill(i16Fill);
  current.vvt2.duty = nextFill(u8Fill);
  current.vvt2.targetAngle = nextFill(u8Fill);
  // vvtStatus_t vvt1
  // vvtStatus_t vvt2
  // launchStatus_t launchStatus
  current.acStatus.acRequested = true;
  current.acStatus.compressorOn = true;
  current.acStatus.rpmLockoutActive = true;
  current.acStatus.tpsLockoutActive = true;
  current.acStatus.turningOn = true;
  current.acStatus.cltLockoutActive = true;
  current.acStatus.fanOn = true;

  fuelSchedule1.pw = UINT16_MAX;
#if (INJ_CHANNELS >= 2)
  fuelSchedule2.pw = UINT16_MAX;
#endif
#if (INJ_CHANNELS >= 3)
  fuelSchedule3.pw = UINT16_MAX;
#endif
#if (INJ_CHANNELS >= 4)
  fuelSchedule4.pw = UINT16_MAX;
#endif
#if (INJ_CHANNELS >= 5)
  fuelSchedule5.pw = UINT16_MAX;
#endif
#if (INJ_CHANNELS >= 6)
  fuelSchedule6.pw = UINT16_MAX;
#endif
#if (INJ_CHANNELS >= 7)
  fuelSchedule7.pw = UINT16_MAX;
#endif
#if (INJ_CHANNELS >= 8)
  fuelSchedule8.pw = UINT16_MAX;
#endif
  
  return current;
}

// template <typename T, uint8_t N>
// void dump(T (&var)[N])
// {
//   char msg[32];
  
//   char *pBuf = (char*)&var;
//   for (size_t i = 0; i < sizeof(var); ++i, ++pBuf)
//   {
//     uint8_t out = *pBuf;
//     snprintf(msg, _countof(msg)-1, "0x%02" PRIx8 ", ", out);
//     TEST_MESSAGE(msg);
//   }
// }

static void test_getTSLogEntry_sweep_all_indices(void)
{
  auto current = initialiseLogEntries();

  uint8_t actual[LOG_ENTRY_SIZE] = {};
  for (uint16_t i = 0U; i < _countof(actual); ++i)
  {
    actual[i] = getTSLogEntry(current, i);
    char msg[64];
    sprintf(msg, "%" PRIu16, i);
    if ((i!=75) && (i!=115) && (i!=139)
#if INJ_CHANNELS < 5
      && (i!=130) && (i!=131)
#endif
#if INJ_CHANNELS < 6
      && (i!=132) && (i!=133)
#endif
#if INJ_CHANNELS < 7
      && (i!=134) && (i!=135)
#endif
#if INJ_CHANNELS < 8
      && (i!=136) && (i!=137)
#endif
    )
    {
      TEST_ASSERT_NOT_EQUAL_MESSAGE(0, actual[i], msg);
    };
  }
  // Fix free RAM
  actual[28] = 0;
  actual[29] = 0;
  // Nuke conditional compile pulse widths
  actual[130] = 0;
  actual[131] = 0;
  actual[132] = 0;
  actual[133] = 0;
  actual[134] = 0;
  actual[135] = 0;
  actual[136] = 0;
  actual[137] = 0;
  
  const uint8_t expected[_countof(actual)] = {
    0x1A, 0x50, 0x3C, 0x1E, 0x03, 0x01, 0x2D, 0x2C, 0x10, 0x0D, 0x0A, 0x0E, 0x11, 0x0F, 0x01, 0x01, 
    0x86, 0x0B, 0x01, 0x08, 0x09, 0x16, 0x01, 0x01, 0x01, 0x04, 0x0D, 0x01, 0x00, 0x00, 0x87, 0x03, 
    0x48, 0x03, 0x01, 0x18, 0x14, 0x04, 0x1B, 0x02, 0x0B, 0x03, 0x10, 0x01, 0x11, 0x01, 0x12, 0x01, 
    0x13, 0x01, 0x14, 0x01, 0x15, 0x01, 0x16, 0x01, 0x17, 0x01, 0x18, 0x01, 0x19, 0x01, 0x1A, 0x01, 
    0x1B, 0x01, 0x1C, 0x01, 0x1D, 0x01, 0x1E, 0x01, 0x1F, 0x01, 0x05, 0x00, 0xFF, 0xFF, 0xFF, 0xFF, 
    0xFF, 0xFF, 0xFF, 0xFF, 0xAE, 0x9F, 0x21, 0x01, 0x22, 0x01, 0x09, 0x01, 0x17, 0x02, 0x01, 0x07, 
    0x01, 0x2C, 0x2B, 0x06, 0x01, 0x12, 0x07, 0x22, 0x24, 0x01, 0x23, 0x24, 0x25, 0x27, 0xF9, 0x08, 
    0x01, 0x2E, 0x2D, 0x00, 0x2D, 0x15, 0x02, 0x03, 0x9F, 0x04, 0x01, 0x26, 0x7F, 0x0A, 0x01, 0x1C, 
    0x20, 0x1F, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x28, 
  };
  TEST_ASSERT_EQUAL_MEMORY(expected, actual, sizeof(actual));
}

static void test_getTSLogEntry_secl_byte0(void)
{
  currentStatus = {};
  currentStatus.secl = 42U;
  TEST_ASSERT_EQUAL_UINT8(42U, getTSLogEntry(0));
}

static void test_getTSLogEntry_rpm_split_into_low_and_high(void)
{
  currentStatus = {};
  currentStatus.RPM = 0x1234U;
  TEST_ASSERT_EQUAL_UINT8(0x34U, getTSLogEntry(14));
  TEST_ASSERT_EQUAL_UINT8(0x12U, getTSLogEntry(15));
}

static void test_getTSLogEntry_engine_status_byte2_running(void)
{
  currentStatus = {};
  currentStatus.rotationStatus  = EngineRotationStatus::Running;
  TEST_ASSERT_EQUAL_UINT8(0x01U, getTSLogEntry(2));
}

// ============================ getReadableLogEntry sweep =====================

static void test_getReadableLogEntry_sweep_all_indices(void)
{
  auto current = initialiseLogEntries();

  int16_t actual[READABLE_LOG_ENTRY_SIZE+1] = {};
  for (uint16_t i = 0U; i < _countof(actual); ++i)
  {
    actual[i] = getReadableLogEntry(current, i);
    char msg[64];
    sprintf(msg, "%" PRIu16, i);
    if ((i!=32) && (i!=59) && (i!=52) && (i!=81)
#if INJ_CHANNELS < 5
      && (i!=94)
#endif
#if INJ_CHANNELS < 6
      && (i!=95)
#endif
#if INJ_CHANNELS < 7
      && (i!=96)
#endif
#if INJ_CHANNELS < 8
      && (i!=97)
#endif
    )
    {
      TEST_ASSERT_NOT_EQUAL_MESSAGE(0, actual[i], msg);
    };
  }
  // Fix free RAM
  actual[23] = 0;
  // Nuke conditional compile pulse widths
  actual[54] = 0;
  actual[55] = 0;
  actual[56] = 0;
  actual[94] = 0;
  actual[95] = 0;
  actual[96] = 0;
  actual[97] = 0;
  
  const uint8_t expected[sizeof(actual)] = {
    0x1a, 0x00, 0x50, 0x00, 0x3c, 0x00, 0x1e, 0x00, 0x03, 0x01, 0x05, 0x01, 0x04, 0x01, 0x10, 0x00, 
    0x0d, 0x00, 0x0a, 0x00, 0x0e, 0x00, 0x11, 0x00, 0x0f, 0x00, 0x01, 0x01, 0x0c, 0x01, 0x0b, 0x01, 
    0x08, 0x00, 0x09, 0x00, 0x16, 0x00, 0x01, 0x01, 0x01, 0x00, 0x04, 0x00, 0x0d, 0x01, 0x00, 0x00, 
    0x0e, 0x01, 0x0f, 0x01, 0x48, 0x00, 0x03, 0x01, 0x18, 0x00, 0x14, 0x00, 0x04, 0x00, 0x1b, 0x00, 
    0x02, 0x00, 0x0b, 0x00, 0x03, 0x00, 0x10, 0x01, 0x11, 0x01, 0x12, 0x01, 0x13, 0x01, 0x14, 0x01, 
    0x15, 0x01, 0x16, 0x01, 0x17, 0x01, 0x18, 0x01, 0x19, 0x01, 0x1a, 0x01, 0x1b, 0x01, 0x1c, 0x01, 
    0x1d, 0x01, 0x1e, 0x01, 0x1f, 0x01, 0x05, 0x00, 0x00, 0x00, 0xff, 0xff, 0x00, 0x00, 0x00, 0x00, 
    0x00, 0x00, 0xae, 0x00, 0x9f, 0x00, 0x00, 0x00, 0x21, 0x01, 0x22, 0x01, 0x09, 0x01, 0x17, 0x00, 
    0x02, 0x01, 0x07, 0x01, 0x2c, 0x00, 0x2b, 0x00, 0x06, 0x01, 0x12, 0x00, 0x07, 0x00, 0x22, 0x00, 
    0x24, 0x01, 0x23, 0x00, 0x24, 0x00, 0x25, 0x00, 0x27, 0x00, 0xf9, 0x00, 0x08, 0x01, 0x2e, 0x00, 
    0x2d, 0x00, 0x00, 0x00, 0x05, 0x00, 0x15, 0x00, 0x02, 0x00, 0x03, 0x00, 0x9f, 0x00, 0x04, 0x01, 
    0x26, 0x00, 0x7f, 0x00, 0x0a, 0x01, 0x1c, 0x00, 0x20, 0x00, 0x1f, 0x00, 0x00, 0x00, 0x00, 0x00, 
    0x00, 0x00, 0x00, 0x00, 0x28, 0x00, 
  };
  TEST_ASSERT_EQUAL_MEMORY(expected, actual, sizeof(actual));
}

static void test_getReadableLogEntry_rpm_returns_full_value(void)
{
  currentStatus = {};
  currentStatus.RPM = 4321U;
  TEST_ASSERT_EQUAL_INT16(4321, getReadableLogEntry(13));
}

// ============================ Float log sweep ===============================

#if defined(FPU_MAX_SIZE) && FPU_MAX_SIZE >= 32
static void test_getReadableFloatLogEntry_sweep(void)
{
  currentStatus = {};
  for (uint16_t i = 0U; i < LOG_ENTRY_SIZE; ++i)
  {
    (void)getReadableFloatLogEntry(i);
  }
  TEST_PASS();
}

static void test_getReadableFloatLogEntry_battery_voltage(void)
{
  currentStatus = {};
  currentStatus.battery10 = 138U;   // 13.8V
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 13.8f, getReadableFloatLogEntry(8));
}

static void test_getReadableFloatLogEntry_falls_back_to_int(void)
{
  // logIndex 13 (RPM) is not a float field so it should pass through to
  // getReadableLogEntry().
  currentStatus = {};
  currentStatus.RPM = 4321U;
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 4321.0f, getReadableFloatLogEntry(13));
}
#endif

// ============================ Legacy secondary log sweep ====================

static void test_getLegacySecondarySerialLogEntry_sweep(void)
{
  auto current = initialiseLogEntries();

  uint8_t actual[SECONDARY_LOG_ENTRY_SIZE+1] = {};
  for (uint16_t i = 0U; i < _countof(actual); ++i)
  {
    actual[i] = getLegacySecondarySerialLogEntry(current, i);
    char msg[64];
    sprintf(msg, "%" PRIu16, i);
    if ((i!=74) && (i!=110) && (i!=38))
    {
      TEST_ASSERT_NOT_EQUAL_MESSAGE(0, actual[i], msg);
    };
  }
  // Fix free RAM
  actual[27] = 0;
  actual[28] = 0;
  
  const uint8_t expected[_countof(actual)] = {
    0x1A, 0x50, 0x3C, 0x03, 0x03, 0x01, 0x2D, 0x2C, 0x10, 0x0D, 0x0A, 0x0E, 0x11, 0x0F, 0x01, 0x01, 
    0x0C, 0x0B, 0x07, 0x16, 0xFF, 0xFF, 0x19, 0x01, 0x04, 0x0D, 0x01, 0x00, 0x00, 0x87, 0x02, 0x48, 
    0x03, 0x01, 0x18, 0x14, 0x04, 0x1B, 0x02, 0x0B, 0x03, 0x10, 0x01, 0x11, 0x01, 0x12, 0x01, 0x13,
    0x01, 0x14, 0x01, 0x15, 0x01, 0x16, 0x01, 0x17, 0x01, 0x18, 0x01, 0x19, 0x01, 0x1A, 0x01, 0x1B, 
    0x01, 0x1C, 0x01, 0x1D, 0x01, 0x1E, 0x01, 0x1F, 0x01, 0x05, 0x00, 0x13, 0xFF, 0xFF, 0xFF, 0xFF, 
    0xFF, 0xFF, 0xAE, 0x9F, 0x21, 0x01, 0x22, 0x01, 0x23, 0x01, 0x1B, 0x17, 0x19, 0x07, 0x2C, 0x2B, 
    0x06, 0x01, 0x12, 0x22, 0x24, 0x01, 0x23, 0x24, 0x25, 0x27, 0xF9, 0x08, 0x2E, 0x2D, 0x00, 0x2D, 
    0x15, 0x08, 0x09, 0x02, 0x03, 0x1C, 0x9F, 0x04, 0x01, 0x26, 0x7F, 
  };
  TEST_ASSERT_EQUAL_MEMORY(expected, actual, sizeof(actual));
}

static void test_getLegacySecondarySerialLogEntry_secl_byte0(void)
{
  currentStatus = {};
  currentStatus.secl = 99U;
  TEST_ASSERT_EQUAL_UINT8(99U, getLegacySecondarySerialLogEntry(0));
}

void testGetEntry(void)
{
  SET_UNITY_FILENAME()
  {
    RUN_TEST_P(test_is2ByteEntry_known_2byte_keys);
    RUN_TEST_P(test_is2ByteEntry_exhaustive_complement);
    RUN_TEST_P(test_is2ByteEntry_edges);

    RUN_TEST_P(test_getTSLogEntry_sweep_all_indices);
    RUN_TEST_P(test_getTSLogEntry_secl_byte0);
    RUN_TEST_P(test_getTSLogEntry_rpm_split_into_low_and_high);
    RUN_TEST_P(test_getTSLogEntry_engine_status_byte2_running);

    RUN_TEST_P(test_getReadableLogEntry_sweep_all_indices);
    RUN_TEST_P(test_getReadableLogEntry_rpm_returns_full_value);

#if defined(FPU_MAX_SIZE) && FPU_MAX_SIZE >= 32
    RUN_TEST_P(test_getReadableFloatLogEntry_sweep);
    RUN_TEST_P(test_getReadableFloatLogEntry_battery_voltage);
    RUN_TEST_P(test_getReadableFloatLogEntry_falls_back_to_int);
#endif

    RUN_TEST_P(test_getLegacySecondarySerialLogEntry_sweep);
    RUN_TEST_P(test_getLegacySecondarySerialLogEntry_secl_byte0);
  }
}
