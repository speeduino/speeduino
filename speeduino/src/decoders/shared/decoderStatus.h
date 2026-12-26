#pragma once

#include <stdint.h>

/** \enum SyncStatus
 * @brief The decoder trigger status
 * */
enum class SyncStatus : uint8_t {
  /** No trigger pulses are being received. Either loss of sync or engine has stopped */
  None, 
  /** Primary & secondary triggers are configured, but we are only receiving pulses from the primary.
   *  *Not a valid state if no secondary trigger is configured* 
   */
  Partial,
  /** We are receiving pulses from both primary & secondary (where specified) triggers */
  Full,
}; 
