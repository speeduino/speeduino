#include "../test_utils.h"
#include "src/hal/board_definition.h"
#include "SD_logger.h"
#include "rtc_common.h"
#include "globals.h"

static void test_initSuccess(void)
{
#ifdef SD_LOGGING
  initSD();
  TEST_ASSERT_EQUAL(SD_STATUS_READY, SD_status);  
#else
  TEST_IGNORE_MESSAGE("SD card logging is disabled");
#endif
}

static void test_beginSdLogging(void)
{
#ifdef SD_LOGGING
  initSD();
  beginSDLogging();
  TEST_ASSERT_EQUAL(SD_STATUS_ACTIVE, SD_status);  
#else
  TEST_IGNORE_MESSAGE("SD card logging is disabled");
#endif
}

static void test_writeSDLogEntry(void)
{
#ifdef SD_LOGGING
  initSD();
  beginSDLogging();

  for (uint8_t logEntries=0; logEntries<99; ++logEntries) {
    writeSDLogEntry();
    TEST_ASSERT_EQUAL(SD_STATUS_ACTIVE, SD_status);  
  }
  endSDLogging();
#else
  TEST_IGNORE_MESSAGE("SD card logging is disabled");
#endif
}

static void test_getLogFileDetails(void)
{
#ifdef SD_LOGGING
  initSD();

  beginSDLogging();
  for (uint8_t logEntries=0; logEntries<99; ++logEntries) {
    writeSDLogEntry();
    TEST_ASSERT_EQUAL(SD_STATUS_ACTIVE, SD_status);  
  }
  endSDLogging();

  uint16_t logFileNumber = 1;
  uint8_t buffer[32];
  while (!getSDLogFileDetails(buffer, logFileNumber) && (logFileNumber<100)) {
    ++logFileNumber;
  }
  TEST_ASSERT_LESS_THAN(10, logFileNumber);
  TEST_ASSERT_EQUAL_STRING_LEN("SPD_", buffer, 4);
  TEST_ASSERT_NOT_EQUAL(0, buffer[19]);
#else
  TEST_IGNORE_MESSAGE("SD card logging is disabled");
#endif
}

void testinitSd(void) 
{
  SET_UNITY_FILENAME() {
    RUN_TEST_P(test_initSuccess);
    RUN_TEST_P(test_beginSdLogging);
    RUN_TEST_P(test_writeSDLogEntry);
    RUN_TEST_P(test_getLogFileDetails);
  }
}