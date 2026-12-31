#include "../test_utils.h"
#include "src/hal/board_definition.h"
#include "SD_logger.h"
#include "rtc_common.h"
#include "globals.h"

extern void checkForSDStart(uint32_t curMillis);
extern void checkForSDStop(uint32_t curMillis);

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

static void writeLogEntries(uint8_t count)
{
#ifdef SD_LOGGING
  beginSDLogging();
  for (uint8_t logEntries=0; logEntries<count; ++logEntries) {
    writeSDLogEntry();
    TEST_ASSERT_EQUAL(SD_STATUS_ACTIVE, SD_status);  
  }
  endSDLogging();
#endif
}

static void test_writeSDLogEntry(void)
{
#ifdef SD_LOGGING
  initSD();
  writeLogEntries(21);
  TEST_ASSERT_EQUAL(SD_STATUS_READY, SD_status);  
  writeSDLogEntry();
  TEST_ASSERT_EQUAL(SD_STATUS_READY, SD_status);  
#else
  TEST_IGNORE_MESSAGE("SD card logging is disabled");
#endif
}

static uint16_t getLogFileDetails(uint8_t (&details)[32])
{
  uint16_t logFileNumber = 1;
#ifdef SD_LOGGING
  while (!getSDLogFileDetails(details, logFileNumber) && (logFileNumber<100)) {
    ++logFileNumber;
  }
#endif

  return logFileNumber;
}

static void test_getLogFileDetails(void)
{
#ifdef SD_LOGGING
  initSD();

  writeLogEntries(33);

  uint8_t buffer[32];
  uint16_t logFileNumber = getLogFileDetails(buffer);
  TEST_ASSERT_LESS_THAN(100, logFileNumber);
  TEST_ASSERT_EQUAL_STRING_LEN("SPD_", buffer, 4);
  TEST_ASSERT_TRUE(isdigit(buffer[4]));
  TEST_ASSERT_TRUE(isdigit(buffer[5]));
  TEST_ASSERT_TRUE(isdigit(buffer[6]));
  TEST_ASSERT_TRUE(isdigit(buffer[7]));
  TEST_ASSERT_EQUAL_STRING_LEN("csv", buffer+8, 3);
  TEST_ASSERT_NOT_EQUAL(0, buffer[19]);
#else
  TEST_IGNORE_MESSAGE("SD card logging is disabled");
#endif
}

static void resetSDLogTriggers(void)
{
#ifdef SD_LOGGING
  configPage13 = {};
  configPage13.onboard_log_file_style = 1U;
  currentStatus.RPMdiv100 = 0U;
  currentStatus.engineProtect.reset();
  manualLogActive = false;
  SD_status = SD_STATUS_READY;
#endif
}

static void test_checkForSDStartDisabled(void)
{
#ifdef SD_LOGGING
  resetSDLogTriggers();
  configPage13.onboard_log_file_style = 0U;

  checkForSDStart(1000);

  TEST_ASSERT_EQUAL(SD_STATUS_READY, SD_status);
#else
  TEST_IGNORE_MESSAGE("SD card logging is disabled");
#endif
}

static void test_checkForSDStartBoot(void)
{
#ifdef SD_LOGGING
  resetSDLogTriggers();
  configPage13.onboard_log_trigger_boot = 1U;
  configPage13.onboard_log_tr1_duration = UINT16_MAX;

  checkForSDStart(1000);

  TEST_ASSERT_EQUAL(SD_STATUS_ACTIVE, SD_status);
#else
  TEST_IGNORE_MESSAGE("SD card logging is disabled");
#endif
}

static void test_checkForSDStartRPM(void)
{
#ifdef SD_LOGGING
  resetSDLogTriggers();
  configPage13.onboard_log_trigger_RPM = 1U;
  configPage13.onboard_log_tr2_thr_on = 20U;
  configPage13.onboard_log_tr2_thr_off = 40U;
  currentStatus.RPMdiv100 = 30U;

  checkForSDStart(1000);

  TEST_ASSERT_EQUAL(SD_STATUS_ACTIVE, SD_status);
#else
  TEST_IGNORE_MESSAGE("SD card logging is disabled");
#endif
}

static void test_checkForSDStartProtection(void)
{
#ifdef SD_LOGGING
  resetSDLogTriggers();
  configPage13.onboard_log_trigger_prot = 1U;
  currentStatus.engineProtect.rpm = true;

  checkForSDStart(1000);

  TEST_ASSERT_EQUAL(SD_STATUS_ACTIVE, SD_status);
#else
  TEST_IGNORE_MESSAGE("SD card logging is disabled");
#endif
}

static void test_checkForSDStopNoConditions(void)
{
#ifdef SD_LOGGING
  resetSDLogTriggers();
  initSD();
  beginSDLogging();

  checkForSDStop(1000);

  TEST_ASSERT_EQUAL(SD_STATUS_READY, SD_status);
#else
  TEST_IGNORE_MESSAGE("SD card logging is disabled");
#endif
}

static void test_checkForSDStopBootWithinDuration(void)
{
#ifdef SD_LOGGING
  resetSDLogTriggers();
  configPage13.onboard_log_trigger_boot = 1U;
  configPage13.onboard_log_tr1_duration = 10U;
  initSD();
  beginSDLogging();

  checkForSDStop(5000);

  TEST_ASSERT_EQUAL(SD_STATUS_ACTIVE, SD_status);
  endSDLogging();
#else
  TEST_IGNORE_MESSAGE("SD card logging is disabled");
#endif
}

