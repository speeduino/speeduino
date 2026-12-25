#include "../test_utils.h"
#include "../optispark8_test_utils.h"
#include "logger.h"
#include "decoder_init.h"
#include "decoders.h"
#include "globals.h"
#include "src/decoders/shared/decoder_state.h"

extern decoders::shared::state_t _decoderState;

static uint8_t decoderToTest;
static void test_start_stop(void)
{
    configPage4.triggerTeeth = 6; // Prevent division by zero
    configPage2.nCylinders = 4; // Needed to prevent division by zero.
    currentStatus.initialisationComplete = true;
#if defined(STM32F407xx)
    pinNumbers.pinTrigger = PD3; //The CAS pin
    pinNumbers.pinTrigger2 = PD4; //The Cam Sensor pin
    pinNumbers.pinTrigger2 = PD5; //The Cam Sensor pin
#else
    pinNumbers.pinTrigger = 18;
    pinNumbers.pinTrigger2 = 19;
    pinNumbers.pinTrigger3 = 20;
#endif
    currentStatus.decoder = buildDecoder(decoderToTest);
    currentStatus.decoder.primary.edge = CHANGE;
    currentStatus.decoder.secondary.edge = CHANGE;
    
    // Run the decoder to populate state
    for (size_t i = 0; i < 5; i++)
    {
      currentStatus.decoder.primary.callback();
      currentStatus.decoder.secondary.callback();
      currentStatus.decoder.tertiary.callback();
    }

    startToothLogger();
    TEST_ASSERT_EQUAL(decoders::tooth_logger::LogType::Tooth, currentStatus.toothLog.logType);
    TEST_ASSERT_FALSE(currentStatus.toothLog.isFull());
    TEST_ASSERT_EQUAL(0, currentStatus.toothLog.log.size());

    if (decoderToTest == DECODER_OPTISPARK_8)
    {
        // Prime the first edge; only the second has an interval for the tooth log.
        primeOptispark8BeforeNextEdge(micros());
    }
    loggerPrimaryISR();
    if (decoderToTest!=DECODER_VMAX)
    {
      TEST_ASSERT_EQUAL(1, currentStatus.toothLog.log.size());
    }

    stopToothLogger();
    TEST_ASSERT_EQUAL(decoders::tooth_logger::LogType::None, currentStatus.toothLog.logType);

    startCompositeLogger();
    TEST_ASSERT_EQUAL(decoders::tooth_logger::LogType::Composite, currentStatus.toothLog.logType);
    TEST_ASSERT_FALSE(currentStatus.toothLog.isFull());
    TEST_ASSERT_EQUAL(0, currentStatus.toothLog.log.size());

    loggerPrimaryISR();
    TEST_ASSERT_EQUAL(1, currentStatus.toothLog.log.size());
    
    stopCompositeLogger();
    TEST_ASSERT_EQUAL(decoders::tooth_logger::LogType::None, currentStatus.toothLog.logType);
    
    startCompositeLoggerTertiary();
    TEST_ASSERT_EQUAL(decoders::tooth_logger::LogType::Composite2ndCam, currentStatus.toothLog.logType);
    TEST_ASSERT_FALSE(currentStatus.toothLog.isFull());
    TEST_ASSERT_EQUAL(0, currentStatus.toothLog.log.size());

    loggerPrimaryISR();
    TEST_ASSERT_EQUAL(1, currentStatus.toothLog.log.size());
    
    stopCompositeLoggerTertiary();
    TEST_ASSERT_EQUAL(decoders::tooth_logger::LogType::None, currentStatus.toothLog.logType);

    startCompositeLoggerCams();
    TEST_ASSERT_EQUAL(decoders::tooth_logger::LogType::CompositeBothCams, currentStatus.toothLog.logType);
    TEST_ASSERT_FALSE(currentStatus.toothLog.isFull());
    TEST_ASSERT_EQUAL(0, currentStatus.toothLog.log.size());

    loggerPrimaryISR();
    TEST_ASSERT_EQUAL(1, currentStatus.toothLog.log.size());
    
    stopCompositeLoggerCams();
    TEST_ASSERT_EQUAL(decoders::tooth_logger::LogType::None, currentStatus.toothLog.logType);
}

void testStartStop(void)
{
  SET_UNITY_FILENAME()
  {
    for (uint8_t decoder = 0; decoder < DECODER_MAX; ++decoder)
    {
        if (DECODER_AUDI135!=decoder
            && DECODER_HARLEY!=decoder
            && DECODER_NGC!=decoder // Only produces a valid trigger when primary is LOW
        ) {
          decoderToTest = decoder;
          char szName[128];

          snprintf(szName, sizeof(szName), "test_start_stop_%d", decoder);
          UnityDefaultTestRun(test_start_stop, szName, __LINE__);
        }
    }
  }
}