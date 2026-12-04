#include "../test_harness_device.h"
#include "../test_harness_native.h"

void runAllTests(void)
{
  extern void testLegacyComms(void);
  extern void testComms(void);
  extern void testSerialReceive(void);

  testLegacyComms();
  testComms();
  testSerialReceive();
}

TEST_HARNESS(runAllTests)
