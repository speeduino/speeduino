#include "../test_harness_device.h"
#include "../test_harness_native.h"

void runAllTests(void)
{
  extern void testinitSd(void);

  testinitSd();
}

TEST_HARNESS(runAllTests)
