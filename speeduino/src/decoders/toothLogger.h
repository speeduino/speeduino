/**
 * @file 
 * @brief Tooth logging support
 */
#pragma once

#include <stdint.h>
#include "src/utils/static_vector.h"


// Forward declarations
struct decoder_t;

namespace decoders {

  namespace shared {
    // Forward declarations
    struct state_t;
  }

namespace tooth_logger {

  /** @brief Type of log being recorded */
  enum class LogType : uint8_t
  {
    None,   ///< Logging is not active
    Tooth,  ///< Log the time between teeth
    Composite,  ///<
    Composite2ndCam,
    CompositeBothCams,
  };

  /** @brief The tooth that triggered the new entry */
  enum class LogTooth : uint8_t
  {
    Primary,    ///< Primary tooth, usually the crank
    Secondary,  ///< Secondary tooth, usually the cam
    Tertiary,   ///< Tertiary tooth, 2nd cam or VVT
  };

  /** @brief A log entry */
  struct log_entry_t
  {
    uint32_t toothTime = 0; ///> For the tooth logger, this is the last gap. For the composite log, it's the time when logged.
    uint8_t flags = 0;  ///> Composite log bit flags.
  } __attribute__((packed));

  /** @brief The tooth log */
  struct tooth_log_t
  {
    // Save some RAM while unit testing
#ifndef UNIT_TEST
    // This **must** match the INI file
    static constexpr uint8_t TOOTH_LOG_SIZE = 127U;
#else
    static constexpr uint8_t TOOTH_LOG_SIZE = 2U;
#endif

    StaticVector<log_entry_t, TOOTH_LOG_SIZE> log;
    LogType _logType = LogType::None;

    /**
     * @brief Add a log entry
     * 
     * @param curTime Time to log in the entry
     * @param whichTooth The tooth that triggered the new entry
     * @param decoder The decoder
     * @param decoderState The decoder state fields
     */
    void addLogEntry(uint32_t curTime, LogTooth whichTooth, const decoder_t &decoder, const decoders::shared::state_t &decoderState);

    // For use with comms
    static constexpr uint16_t TOOTH_LOG_ITEM_BYTES = sizeof(log[0].toothTime);
    static constexpr uint16_t TOOTH_HISTORY_BYTES = TOOTH_LOG_SIZE * TOOTH_LOG_ITEM_BYTES;
    static constexpr uint16_t COMPOSITE_LOG_ITEM_BYTES = sizeof(log[0]);
    static constexpr uint16_t COMPOSITE_HISTORY_BYTES = TOOTH_LOG_SIZE * COMPOSITE_LOG_ITEM_BYTES;

    void startLogging(LogType logType)
    {
      _logType = logType;
      log.clear();
    }

    void stopLogging(void)
    {
      _logType = LogType::None;
    }

    bool isLoggingActive(void) const
    {
      return _logType != LogType::None;
    }

    bool isToothActive(void) const
    {
      return isLoggingActive() && _logType==LogType::Tooth;
    }

    bool isCompositeActive(void) const
    {
      return isLoggingActive() && !isToothActive();
    }

    /** @brief Is the log full? */
    inline bool isFull(void) const
    {
      return log.full();
    }

    /** @brief Set the log to zero length */
    inline void clear(void)
    {
      log.clear();
    }

    /** @brief Pad the log to @ref TOOTH_LOG_SIZE entries */
    void pad(uint32_t tooth, uint8_t composite);
  };

}
}