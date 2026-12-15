#include "optispark8.h"
#include "globals.h"
#include "atomic.h"

namespace decoders {
namespace optispark8 {

/** GM Gen II LT1 Optispark, eight-slot low-resolution track only.
 * @defgroup dec_optispark8 GM LT1 Optispark (8-slot only)
 * @ingroup dec
 * @{
 * Both edges of one cam-speed input identify the 720-degree cycle. Geometry:
 * https://github.com/speeduino/Ardu-Stim/blob/51f624a9ae369035211952862befe099c2b93a58/ardustim/ardustim/wheel_defs.h
 * This reference is NOT a verified cylinder #1 TDC offset. See reference/Optispark8.md.
 */
struct optispark8_state_t
{
  uint32_t gaps[3];                 // Previous intervals, newest first (ISR only)
  volatile uint32_t quarterPeriod; // Time between the evenly spaced rising edges (90 crank degrees)
  uint8_t history;                  // Edges seen, saturated at five
  bool lastHigh;
};
static optispark8_state_t optispark8;
static constexpr uint16_t edgeAngles[] = {
  86, 100, 176, 180, 266, 290, 356, 360, 446, 480, 536, 540, 626, 670, 716, 720
};
static constexpr uint32_t OPTISPARK_MAX_GAP = MICROS_PER_SEC / 2U;

void reset(statuses &current, shared::state_t &state)
{
  ATOMIC()
  {
    state.reset();
    optispark8 = {};
    state.toothCurrentCount = 0;
    state.toothLastMinusOneToothTime = 0;
    state.toothOneTime = state.toothOneMinusOneTime = 0;
    state.revolutionOne = false;
    current.startRevolutions = 0;
    state.decoderStatus.toothAngleIsCorrect = false;
    state.MAX_STALL_TIME = OPTISPARK_MAX_GAP;
  }
}

static void loseOptispark8Sync(statuses &current, shared::state_t &state)
{
  if (state.decoderStatus.syncStatus == SyncStatus::Full) { ++current.syncLossCounter; }
  reset(current, state);
}

static bool isOptispark8Sync(uint32_t gap)
{
  // 14/86, 86/4, 4/46. The third ratio rejects reverse rotation.
  // All gaps are bounded by OPTISPARK_MAX_GAP, so these products fit uint32_t.
  return (gap * 100U >= optispark8.gaps[0] * 12U)
      && (gap * 100U <= optispark8.gaps[0] * 21U)
      && (optispark8.gaps[0] >= optispark8.gaps[1] * 16U)
      && (optispark8.gaps[0] <= optispark8.gaps[1] * 27U)
      && (optispark8.gaps[1] * 1000U >= optispark8.gaps[2] * 65U)
      && (optispark8.gaps[1] * 1000U <= optispark8.gaps[2] * 110U);
}

static bool updateToothPosition(bool high, bool syncEdge, uint32_t gap, shared::state_t &state)
{
  if (state.decoderStatus.syncStatus != SyncStatus::Full)
  {
    if (syncEdge && (optispark8.quarterPeriod != 0U))
    {
      state.toothCurrentCount = 2; // Falling edge at 100 reference crank degrees
      state.decoderStatus.syncStatus = SyncStatus::Full;
    }
    return true;
  }

  const uint8_t next = state.toothCurrentCount == 16U ? 1U : state.toothCurrentCount + 1U;
  const uint16_t degrees = next == 1U ? 86U : edgeAngles[next - 1U] - edgeAngles[next - 2U];
  const uint32_t expected = optispark8.quarterPeriod * degrees;
  const uint32_t measured = gap * 90U;
  // Check every edge and allow one-third timing variation.
  if ((high != ((next & 1U) != 0U))
      || (measured < expected - expected / 3U)
      || (measured > expected + expected / 3U)
      || (syncEdge != (next == 2U)))
  {
    return false;
  }

  state.toothCurrentCount = next;
  return true;
}

void triggerPrimary(uint32_t now, statuses &current, shared::state_t &state, const config4 &page4)
{
  const bool high = current.decoder.primary.isPinHigh() != (page4.TrigEdge != 0U);
  const uint32_t gap = now - state.toothLastToothTime;
  state.decoderStatus.validTrigger = false;
  // A timeout, duplicate edge or impossible interval invalidates the history.
  if ((optispark8.history != 0U)
      && ((gap == 0U) || (gap > state.MAX_STALL_TIME) || (high == optispark8.lastHigh)))
  {
    loseOptispark8Sync(current, state);
  }
  if (optispark8.history == 0U)
  {
    state.toothLastToothTime = now;
    optispark8.lastHigh = high;
    optispark8.history = 1;
    return;
  }

  const bool syncEdge = !high && (optispark8.history >= 4U) && isOptispark8Sync(gap);
  if (!updateToothPosition(high, syncEdge, gap, state))
  {
    loseOptispark8Sync(current, state);
    state.toothLastToothTime = now;
    optispark8.lastHigh = high;
    optispark8.history = 1;
    return;
  }

  if (high && (optispark8.history >= 2U))
  {
    // A complete high+low interval is always 90 degrees, independent of window width.
    optispark8.quarterPeriod = gap + optispark8.gaps[0];
  }
  state.toothLastMinusOneToothTime = state.toothLastToothTime;
  state.toothLastToothTime = now;
  state.curGap = gap; // The common tooth logger uses this interval.
  optispark8.gaps[2] = optispark8.gaps[1];
  optispark8.gaps[1] = optispark8.gaps[0];
  optispark8.gaps[0] = gap;
  optispark8.lastHigh = high;
  if (optispark8.history < 5U) { ++optispark8.history; }
  state.decoderStatus.validTrigger = true;

  if (state.decoderStatus.syncStatus == SyncStatus::Full)
  {
    state.MAX_STALL_TIME = std::min(OPTISPARK_MAX_GAP, (uint32_t)optispark8.quarterPeriod * 2U);
    state.revolutionOne = (state.toothCurrentCount >= 8U) && (state.toothCurrentCount < 16U);
    if (((state.toothCurrentCount == 8U) || (state.toothCurrentCount == 16U))
        && (current.startRevolutions != UINT32_MAX))
    {
      ++current.startRevolutions;
    }
    if (state.toothCurrentCount == 16U)
    {
      state.toothOneMinusOneTime = state.toothOneTime;
      state.toothOneTime = now;
    }
  }
}

uint32_t getRevolutionTime(const shared::state_t &state)
{
  const auto data = atomic_copy(state.decoderStatus.syncStatus, optispark8.quarterPeriod);
  if ((std::get<0>(data) != SyncStatus::Full) || (std::get<1>(data) == 0U)) { return 0; }
  return std::get<1>(data) * 4U;
}

int16_t getCrankAngle(uint32_t now, const shared::state_t &state, const config4 &page4, uint16_t cycleAngle)
{
  const auto data = atomic_copy(state.decoderStatus.syncStatus, state.toothCurrentCount, state.toothLastToothTime, optispark8.quarterPeriod);
  const uint16_t tooth = std::get<1>(data);
  const uint32_t period = std::get<3>(data);
  if ((std::get<0>(data) != SyncStatus::Full) || (tooth == 0U) || (tooth > 16U) || (period == 0U)) { return 0; }
  uint32_t elapsed = now - std::get<2>(data);
  // An ISR may have recorded a newer timestamp than the caller sampled. Also bound stale queries.
  if (elapsed > period * 2U) { elapsed = 0; }
  int16_t angle = edgeAngles[tooth - 1U] + page4.triggerAngle + (int16_t)((elapsed * 90U) / period);
  // The table already describes 720 degrees: do not add state.revolutionOne or depend on TrigSpeed.
  if (angle >= 720) { angle -= 720; }
  if (angle < 0) { angle += 720; }
  if ((cycleAngle == 360) && (angle >= 360)) { angle -= 360; }
  return angle;
}
/** @} */

}
}
