#include "../test_harness_device.h"
#include "../test_harness_native.h"

void runAllTests(void)
{
  extern void testLegacyComms(void);
  extern void testComms(void);
  extern void testSecondaryCan(void);
  extern void testTSOutputChannels(void);

  testLegacyComms();
  testComms();
  testSecondaryCan();
  testTSOutputChannels();
}

TEST_HARNESS(runAllTests)
