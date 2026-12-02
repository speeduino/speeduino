#include "../test_harness_device.h"
#include "../test_harness_native.h"

void runAllTests(void)
{
  extern void testLegacyComms(void);
  extern void testComms(void);

  testLegacyComms();
  testComms();
}

TEST_HARNESS(runAllTests)
