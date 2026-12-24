#include "../test_harness_device.h"
#include "../test_harness_native.h"

void runAllTests(void)
{
  extern void testComms(void);
  extern void testSecondaryCan(void);
  extern void testSerialReceive(void);

  testComms();
  testSecondaryCan();
  testSerialReceive();
}

TEST_HARNESS(runAllTests)
