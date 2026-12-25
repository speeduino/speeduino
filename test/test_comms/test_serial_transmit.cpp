#include "../test_utils.h"
#include "comms.h"
#include "comms_legacy.h"
#include "test_stream.h"
#include "globals.h"

static void testInactive_doesnothing(void)
{
  StreamFake<5, 5> serial;

  serialStatusFlag = SERIAL_INACTIVE;
  serialTransmit(serial);

  TEST_ASSERT_EQUAL(0, serial.writeIndex);
  TEST_ASSERT_EQUAL(0, serial.readIndex);
}


static void testLegacyInProgress(void)
{
  StreamFake<5, 5> serial;

  serialStatusFlag = SERIAL_TRANSMIT_INPROGRESS_LEGACY;
  serialTransmit(serial);

  TEST_ASSERT_EQUAL(0, serial.writeIndex);
  TEST_ASSERT_EQUAL(serial.readBuffer.size(), serial.readIndex);
}

static void testToothInProgress(void)
{
  StreamFake<5, 5> serial;
  currentStatus.toothLog.startLogging(decoders::tooth_logger::LogType::Tooth);

  serialStatusFlag = SERIAL_TRANSMIT_TOOTH_INPROGRESS;
  serialTransmit(serial);

  TEST_ASSERT_EQUAL(3, serial.writeIndex);
  TEST_ASSERT_EQUAL(0, serial.readIndex);
}

static void testToothInProgressLegacy(void)
{
  StreamFake<3, decoders::tooth_logger::tooth_log_t::TOOTH_HISTORY_BYTES> serial;
  currentStatus.toothLog.startLogging(decoders::tooth_logger::LogType::Tooth);
 
  serialStatusFlag = SERIAL_TRANSMIT_TOOTH_INPROGRESS_LEGACY;
  serialTransmit(serial);

  TEST_ASSERT_EQUAL(8, serial.writeIndex);
  TEST_ASSERT_EQUAL(0, serial.readIndex);
}

static void testCompositeInProgress(void)
{
  StreamFake<3, 11> serial;
  currentStatus.toothLog.startLogging(decoders::tooth_logger::LogType::Composite);

  serialStatusFlag = SERIAL_TRANSMIT_TOOTH_INPROGRESS;
  serialTransmit(serial);

  TEST_ASSERT_EQUAL(8, serial.writeIndex);
  TEST_ASSERT_EQUAL(0, serial.readIndex);
}

static void testTransmitInProgress(void)
{
  extern uint16_t serialBytesRxTx;
  StreamFake<3, 11> serial;

  serialBytesRxTx = 0;
  serialStatusFlag = SERIAL_TRANSMIT_INPROGRESS;

  serialTransmit(serial);

  TEST_ASSERT_EQUAL(serial.writeBuffer.size(), serial.writeIndex);
  TEST_ASSERT_EQUAL(0, serial.readIndex);
  TEST_ASSERT_EQUAL(SERIAL_TRANSMIT_INPROGRESS, serialStatusFlag);
  TEST_ASSERT_NOT_EQUAL(0, serialBytesRxTx);

  while(SERIAL_TRANSMIT_INPROGRESS==serialStatusFlag)
  {
    serial.writeIndex = 0;
    serialTransmit(serial);
    TEST_ASSERT_NOT_EQUAL(0, serial.writeIndex);
  }
}

void testSerialTransmit(void)
{
  SET_UNITY_FILENAME()
  {
    RUN_TEST_P(testInactive_doesnothing);
    RUN_TEST_P(testLegacyInProgress);
    RUN_TEST_P(testToothInProgress);
    RUN_TEST_P(testToothInProgressLegacy);
    RUN_TEST_P(testCompositeInProgress);
    RUN_TEST_P(testTransmitInProgress);
  }
}
