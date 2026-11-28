#include "../test_harness_device.h"
#include "../test_harness_native.h"

void runAllTests(void)
{
  extern void testLegacyComms(void);

  testLegacyComms();
}

TEST_HARNESS(runAllTests)