static void test_checkForSDStopBootDurationExpired(void)
{
#ifdef SD_LOGGING
  resetSDLogTriggers();
  configPage13.onboard_log_trigger_boot = 1U;
  configPage13.onboard_log_tr1_duration = 10U;
  initSD();
  beginSDLogging();

  checkForSDStop(11000);

  TEST_ASSERT_EQUAL(SD_STATUS_READY, SD_status);
#else
  TEST_IGNORE_MESSAGE("SD card logging is disabled");
#endif
}

static void test_checkForSDStopRPMCondition(void)
{
#ifdef SD_LOGGING
  resetSDLogTriggers();
  configPage13.onboard_log_trigger_RPM = 1U;
  configPage13.onboard_log_tr2_thr_on = 20U;
  configPage13.onboard_log_tr2_thr_off = 40U;
  currentStatus.RPMdiv100 = 30U;
  initSD();
  beginSDLogging();

  checkForSDStop(1000);

  TEST_ASSERT_EQUAL(SD_STATUS_ACTIVE, SD_status);
  endSDLogging();
#else
  TEST_IGNORE_MESSAGE("SD card logging is disabled");
#endif
}

static void test_checkForSDStopProtectionCondition(void)
{
#ifdef SD_LOGGING
  resetSDLogTriggers();
  configPage13.onboard_log_trigger_prot = 1U;
  currentStatus.engineProtect.rpm = true;
  initSD();
  beginSDLogging();

  checkForSDStop(1000);

  TEST_ASSERT_EQUAL(SD_STATUS_ACTIVE, SD_status);
  endSDLogging();
#else
  TEST_IGNORE_MESSAGE("SD card logging is disabled");
#endif
}

static void test_checkForSDStopManualLogging(void)
{
#ifdef SD_LOGGING
  resetSDLogTriggers();
  manualLogActive = true;
  initSD();
  beginSDLogging();

  checkForSDStop(1000);

  TEST_ASSERT_EQUAL(SD_STATUS_ACTIVE, SD_status);
  endSDLogging();
#else
  TEST_IGNORE_MESSAGE("SD card logging is disabled");
#endif
}

static void test_checkForSDStopDisabled(void)
{
#ifdef SD_LOGGING
  resetSDLogTriggers();
  initSD();
  beginSDLogging();
  configPage13.onboard_log_file_style = 0U;

  checkForSDStop(1000);

  TEST_ASSERT_EQUAL(SD_STATUS_READY, SD_status);
#else
  TEST_IGNORE_MESSAGE("SD card logging is disabled");
#endif
}

static void test_deleteLogFile(void)
{
#ifdef SD_LOGGING
  initSD();

  writeLogEntries(33);

  uint8_t buffer[32];
  uint16_t logFileNumber = getLogFileDetails(buffer);

  char szNum[5];
  snprintf(szNum, _countof(szNum), "%04" PRIu16, logFileNumber);
  deleteLogFile(szNum[0], szNum[1], szNum[2], szNum[3]);
  uint16_t logFileNumber2 = getLogFileDetails(buffer);
  TEST_ASSERT_NOT_EQUAL(logFileNumber, logFileNumber2);
#else
  TEST_IGNORE_MESSAGE("SD card logging is disabled");
#endif
}

static void test_syncSDLog_success(void)
{
#ifdef SD_LOGGING
  initSD();
  beginSDLogging();
  TEST_ASSERT_TRUE(syncSDLog());  
#else
  TEST_IGNORE_MESSAGE("SD card logging is disabled");
#endif
}

static void test_syncSDLog_fail(void)
{
#ifdef SD_LOGGING
  initSD();
  TEST_ASSERT_FALSE(syncSDLog());  
#else
  TEST_IGNORE_MESSAGE("SD card logging is disabled");
#endif
}

void testSdLogger(void) 
{
  SET_UNITY_FILENAME() {
    RUN_TEST_P(test_initSuccess);
    RUN_TEST_P(test_beginSdLogging);
    RUN_TEST_P(test_writeSDLogEntry);
    RUN_TEST_P(test_getLogFileDetails);
    RUN_TEST_P(test_checkForSDStartDisabled);
    RUN_TEST_P(test_checkForSDStartBoot);
    RUN_TEST_P(test_checkForSDStartRPM);
    RUN_TEST_P(test_checkForSDStartProtection);
    RUN_TEST_P(test_checkForSDStopNoConditions);
    RUN_TEST_P(test_checkForSDStopBootWithinDuration);
    RUN_TEST_P(test_checkForSDStopBootDurationExpired);
    RUN_TEST_P(test_checkForSDStopRPMCondition);
    RUN_TEST_P(test_checkForSDStopProtectionCondition);
    RUN_TEST_P(test_checkForSDStopManualLogging);
    RUN_TEST_P(test_checkForSDStopDisabled);
    RUN_TEST_P(test_deleteLogFile);
    RUN_TEST_P(test_syncSDLog_success);
    RUN_TEST_P(test_syncSDLog_fail);
  }
}