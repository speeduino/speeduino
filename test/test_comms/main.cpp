#include "../test_harness_device.h"
#include "../test_harness_native.h"

void runAllTests(void)
{
  extern void testLegacyComms(void);
  extern void testComms(void);
  extern void testSecondaryCan(void);

  testLegacyComms();
  testComms();
  testSecondaryCan();
}

TEST_HARNESS(runAllTests)
