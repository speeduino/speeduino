/**
 * @file 
 * @brief Tooth logging support
 */
#pragma once

#include <stdint.h>
#include "preprocessor.h"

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
    uint8_t toothHistoryIndex = 0; ///< Current index to @ref toothHistory array
    bool toothLogEnabled;
    uint8_t compositeTriggerUsed; // 0 means composite logger disabled, 2 means use secondary input (1st cam), 3 means use tertiary input (2nd cam), 4 means log both cams together

    // For use with comms
    static constexpr uint16_t TOOTH_LOG_ITEM_BYTES = sizeof(toothHistory[0]);
    static constexpr uint16_t TOOTH_HISTORY_BYTES = TOOTH_LOG_SIZE * TOOTH_LOG_ITEM_BYTES;
    static constexpr uint16_t COMPOSITE_LOG_ITEM_BYTES = TOOTH_LOG_ITEM_BYTES + sizeof(compositeLogHistory[0]);
    static constexpr uint16_t COMPOSITE_HISTORY_BYTES = TOOTH_LOG_SIZE * COMPOSITE_LOG_ITEM_BYTES;

    inline bool isFull(void) const
    {
      return toothHistoryIndex >= _countof(toothHistory);
    }

    inline void clear(void)
    {
      toothHistoryIndex = 0;
    }

    void pad(uint32_t tooth, uint8_t composite);
    
    // Some code relies on tooth log containing less than UINT8_MAX items.
    static_assert(_countof(toothHistory)<UINT8_MAX, "Check all uses of toothHistory/toothHistoryIndex etc.");
  };

}
}
