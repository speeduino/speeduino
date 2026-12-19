#include "../test_utils.h"
#include "src/math/FractionalMath.h"
#include "../timer.hpp"

template <uint8_t denominator, typename TRhs>
static void assert_fraction(const FastFraction<denominator> &fraction, TRhs toConvert)
{
  TEST_ASSERT_EQUAL((toConvert*fraction.numerator_)/denominator, fraction*toConvert);
}

template <uint8_t denominator>
static void test_fraction(const FastFraction<denominator> &fraction)
{
  TEST_ASSERT_EQUAL(fraction.numerator_, fraction*denominator);
  assert_fraction<denominator, uint32_t>(fraction, 1);
  assert_fraction<denominator, uint32_t>(fraction, UINT8_MAX);
  assert_fraction<denominator, uint32_t>(fraction, UINT16_MAX);

  assert_fraction<denominator, uint16_t>(fraction, 1);
  assert_fraction<denominator, uint16_t>(fraction, UINT8_MAX);
  assert_fraction<denominator, uint16_t>(fraction, UINT16_MAX/fraction.numerator_);

  assert_fraction<denominator, uint8_t>(fraction, 1);
  assert_fraction<denominator, uint8_t>(fraction, UINT8_MAX/fraction.numerator_);
}

static void test_fractions(void)
{
  test_fraction(ONE_HALF);

  test_fraction(ONE_QUARTER);

  test_fraction(ONE_EIGHTH);

  test_fraction(ONE_SIXTEENTH);  

  test_fraction(THREE_SIXTEENTHS);  

  test_fraction(FIVE_SIXTEENTHS);  
  
  test_fraction(THREE_EIGHTHS);
  
  test_fraction(NINE_SIXTEENTHS);
  
  test_fraction(FIVE_EIGHTHS);
  
  test_fraction(THREE_QUARTERS);
  
  test_fraction(NINE_EIGHTHS);
  
  test_fraction(ELEVEN_EIGHTHS);
  
  test_fraction(FIVE_QUARTERS);
  
  test_fraction(ONE_AND_HALF);
}

static void test_perf_div(void)
{
  constexpr uint16_t iters = 1;
  constexpr uint16_t start_index = 0;
  constexpr uint16_t end_index = 9999;
  constexpr uint16_t step = 7;

  static constexpr auto fraction = ONE_SIXTEENTH*FastFraction<1>(7);
  auto nativeTestDiv = [] (uint16_t index, uint32_t &checkSum) { checkSum += ((index*99UL)*fraction.numerator_)/fraction.denominator_; };
  auto optimizedTest = [] (uint16_t index, uint32_t &checkSum) { checkSum += (index*99UL)*fraction; };
  auto comparison = compare_executiontime<uint16_t, uint32_t>(iters, start_index, end_index, step, nativeTestDiv, optimizedTest);
  
  // The checksums will be different due to rounding. This is only
  // here to force the compiler to run the loops above
  TEST_ASSERT_EQUAL(comparison.timeA.result, comparison.timeB.result);

#if defined(__AVR__) // Speed up only noticeable on AVR
  TEST_ASSERT_LESS_THAN(comparison.timeA.durationMicros, comparison.timeB.durationMicros);
#endif
}

static void test_perf_shift(void)
{
  constexpr uint16_t iters = 1;
  constexpr uint16_t start_index = 0;
  constexpr uint16_t end_index = 9999;
  constexpr uint16_t step = 7;

  static constexpr auto fraction = ONE_SIXTEENTH*FastFraction<1>(7);
  auto nativeTestDiv = [] (uint16_t index, uint32_t &checkSum) { checkSum += ((index*99UL)*fraction.numerator_) >> fraction.shift_; };
  auto optimizedTest = [] (uint16_t index, uint32_t &checkSum) { checkSum += (index*99UL)*fraction; };
  auto comparison = compare_executiontime<uint16_t, uint32_t>(iters, start_index, end_index, step, nativeTestDiv, optimizedTest);
  
  // The checksums will be different due to rounding. This is only
  // here to force the compiler to run the loops above
  TEST_ASSERT_EQUAL(comparison.timeA.result, comparison.timeB.result);

#if defined(__AVR__) // Speed up only noticeable on AVR
  TEST_ASSERT_LESS_THAN(comparison.timeA.durationMicros, comparison.timeB.durationMicros);
#endif
}

void testFractions(void) {
  unity_filename_guard_t guard(__FILE__);

  RUN_TEST_P(test_fractions);
  RUN_TEST_P(test_perf_div);
  RUN_TEST_P(test_perf_shift);
}