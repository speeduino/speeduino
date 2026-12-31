#include "../test_harness_device.h"
#include "../test_harness_native.h"

void runAllTests(void)
{
  extern void testSdLogger(void);

  testSdLogger();
}

TEST_HARNESS(runAllTests)
