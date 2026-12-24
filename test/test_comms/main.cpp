#include "../test_harness_device.h"
#include "../test_harness_native.h"

void runAllTests(void)
{
  extern void testComms(void);
  extern void testSecondaryCan(void);
  extern void testSerialReceive(void);
  extern void testSerialTransmit(void);

  testComms();
  testSecondaryCan();
  testSerialReceive();
  testSerialTransmit();
}

TEST_HARNESS(runAllTests)
