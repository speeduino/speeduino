#include "toothLogger.h"
#include "shared/decoder_state.h"
#include "decoder_t.h"
#include "bit_manip.h"

namespace decoders {

namespace tooth_logger {

void tooth_log_t::pad(uint32_t tooth, uint8_t composite)
{
  log_entry_t padEntry = { tooth, composite };
  while (!log.full())
  {
    log.push_back(padEntry);
  }
}

constexpr uint8_t BIT_COMPOSITE_LOG_PRI = 0;
constexpr uint8_t BIT_COMPOSITE_LOG_SEC = 1;
constexpr uint8_t BIT_COMPOSITE_LOG_TER = 2;
constexpr uint8_t BIT_COMPOSITE_LOG_TRIG = 3;
constexpr uint8_t BIT_COMPOSITE_LOG_SYNC = 4;
constexpr uint8_t BIT_COMPOSITE_ENGINE_CYCLE = 5;

static auto generateLogFlags(decoders::tooth_logger::LogType logType, LogTooth whichTooth, const decoder_t &decoder, const decoders::shared::state_t &decoderState)
{
  byte flags = 0;

  switch (logType)
  {
    case decoders::tooth_logger::LogType::Composite:
      BIT_WRITE(flags, BIT_COMPOSITE_LOG_SYNC, decoder.getSyncStatus()==SyncStatus::Full);
      BIT_WRITE(flags, BIT_COMPOSITE_ENGINE_CYCLE, decoderState.revolutionOne);
      BIT_WRITE(flags, BIT_COMPOSITE_LOG_PRI, decoder.primary.isPinHigh());
      BIT_WRITE(flags, BIT_COMPOSITE_LOG_SEC, decoder.secondary.isPinHigh()); 
      BIT_WRITE(flags, BIT_COMPOSITE_LOG_TER, decoder.tertiary.isPinHigh());
      BIT_WRITE(flags, BIT_COMPOSITE_LOG_TRIG, whichTooth!=LogTooth::Primary);
      break;
  
    case decoders::tooth_logger::LogType::Composite2ndCam:
      BIT_WRITE(flags, BIT_COMPOSITE_LOG_SYNC, decoder.getSyncStatus()==SyncStatus::Full);
      BIT_WRITE(flags, BIT_COMPOSITE_ENGINE_CYCLE, decoderState.revolutionOne);
      BIT_WRITE(flags, BIT_COMPOSITE_LOG_PRI, decoder.primary.isPinHigh());
      BIT_WRITE(flags, BIT_COMPOSITE_LOG_SEC, decoder.tertiary.isPinHigh()); // only the BIT_COMPOSITE_LOG_SEC value is visualised hence the swapping of the data
      BIT_WRITE(flags, BIT_COMPOSITE_LOG_TER, decoder.secondary.isPinHigh());
      BIT_WRITE(flags, BIT_COMPOSITE_LOG_TRIG, whichTooth!=LogTooth::Primary);
      break;

    case decoders::tooth_logger::LogType::CompositeBothCams:
      BIT_WRITE(flags, BIT_COMPOSITE_LOG_SYNC, decoder.getSyncStatus()==SyncStatus::Full);
      BIT_WRITE(flags, BIT_COMPOSITE_ENGINE_CYCLE, decoderState.revolutionOne);
      // We want to display both cams so swap the values round to display primary as cam1 and secondary as cam2,
      // include the crank in the data as the third output
      BIT_WRITE(flags, BIT_COMPOSITE_LOG_PRI, decoder.secondary.isPinHigh());
      BIT_WRITE(flags, BIT_COMPOSITE_LOG_SEC, decoder.tertiary.isPinHigh());
      BIT_WRITE(flags, BIT_COMPOSITE_LOG_TER, decoder.primary.isPinHigh());
      BIT_WRITE(flags, BIT_COMPOSITE_LOG_TRIG, whichTooth==LogTooth::Tertiary);
      break;
    
    case decoders::tooth_logger::LogType::Tooth:
    default:
      break;
  }

  return flags;
}

static auto getLogEntryTimestamp(uint32_t curTime, decoders::tooth_logger::LogType logType, const decoders::shared::state_t &decoderState)
{
  if (logType==decoders::tooth_logger::LogType::Tooth)
  { 
    return (uint32_t)decoderState.curGap; // Tooth log is always the primary gap
  }
  return curTime;
}

void tooth_log_t::addLogEntry(uint32_t curTime, LogTooth whichTooth, const decoder_t &decoder, const decoders::shared::state_t &decoderState)
{
  if (logType!=LogType::None)
  {
    log.push_back({
      getLogEntryTimestamp(curTime, logType, decoderState),
      generateLogFlags(logType, whichTooth, decoder, decoderState)
    });
  }
}

}
}