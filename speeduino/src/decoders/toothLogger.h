/**
 * @file 
 * @brief Tooth logging support
 */
#pragma once

#include <stdint.h>

namespace decoders {

namespace tooth_logger {

  struct tooth_log_t
  {
    // Save some RAM while unit testing
#ifndef UNIT_TEST
    // This **must** match the INI file
    static constexpr uint8_t TOOTH_LOG_SIZE = 127U;
#else
    static constexpr uint8_t TOOTH_LOG_SIZE = 2U;
#endif

    uint32_t toothHistory[TOOTH_LOG_SIZE]={}; ///< Tooth trigger history - delta time (in uS) from last tooth (Indexed by @ref currentStatus.toothLog.toothHistoryIndex)
    uint8_t compositeLogHistory[TOOTH_LOG_SIZE]={};
    uint8_t toothHistoryIndex = 0; ///< Current index to @ref currentStatus.toothLog.toothHistory array
    bool isToothLog1Full = false;

    // Some code relies on tooth log containing less than UINT8_MAX items.
    static_assert(TOOTH_LOG_SIZE<UINT8_MAX, "Check all uses of currentStatus.toothLog.toothHistory/toothHistoryIndex etc.");
  };

}
}
