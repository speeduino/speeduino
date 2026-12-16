#include "optispark8.h"
#include "globals.h"
#include "atomic.h"
#include "maths.h"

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
static constexpr uint32_t OPTISPARK_MAX_GAP = MICROS_PER_SEC / 2U;

void __attribute__((optimize("Os"))) initialise(shared::state_t &state)
{
  state.toothAngles[0] = 86;
  state.toothAngles[1] = 100;
  state.toothAngles[2] = 176;
  state.toothAngles[3] = 180;
  state.toothAngles[4] = 266;
  state.toothAngles[5] = 290;
  state.toothAngles[6] = 356;
  state.toothAngles[7] = 360;
  state.toothAngles[8] = 446;
  state.toothAngles[9] = 480;
  state.toothAngles[10] = 536;
  state.toothAngles[11] = 540;
  state.toothAngles[12] = 626;
  state.toothAngles[13] = 670;
  state.toothAngles[14] = 716;
  state.toothAngles[15] = 720;
  state.decoderFeatures.supportsSequential = true;
}

// curGap, curGap2 and curGap3 hold the last three intervals, newest first.
// targetGap holds the rising-to-rising period (90 crank degrees).
// toothSystemCount counts observed edges up to five. With no secondary
// input, secondaryToothCount stores the previous primary edge's level.
void __attribute__((optimize("Os"))) reset(statuses &current, shared::state_t &state)
{
  ATOMIC()
  {
    state.reset();
    state.curGap = 0;
    state.curGap2 = 0;
    state.curGap3 = 0;
    state.targetGap = 0;
    state.toothCurrentCount = 0;
    state.toothLastMinusOneToothTime = 0;
    state.toothOneTime = state.toothOneMinusOneTime = 0;
    state.revolutionOne = false;
    current.startRevolutions = 0;
    current.syncStatus = SyncStatus::None;
    state.toothAngleIsValid = false;
    state.MAX_STALL_TIME = OPTISPARK_MAX_GAP;
  }
}

static void loseOptispark8Sync(statuses &current, shared::state_t &state)
{
  if (current.syncStatus == SyncStatus::Full) { ++current.syncLossCounter; }
  reset(current, state);
}

static bool isOptispark8Sync(uint32_t gap, const shared::state_t &state)
{
  // 14/86, 86/4, 4/46. The third ratio rejects reverse rotation.
  // All gaps are bounded by OPTISPARK_MAX_GAP, so these products fit uint32_t.
  const uint32_t previousGap = state.curGap;
  const uint32_t secondPreviousGap = state.curGap2;
  const uint32_t thirdPreviousGap = state.curGap3;
  return (gap * 100U >= previousGap * 12U)
      && (gap * 100U <= previousGap * 21U)
      && (previousGap >= secondPreviousGap * 16U)
      && (previousGap <= secondPreviousGap * 27U)
      && (secondPreviousGap * 1000U >= thirdPreviousGap * 65U)
      && (secondPreviousGap * 1000U <= thirdPreviousGap * 110U);
}

static bool updateToothPosition(statuses &current, bool high, bool syncEdge, uint32_t gap, shared::state_t &state)
{
  if (current.syncStatus != SyncStatus::Full)
  {
    if (syncEdge && (state.targetGap != 0U))
    {
      state.toothCurrentCount = 2; // Falling edge at 100 reference crank degrees
      current.syncStatus = SyncStatus::Full;
    }
    return true;
  }

  const uint8_t next = state.toothCurrentCount == 16U ? 1U : state.toothCurrentCount + 1U;
  const uint16_t degrees = next == 1U ? state.toothAngles[0] : state.toothAngles[next - 1U] - state.toothAngles[next - 2U];
  const uint32_t expected = state.targetGap * degrees;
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
  state.validTrigger = false;
  // A timeout, duplicate edge or impossible interval invalidates the history.
  if ((state.toothSystemCount != 0U)
      && ((gap == 0U) || (gap > state.MAX_STALL_TIME) || (high == (state.secondaryToothCount != 0U))))
  {
    loseOptispark8Sync(current, state);
  }
  if (state.toothSystemCount == 0U)
  {
    state.toothLastToothTime = now;
    state.secondaryToothCount = high;
    state.toothSystemCount = 1;
    return;
  }

  const bool syncEdge = !high && (state.toothSystemCount >= 4U) && isOptispark8Sync(gap, state);
  if (!updateToothPosition(current, high, syncEdge, gap, state))
  {
    loseOptispark8Sync(current, state);
    state.toothLastToothTime = now;
    state.secondaryToothCount = high;
    state.toothSystemCount = 1;
    return;
  }

  if (high && (state.toothSystemCount >= 2U))
  {
    // A complete high+low interval is always 90 degrees, independent of window width.
    state.targetGap = gap + state.curGap;
  }
  state.toothLastMinusOneToothTime = state.toothLastToothTime;
  state.toothLastToothTime = now;
  state.curGap3 = state.curGap2;
  state.curGap2 = state.curGap;
  state.curGap = gap; // The common tooth logger uses this interval.
  state.secondaryToothCount = high;
  if (state.toothSystemCount < 5U) { ++state.toothSystemCount; }
  state.validTrigger = true;

  if (current.syncStatus == SyncStatus::Full)
  {
    state.MAX_STALL_TIME = std::min(OPTISPARK_MAX_GAP, (uint32_t)state.targetGap * 2U);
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

uint32_t getRevolutionTime(const statuses &current, const shared::state_t &state)
{
  const auto data = atomic_copy(current.syncStatus, state.targetGap);
  if ((std::get<0>(data) != SyncStatus::Full) || (std::get<1>(data) == 0U)) { return 0; }
  return std::get<1>(data) * 4U;
}

int16_t getCrankAngle(uint32_t now, const statuses &current, const shared::state_t &state, const config4 &page4, int16_t cycleAngle)
{
  const auto data = atomic_copy(current.syncStatus, state.toothCurrentCount, state.toothLastToothTime, state.targetGap);
  const uint16_t tooth = std::get<1>(data);
  const uint32_t period = std::get<3>(data);
  if ((std::get<0>(data) != SyncStatus::Full) || (tooth == 0U) || (tooth > 16U) || (period == 0U)) { return 0; }
  uint32_t elapsed = now - std::get<2>(data);
  // An ISR may have recorded a newer timestamp than the caller sampled. Also bound stale queries.
  if (elapsed > period * 2U) { elapsed = 0; }
  // The table describes the entire 720-degree cycle.
  const int16_t angle = state.toothAngles[tooth - 1U] + page4.triggerAngle + (int16_t)((elapsed * 90U) / period);
  return normalize<int16_t>(0, cycleAngle, angle);
}
/** @} */

}
}
