/** @file
 * Custom Programmable I/O.
 * The config related to Programmable I/O is found on page13 (of type @ref config13).
 */
#include "programmableIOControl.h"
#include "programmableIOControl_details.h"
#include "../../../logger.h"
#include "../../../units.h"
#include "../../../unit_testing.h"
#include "../../../globals.h"
#include "../../../preprocessor.h"
#include "src/comms/tsOutputChannels.h"

using namespace programmableIOControl_details;

TESTABLE_STATIC state_t state; // The current state of the programmable I/O system, including the status of each channel and its timers

void __attribute__((optimize("Os"))) initialiseProgrammableIO(config13& page13)
{
  for (uint8_t y = 0; y < _countof(state_t::channels); ++y)
  {
    state.channels[y].initialize(page13, y);
  }
}

TESTABLE_INLINE_STATIC bool applyOutputTimeLimit(const processing_channel_t& channel, bool ruleActive)
{
  return ruleActive && !(channel.hasMaxLimit() && channel.outputDelayExpired());
}

TESTABLE_INLINE_STATIC bool isRuleActive(const rule_t& rule, const processing_channel_t &channel, getDataFn pGetData) noexcept
{
  return applyOutputTimeLimit(channel, rule.evaluate(state, pGetData));
}

static inline void processChannelActive(processing_channel_t &channel)
{
  channel.incrementActivationDelay();
  if (channel.activationDelayExpired())
  {
    if (channel._channel_state.isOutputActive && !channel.outputDelayExpired()) { ++channel._channel_state.outputDelayCount; }
    channel._channel_state.updateStatus(true);
  }
}

static inline void processChannelInactive(processing_channel_t &channel)
{
  channel.incrementOutputDelay();
  if (channel.outputDelayExpired())
  {
    if(channel.limitType==LimitingType::Min) { channel._channel_state.outputDelayCount = 0; }
    channel._channel_state.updateStatus(false);
  }

  channel._channel_state.activationDelayCount = 0;
}

static inline void processChannel(channel_state_t &channel, const config13& page13, getDataFn pGetData)
{
  if ( channel.isPinValid() )
  {
    rule_t rule(page13, channel._index);
    processing_channel_t processingChannel(page13, channel);
    if (isRuleActive(rule, processingChannel, pGetData))
    {
      processChannelActive(processingChannel);
    }
    else
    {
      processChannelInactive(processingChannel);
    }
  }
}

/** Check all (8) programmable I/O:s and carry out action on output pin as needed.
 * Compare 2 (16 bit) vars in a way configured by @ref cmpOperation (see also @ref config13.operation).
 * Use programmableIOGetData() to get 2 vars to compare.
 * Skip all programmable I/O:s where output pin is set 0 (meaning: not programmed).
 */
TESTABLE_INLINE_STATIC void programmableIOControl(const config13& page13, getDataFn pGetData)
{
  for (auto& channel_state: state.channels)
  {
    processChannel(channel_state, page13, pGetData);
  }
}

// LCOV_EXCL_START
void programmableIOControl(const config13& page13)
{
  programmableIOControl(page13, programmableIOGetData);
}
// LCOV_EXCL_STOP

/** @brief Get single I/O data var (from current) for comparison. */
TESTABLE_INLINE_STATIC int16_t programmableIOGetData(uint16_t index, pLogFunction_t pGetLogEntry)
{
  int16_t result;
  if ( index < TS_PRIMARY_OUTPUT_CHANNELS )
  {
    if(is2ByteEntry(index)) { result = word(pGetLogEntry(currentStatus, index+1), pGetLogEntry(currentStatus, index)); }
    else { result = pGetLogEntry(currentStatus, index); }
    
    //Special cases for temperatures
    if( (index == 6) || (index == 7) ) { result = temperatureRemoveOffset(result); }
  }
  else if ( index == 239U ) { result = (int16_t)(std::min)((uint32_t)runSecsX10, (uint32_t)INT16_MAX); }
  else { result = -1; } //Index is bigger than fullStatus array
  return result;
}

// LCOV_EXCL_START
int16_t programmableIOGetData(uint16_t index)
{
  return programmableIOGetData(index, getPrimaryTSLogEntry);
}

uint8_t getProgrammableIOOutputStatus(void)
{
    return state.compressedOutputStatus();
}

// LCOV_EXCL_STOP

