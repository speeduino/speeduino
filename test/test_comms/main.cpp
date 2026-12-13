#include "../test_harness_device.h"
#include "../test_harness_native.h"

void runAllTests(void)
{
  extern void testComms(void);
  extern void testSecondaryCan(void);
  extern void testSerialReceive(void);
  extern void testSerialTransmit(void);
  extern void testTSOutputChannels(void);

  testComms();
  testSecondaryCan();
  testSerialReceive();
  testSerialTransmit();
  testTSOutputChannels();
}

TEST_HARNESS(runAllTests)
