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

static auto createCompositeLogItem(const decoder_t &decoder, const decoders::shared::state_t &decoderState)
{
  decoders::tooth_logger::log_entry_t entry = { micros(), 0 };

  BIT_WRITE(entry.flags, BIT_COMPOSITE_LOG_SYNC, decoder.getSyncStatus()==SyncStatus::Full);
  BIT_WRITE(entry.flags, BIT_COMPOSITE_ENGINE_CYCLE, decoderState.revolutionOne);

  return entry;
}

static auto createLogItem(decoders::tooth_logger::LogType logType, LogTooth whichTooth, const decoder_t &decoder, const decoders::shared::state_t &decoderState)
{
  decoders::tooth_logger::log_entry_t entry = {};

  switch (logType)
  {
    case decoders::tooth_logger::LogType::Tooth:
      if (whichTooth==LogTooth::Primary)
      {
        entry = { decoderState.curGap, 0 }; 
      }
      break;

    case decoders::tooth_logger::LogType::Composite:
      entry = createCompositeLogItem(decoder, decoderState);
      BIT_WRITE(entry.flags, BIT_COMPOSITE_LOG_PRI, decoder.primary.isPinHigh());
      BIT_WRITE(entry.flags, BIT_COMPOSITE_LOG_SEC, decoder.secondary.isPinHigh()); 
      BIT_WRITE(entry.flags, BIT_COMPOSITE_LOG_TER, decoder.tertiary.isPinHigh());
      BIT_WRITE(entry.flags, BIT_COMPOSITE_LOG_TRIG, whichTooth!=LogTooth::Primary);
      break;
  
    case decoders::tooth_logger::LogType::Composite2ndCam:
      entry = createCompositeLogItem(decoder, decoderState);
      BIT_WRITE(entry.flags, BIT_COMPOSITE_LOG_PRI, decoder.primary.isPinHigh());
      BIT_WRITE(entry.flags, BIT_COMPOSITE_LOG_SEC, decoder.tertiary.isPinHigh()); // only the BIT_COMPOSITE_LOG_SEC value is visualised hence the swapping of the data
      BIT_WRITE(entry.flags, BIT_COMPOSITE_LOG_TER, decoder.secondary.isPinHigh());
      BIT_WRITE(entry.flags, BIT_COMPOSITE_LOG_TRIG, whichTooth!=LogTooth::Primary);
      break;

    case decoders::tooth_logger::LogType::CompositeBothCams:
      entry = createCompositeLogItem(decoder, decoderState);
      // We want to display both cams so swap the values round to display primary as cam1 and secondary as cam2,
      // include the crank in the data as the third output
      BIT_WRITE(entry.flags, BIT_COMPOSITE_LOG_PRI, decoder.secondary.isPinHigh());
      BIT_WRITE(entry.flags, BIT_COMPOSITE_LOG_SEC, decoder.tertiary.isPinHigh());
      BIT_WRITE(entry.flags, BIT_COMPOSITE_LOG_TER, decoder.primary.isPinHigh());
      BIT_WRITE(entry.flags, BIT_COMPOSITE_LOG_TRIG, whichTooth==LogTooth::Tertiary);
      break;
    
    default:
      break;
  }

  return entry;
}

void tooth_log_t::addLogEntry(LogTooth whichTooth, const decoder_t &decoder, const decoders::shared::state_t &decoderState)
{
  auto logItem = createLogItem(logType, whichTooth, decoder, decoderState);
  if (!isFull() && (logItem.toothTime!=0))
  {
    log.push_back(logItem); 
  }
}

}
}