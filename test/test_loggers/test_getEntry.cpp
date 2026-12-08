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

// ============================ getTSLogEntry sweep ===========================
//
// The TS log has one byte per index in [0, LOG_ENTRY_SIZE). Asserting every
// returned value would mean re-encoding the whole struct mapping, which is
// the implementation we're trying to test. So the sweep just checks every
// byte can be retrieved without crashing — that fires every case branch in
// the giant getTSLogEntry switch and pulls a lot of related helpers in too.

static statuses initialiseLogEntries(void)
{
  statuses current;

  char fill = 1;
  char *pBuf = (char*)&current;
  for (size_t i = 0; i < sizeof(current); ++i, ++pBuf, ++fill)
  {
    *pBuf = fill;
  }
  current.decoder = decoder_builder_t().build();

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

static void test_getTSLogEntry_sweep_all_indices(void)
{
  auto current = initialiseLogEntries();

  uint8_t actual[LOG_ENTRY_SIZE+1] = {};
  for (uint16_t i = 0U; i < _countof(actual); ++i)
  {
    actual[i] = getTSLogEntry(current, i);
    char msg[64];
    sprintf(msg, "%" PRIu16, i);
    if ((i!=39) && (i!=75) && (i!=115))
    {
      TEST_ASSERT_NOT_EQUAL_MESSAGE(0, actual[i], msg);
    };
  }
  // Fix free RAM
  actual[28] = 0;
  actual[29] = 0;
  
  const uint8_t expected[_countof(actual)] = {
    94, 16, 52, 151, 9, 10, 85, 77, 71, 60, 32, 69, 72, 70, 3, 4, 33,
    65, 66, 30, 31, 78, 17, 18, 61, 14, 95, 96, 0, 0, 50, 16, 67,
    25, 26, 82, 75, 77, 107, 1, 33, 13, 109, 110, 111, 112, 113, 114, 115, 116,
    117, 118, 119, 120, 121, 122, 123, 124, 125, 126, 127, 128, 129, 130, 131, 132,
    133, 134, 135, 136, 137, 138, 139, 140, 15, 0, 255, 255, 255, 255, 255, 255, 255,
    255, 70, 146, 147, 148, 149, 150, 55, 56, 79, 21, 22, 53, 54, 55, 56,
    143, 144, 73, 29, 159, 161, 162, 163, 164, 165, 169, 79, 59, 60, 61, 62, 0,
    123, 76, 62, 63, 198, 11, 12, 168, 58, 57, 58, 46, 153, 152, 255, 255,
    255, 255, 255, 255, 255, 255, 187,    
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
    if ((i!=32) && (i!=59) && (i!=52) && (i!=81))
    {
      TEST_ASSERT_NOT_EQUAL_MESSAGE(0, actual[i], msg);
    };
  }
  // Fix free RAM
  actual[23] = 0;
  
  const int16_t expected[_countof(actual)] = {
    94, 16, 52, 151, 2569, 11821, 9765, 71, 60, 32, 69, 72, 70,
    1027, 17475, 16961, 30, 31, 78, 4625, 61, 14, 24671, 0, 26213,
    27241, 67, 6681, 82, 75, 77, 107, 1, 33, 13, 28269, 28783,
    29297, 29811, 30325, 30839, 31353, 31867, 32381, -32641,
    -32127, -31613, -31099, -30585, -30071, -29557, 15, 0,
    -1, -1, -1, -1, 70, 146, 0, -27501, -26987, 14391, 79, 5653,
    13877, 55, 56, -28529, 73, 29, 159, -23903, 163, 164, 165, 169,
    79, 15419, 61, 62, 0, 83, 76, 62, 63, 198, 3083, 168, 58, 14905,
    46, 153, 152, -1, -1, -1, -1, 187, 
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
    if ((i!=74) && (i!=110))
    {
      TEST_ASSERT_NOT_EQUAL_MESSAGE(0, actual[i], msg);
    };
  }
  
  const uint8_t expected[_countof(actual)] = {
    94, 16, 52, 144, 9, 10, 85, 77, 71, 60, 32, 69,
    72, 70, 3, 4, 67, 65, 29, 78, 255, 255, 206, 61,
    14, 95, 96, 255, 255, 50, 16, 67, 25, 26, 82, 75,
    77, 107, 1, 33, 13, 109, 110, 111, 112, 113, 114,
    115, 116, 117, 118, 119, 120, 121, 122, 123, 124,
    125, 126, 127, 128, 129, 130, 131, 132, 133, 134,
    135, 136, 137, 138, 139, 140, 15, 0, 74, 255, 255,
    255, 255, 255, 255, 70, 146, 147, 148, 149, 150, 157,
    158, 107, 79, 53, 53, 55, 56, 143, 144, 73, 159, 161,
    162, 163, 164, 165, 169, 79, 59, 61, 62, 0, 123, 76,
    30, 31, 62, 63, 145, 198, 11, 12, 168, 58,    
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
    RUN_TEST(test_is2ByteEntry_known_2byte_keys);
    RUN_TEST(test_is2ByteEntry_exhaustive_complement);
    RUN_TEST(test_is2ByteEntry_edges);

    RUN_TEST(test_getTSLogEntry_sweep_all_indices);
    RUN_TEST(test_getTSLogEntry_secl_byte0);
    RUN_TEST(test_getTSLogEntry_rpm_split_into_low_and_high);
    RUN_TEST(test_getTSLogEntry_engine_status_byte2_running);

    RUN_TEST(test_getReadableLogEntry_sweep_all_indices);
    RUN_TEST(test_getReadableLogEntry_rpm_returns_full_value);

#if defined(FPU_MAX_SIZE) && FPU_MAX_SIZE >= 32
    RUN_TEST(test_getReadableFloatLogEntry_sweep);
    RUN_TEST(test_getReadableFloatLogEntry_battery_voltage);
    RUN_TEST(test_getReadableFloatLogEntry_falls_back_to_int);
#endif

    RUN_TEST(test_getLegacySecondarySerialLogEntry_sweep);
    RUN_TEST(test_getLegacySecondarySerialLogEntry_secl_byte0);
  }
}
