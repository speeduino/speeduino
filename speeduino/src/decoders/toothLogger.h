/**
 * @file 
 * @brief Tooth logging support
 */
#pragma once

#include <stdint.h>
#include "preprocessor.h"

namespace decoders {

namespace tooth_logger {

  struct log_entry_t
  {
    uint32_t toothTime = 0; ///> For the tooth logger, this is the last gap. For the composite log, it's the time when logged.
    uint8_t flags = 0;  ///> Composite log bit flags.
  } __attribute__((packed));

  struct tooth_log_t
  {
    // Save some RAM while unit testing
#ifndef UNIT_TEST
    // This **must** match the INI file
    static constexpr uint8_t TOOTH_LOG_SIZE = 127U;
#else
    static constexpr uint8_t TOOTH_LOG_SIZE = 2U;
#endif

    log_entry_t log[TOOTH_LOG_SIZE]={};
    uint8_t toothHistoryIndex = 0; ///< Current index to @ref log array
    bool toothLogEnabled;
    uint8_t compositeTriggerUsed; // 0 means composite logger disabled, 2 means use secondary input (1st cam), 3 means use tertiary input (2nd cam), 4 means log both cams together

    // For use with comms
    static constexpr uint16_t TOOTH_LOG_ITEM_BYTES = sizeof(log[0].toothTime);
    static constexpr uint16_t TOOTH_HISTORY_BYTES = TOOTH_LOG_SIZE * TOOTH_LOG_ITEM_BYTES;
    static constexpr uint16_t COMPOSITE_LOG_ITEM_BYTES = sizeof(log[0]);
    static constexpr uint16_t COMPOSITE_HISTORY_BYTES = TOOTH_LOG_SIZE * COMPOSITE_LOG_ITEM_BYTES;

    inline bool isFull(void) const
    {
      return toothHistoryIndex >= _countof(log);
    }

    inline void clear(void)
    {
      toothHistoryIndex = 0;
    }

    void pad(uint32_t tooth, uint8_t composite);
  };

}
}
