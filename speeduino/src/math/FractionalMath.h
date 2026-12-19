#pragma once

#include <stdint.h>
#include <type_traits>
#include <avr-fast-shift.h>

/** 
 * @brief Fractional math based on shifts 
 * 
 * Using multiply + a compile time shift is much quicker than using runtime division. 
 * However, this restricts the denominator to a power of 2.
 */
template <uint8_t denominator>
class FastFraction
{
public:
  static_assert(denominator > 0 && (denominator & (denominator - 1)) == 0, "Denominator must be an exact power of 2");

  static constexpr uint8_t log2_exact(uint8_t n) noexcept {
    uint8_t exp = 0;
    while (n > 1) {
        n >>= 1;
        ++exp;
    }
    return exp;
  }

  static constexpr uint8_t denominator_ = denominator;
  static constexpr uint8_t shift_ = log2_exact(denominator);

  explicit constexpr FastFraction(uint8_t numerator)
  : numerator_(numerator)
  {
  }

  /** 
   * @brief Integer multiplication by a fraction
   *
   * @note This uses integer math, so bigger fraction are more accurate.
   * E.g. (n * 5/8) is more accurate than (n + (n * 1/8))
   */  
  /// @{
  friend uint32_t operator*(uint32_t lhs, const FastFraction &fraction)
  {
    return rshift<shift_>(lhs*fraction.numerator_);
  }
  
  // Only compiled if unsigned long is a distinct type from uint32_t
  template <typename T = unsigned long>
  friend std::enable_if_t<!std::is_same<T, uint32_t>::value, unsigned long>
  operator*(unsigned long lhs, const FastFraction &fraction)
  {
    return static_cast<uint32_t>(lhs) * fraction;
  }

  friend uint32_t operator*(const FastFraction &fraction, uint32_t rhs)
  {
    return rhs * fraction;
  }
  friend uint16_t operator*(uint16_t lhs, const FastFraction &fraction)
  {
    return rshift<shift_>((uint16_t)(lhs*fraction.numerator_));
  }
  friend uint16_t operator*(const FastFraction &fraction, uint16_t lhs)
  {
    return lhs*fraction;
  }
  friend uint8_t operator*(uint8_t lhs, const FastFraction &fraction)
  {
    return rshift<shift_>((uint16_t)(lhs*fraction.numerator_));
  }
  friend uint8_t operator*(const FastFraction &fraction, uint8_t lhs)
  {
    return lhs*fraction;
  }
  /// @}

  /** @brief Multiply 2 fractions together, producing another fraction */
  template <uint8_t D2>
  friend constexpr auto operator*(const FastFraction &f1, const FastFraction<D2> &f2)
  {
    constexpr uint16_t newDenominator = static_cast<uint16_t>(denominator) * D2;
    static_assert(newDenominator > 0 && newDenominator <= UINT8_MAX, "Limited to uint8_t");
    const uint16_t newNumerator = static_cast<uint16_t>(f1.numerator_) * f2.numerator_;
    return FastFraction<static_cast<uint8_t>(newDenominator)>(static_cast<uint8_t>(newNumerator));
  }

  uint8_t numerator_;
};

/** @brief Predefined fractions */  
/// @{
constexpr FastFraction<2> ONE_HALF(1);
constexpr auto ONE_QUARTER = ONE_HALF*ONE_HALF;
constexpr auto ONE_EIGHTH = ONE_QUARTER*ONE_HALF;
constexpr auto ONE_SIXTEENTH = ONE_EIGHTH*ONE_HALF;
constexpr auto THREE_SIXTEENTHS = ONE_SIXTEENTH*FastFraction<1>(3);
constexpr auto FIVE_SIXTEENTHS = ONE_SIXTEENTH*FastFraction<1>(5);
constexpr auto THREE_EIGHTHS = ONE_EIGHTH*FastFraction<1>(3);
constexpr auto THREE_QUARTERS = ONE_QUARTER*FastFraction<1>(3);
constexpr auto FIVE_EIGHTHS = ONE_EIGHTH*FastFraction<1>(5);
constexpr auto NINE_EIGHTHS = ONE_EIGHTH*FastFraction<1>(9);
constexpr auto ELEVEN_EIGHTHS = ONE_EIGHTH*FastFraction<1>(11);
constexpr auto NINE_SIXTEENTHS = ONE_SIXTEENTH*FastFraction<1>(9);
constexpr auto FIVE_QUARTERS = ONE_QUARTER*FastFraction<1>(5);
constexpr auto ONE_AND_HALF = ONE_HALF*FastFraction<1>(3);
constexpr auto SEVEN_QUARTERS = ONE_QUARTER*FastFraction<1>(7);
/// @}
