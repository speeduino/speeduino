#include <type_traits>
#include "tsOutputChannels.h"
#include "maths.h"
#include "units.h"
#include "bit_manip.h"
#include "scheduler_fuel_controller.h"
#include "src/controllers/reset/resetControl.h"
#include "scheduledIO_inj.h"
#include "src/controllers/progammableIO/programmableIOControl.h"
#include "prog_mem_support.h"

static_assert(
  std::is_same<decltype(getSecondaryTSLogEntry), pLogFunction_t>::value, 
  "Primary and secondary log getters must be interchangeable"
);

#pragma GCC optimize("Os")

static byte compressStatusBits(const bool *bits, uint8_t count) noexcept
{
  byte status = 0;
  for (uint8_t i = 0; i < count; i++)
  {
    BIT_WRITE(status, i, bits[i]);
  }
  return status;
}

TESTABLE_STATIC byte buildStatus1(const statuses &current)
{
  bool bits[] = {
    BIT_CHECK(getInjectorStatus(), 0),
    BIT_CHECK(getInjectorStatus(), 1),
    BIT_CHECK(getInjectorStatus(), 2),
    BIT_CHECK(getInjectorStatus(), 3),
    current.isDFCOActive,
    false, // Unused
    current.isToothLog1Full,
  };
  return compressStatusBits(bits, _countof(bits));
}

static byte buildStatus2(const statuses &current)
{
  bool bits[] = {
    current.launchStatus.launchingHard,
    current.launchStatus.launchingSoft,
    current.schedulerCutState.status == SchedulerCutStatus::Full,
    current.softLimitActive,
    false, // Unused
    false, // Unused
    current.idleOn,
    current.decoder.getStatus().syncStatus==SyncStatus::Full,
  };
  return compressStatusBits(bits, _countof(bits));
}

static byte buildStatus3(const statuses &current)
{
  bool bits[] = {
    isResetPreventActive(),
    current.nitrousStatus!=NITROUS_OFF,
    current.secondFuelTableActive,
    current.vssUiRefresh,
    current.decoder.getStatus().syncStatus==SyncStatus::Partial,
  };
  byte status3 = compressStatusBits(bits, _countof(bits));
  status3 |= (current.nSquirts << 5U); // Uses bits 5-7
  return status3;
}

static byte buildStatus4(const statuses &current)
{
  bool bits[] = {
    current.wmiTankEmpty,
    current.vvt1.angleError,
    current.vvt2.angleError,
    current.fanDuty!=0,
    current.burnPending,
    current.stagingActive,
    current.commCompat,
    current.allowLegacyComms,
  };
  return compressStatusBits(bits, _countof(bits));
}

static byte buildStatus5(const statuses &current)
{
  bool bits[] = {
    false, // Unused
    current.launchStatus.flatShiftingSoft,
    current.secondSparkTableActive,
    current.knockRetardActive,
    current.knockPulseDetected,
    current.launchStatus.clutchTrigger,
  };
  return compressStatusBits(bits, _countof(bits));
}

TESTABLE_STATIC byte buildEngineStatus(const statuses &current)
{
  bool bits[] = {
    current.rotationStatus==EngineRotationStatus::Running,
    current.rotationStatus==EngineRotationStatus::Cranking,
    current.aseIsActive,
    current.wueIsActive,
    current.isAcceleratingTPS,
    current.isDeceleratingTPS,
  };
  return compressStatusBits(bits, _countof(bits));
}

static byte buildTestOutput(const statuses &current)
{
  bool bits[] = {
    false,                    // Bit 0: testenabled in the INI. Must stay 0, otherwise TS greys out all test buttons
    current.isTestModeActive, // Bit 1: testactive in the INI
  };
  return compressStatusBits(bits, _countof(bits));
}

TESTABLE_STATIC byte buildSdCardStatus(const statuses &current)
{
  bool bits[] = {
    current.sdCardPresent,
    current.sdCardType==1U,
    current.sdCardReady,
    current.sdCardLogging,
    current.sdCardError,
    false, // Unused
    current.sdCardFS==1U,
    current.sdCardUnused,
  };
  return compressStatusBits(bits, _countof(bits));
}

static byte buildAirConStatus(const statuses &current)
{
  bool bits[] = {
    current.acStatus.acRequested,
    current.acStatus.compressorOn,
    current.acStatus.rpmLockoutActive,
    current.acStatus.tpsLockoutActive,
    current.acStatus.turningOn,
    current.acStatus.cltLockoutActive,
    current.acStatus.fanOn,
  };
  return compressStatusBits(bits, _countof(bits));
}

static byte buildEngineProtectStatus(const statuses &current)
{
  bool bits[] = {
    current.engineProtect.rpm,
    current.engineProtect.boostCut,
    current.engineProtect.oil,
    current.engineProtect.afr,
    current.engineProtect.coolant,
    false, // Unused
    false, // Unused
    current.ioError,    
  };
  return compressStatusBits(bits, _countof(bits));
}

enum class LogIndex : uint8_t
{
  SECL = 0,
  STATUS1 = 1,
  ENGINE_STATUS = 2,
  SYNC_LOSS_COUNTER = 3,
  MAP = 4,
  IAT = 5,
  COOLANT = 6,
  BAT_CORRECTION = 7,
  BATTERY10 = 8,
  O2 = 9,
  EGO_CORRECTION = 10,
  IAT_CORRECTION = 11,
  WUE_CORRECTION = 12,
  RPM = 13,
  AE_AMOUNT = 14,
  CORRECTIONS = 15,
  VE1 = 16,
  VE2 = 17,
  AFR_TARGET = 18,
  TPS_DOT = 19,
  ADVANCE = 20,
  TPS = 21,
  LOOPS_PER_SECOND = 22,
  FREE_RAM = 23,
  BOOST_TARGET = 24,
  BOOST_DUTY = 25,
  STATUS2 = 26,
  RPM_DOT = 27,
  ETHANOL_PCT = 28,
  FLEX_CORRECTION = 29,
  FLEX_IGN_CORRECTION = 30,
  IDLE_LOAD = 31,
  TEST_OUTPUT = 32,
  O2_2 = 33,
  BARO = 34,
  CANIN_0 = 35,
  CANIN_1 = 36,
  CANIN_2 = 37,
  CANIN_3 = 38,
  CANIN_4 = 39,
  CANIN_5 = 40,
  CANIN_6 = 41,
  CANIN_7 = 42,
  CANIN_8 = 43,
  CANIN_9 = 44,
  CANIN_10 = 45,
  CANIN_11 = 46,
  CANIN_12 = 47,
  CANIN_13 = 48,
  CANIN_14 = 49,
  CANIN_15 = 50,
  TPS_ADC = 51,
  NEXT_ERROR = 52,
  INJ1_PW = 53,
  INJ2_PW = 54,
  INJ3_PW = 55,
  INJ4_PW = 56,
  STATUS3 = 57,
  ENGINE_PROTECT_STATUS = 58,
  FUEL_LOAD = 59,
  IGN_LOAD = 60,
  DWELL = 61,
  CL_IDLE_TARGET = 62,
  MAP_DOT = 63,
  VVT1_ANGLE = 64,
  VVT1_TARGET_ANGLE = 65,
  VVT1_DUTY = 66,
  FLEX_BOOST_CORRECTION = 67,
  BARO_CORRECTION = 68,
  VE = 69,
  ASE_VALUE = 70,
  VSS = 71,
  GEAR = 72,
  FUEL_PRESSURE = 73,
  OIL_PRESSURE = 74,
  WMI_PW = 75,
  STATUS4 = 76,
  VVT2_ANGLE = 77,
  VVT2_TARGET_ANGLE = 78,
  VVT2_DUTY = 79,
  PROG_IO_STATUS = 80,
  FUEL_TEMP = 81,
  FUEL_TEMP_CORRECTION = 82,
  ADVANCE1 = 83,
  ADVANCE2 = 84,
  SD_CARD_STATUS = 85,
  EMAP = 86,
  FAN_DUTY = 87,
  AIR_CON_STATUS = 88,
  ACTUAL_DWELL = 89,
  STATUS5 = 90,
  KNOCK_COUNT = 91,
  KNOCK_RETARD = 92,
  INJ5_PW = 93,
  INJ6_PW = 94,
  INJ7_PW = 95,
  INJ8_PW = 96,
  SYSTEM_TEMP = 97,
  LAUNCH_CORRECTION = 98,
  INJ_ANGLE = 99,
  NITROUS_STATUS = 100,
};

static int16_t getMultiByteTSLogEntry(const statuses &current, LogIndex logIndex)
{
  int16_t statusValue = 0;

  switch (logIndex)
  {
    case LogIndex::SECL: statusValue = current.secl; break;
    case LogIndex::STATUS1: statusValue = buildStatus1(current); break;
    case LogIndex::ENGINE_STATUS: statusValue = buildEngineStatus(current); break;
    case LogIndex::SYNC_LOSS_COUNTER: statusValue = current.syncLossCounter; break;
    case LogIndex::MAP: statusValue = current.MAP; break;
    case LogIndex::IAT: statusValue = current.IAT; break;
    case LogIndex::COOLANT: statusValue = current.coolant; break;
    case LogIndex::BAT_CORRECTION: statusValue = current.batCorrection; break;
    case LogIndex::BATTERY10: statusValue = current.battery10; break;
    case LogIndex::O2: statusValue = current.O2; break;
    case LogIndex::EGO_CORRECTION: statusValue = current.egoCorrection; break;
    case LogIndex::IAT_CORRECTION: statusValue = current.iatCorrection; break;
    case LogIndex::WUE_CORRECTION: statusValue = current.wueCorrection; break;
    case LogIndex::RPM: statusValue = current.RPM; break;
    case LogIndex::AE_AMOUNT: statusValue = current.AEamount; break;
    case LogIndex::CORRECTIONS: statusValue = current.corrections; break;
    case LogIndex::VE1: statusValue = current.VE1; break;
    case LogIndex::VE2: statusValue = current.VE2; break;
    case LogIndex::AFR_TARGET: statusValue = current.afrTarget; break;
    case LogIndex::TPS_DOT: statusValue = current.tpsDOT; break;
    case LogIndex::ADVANCE: statusValue = current.advance; break;
    case LogIndex::TPS: statusValue = current.TPS; break;
    case LogIndex::LOOPS_PER_SECOND: statusValue = current.loopsPerSecond; break;
    case LogIndex::FREE_RAM: statusValue = freeRam(); break;
    case LogIndex::BOOST_TARGET: statusValue = current.boostTarget; break;
    case LogIndex::BOOST_DUTY: statusValue = current.boostDuty; break;
    case LogIndex::STATUS2: statusValue = buildStatus2(current); break;
    case LogIndex::RPM_DOT: statusValue = current.rpmDOT; break;
    case LogIndex::ETHANOL_PCT: statusValue = current.ethanolPct; break;
    case LogIndex::FLEX_CORRECTION: statusValue = current.flexCorrection; break;
    case LogIndex::FLEX_IGN_CORRECTION: statusValue = current.flexIgnCorrection; break;
    case LogIndex::IDLE_LOAD: statusValue = current.idleLoad; break;
    case LogIndex::TEST_OUTPUT: statusValue = buildTestOutput(current); break;
    case LogIndex::O2_2: statusValue = current.O2_2; break;
    case LogIndex::BARO: statusValue = current.baro; break;
    case LogIndex::CANIN_0: statusValue = current.canin[0]; break;
    case LogIndex::CANIN_1: statusValue = current.canin[1]; break;
    case LogIndex::CANIN_2: statusValue = current.canin[2]; break;
    case LogIndex::CANIN_3: statusValue = current.canin[3]; break;
    case LogIndex::CANIN_4: statusValue = current.canin[4]; break;
    case LogIndex::CANIN_5: statusValue = current.canin[5]; break;
    case LogIndex::CANIN_6: statusValue = current.canin[6]; break;
    case LogIndex::CANIN_7: statusValue = current.canin[7]; break;
    case LogIndex::CANIN_8: statusValue = current.canin[8]; break;
    case LogIndex::CANIN_9: statusValue = current.canin[9]; break;
    case LogIndex::CANIN_10: statusValue = current.canin[10]; break;
    case LogIndex::CANIN_11: statusValue = current.canin[11]; break;
    case LogIndex::CANIN_12: statusValue = current.canin[12]; break;
    case LogIndex::CANIN_13: statusValue = current.canin[13]; break;
    case LogIndex::CANIN_14: statusValue = current.canin[14]; break;
    case LogIndex::CANIN_15: statusValue = current.canin[15]; break;
    case LogIndex::TPS_ADC: statusValue = current.tpsADC; break;
    case LogIndex::NEXT_ERROR: statusValue = 0U /*getNextError()*/; break;
    case LogIndex::INJ1_PW: statusValue = fuelSchedule1.pw; break;
#if (INJ_CHANNELS >= 2)
    case LogIndex::INJ2_PW: statusValue = fuelSchedule2.pw; break;
#endif
#if (INJ_CHANNELS >= 3)
    case LogIndex::INJ3_PW: statusValue = fuelSchedule3.pw; break;
#endif
#if (INJ_CHANNELS >= 4)
    case LogIndex::INJ4_PW: statusValue = fuelSchedule4.pw; break;
#endif
    case LogIndex::STATUS3: statusValue = buildStatus3(current); break;
    case LogIndex::ENGINE_PROTECT_STATUS: statusValue = buildEngineProtectStatus(current); break;
    case LogIndex::FUEL_LOAD: statusValue = current.fuelLoad; break;
    case LogIndex::IGN_LOAD: statusValue = current.ignLoad; break;
    case LogIndex::DWELL: statusValue = (int16_t)current.dwell; break;
    case LogIndex::CL_IDLE_TARGET: statusValue = current.CLIdleTarget; break;
    case LogIndex::MAP_DOT: statusValue = current.mapDOT; break;
    case LogIndex::VVT1_ANGLE: statusValue = current.vvt1.angle; break;
    case LogIndex::VVT1_TARGET_ANGLE: statusValue = current.vvt1.targetAngle; break;
    case LogIndex::VVT1_DUTY: statusValue = current.vvt1.duty; break;
    case LogIndex::FLEX_BOOST_CORRECTION: statusValue = current.flexBoostCorrection; break;
    case LogIndex::BARO_CORRECTION: statusValue = current.baroCorrection; break;
    case LogIndex::VE: statusValue = current.VE; break;
    case LogIndex::ASE_VALUE: statusValue = current.ASEValue; break;
    case LogIndex::VSS: statusValue = current.vss; break;
    case LogIndex::GEAR: statusValue = current.gear; break;
    case LogIndex::FUEL_PRESSURE: statusValue = current.fuelPressure; break;
    case LogIndex::OIL_PRESSURE: statusValue = current.oilPressure; break;
    case LogIndex::WMI_PW: statusValue = current.wmiPW; break;
    case LogIndex::STATUS4: statusValue = buildStatus4(current); break;
    case LogIndex::VVT2_ANGLE: statusValue = current.vvt2.angle; break;
    case LogIndex::VVT2_TARGET_ANGLE: statusValue = current.vvt2.targetAngle; break;
    case LogIndex::VVT2_DUTY: statusValue = current.vvt2.duty; break;
    case LogIndex::PROG_IO_STATUS: statusValue = getProgrammableIOOutputStatus(); break;
    case LogIndex::FUEL_TEMP: statusValue = current.fuelTemp; break;
    case LogIndex::FUEL_TEMP_CORRECTION: statusValue = current.fuelTempCorrection; break;
    case LogIndex::ADVANCE1: statusValue = current.advance1; break;
    case LogIndex::ADVANCE2: statusValue = current.advance2; break;
    case LogIndex::SD_CARD_STATUS: statusValue = buildSdCardStatus(current); break;
    case LogIndex::EMAP: statusValue = current.EMAP; break;
    case LogIndex::FAN_DUTY: statusValue = current.fanDuty; break;
    case LogIndex::AIR_CON_STATUS: statusValue = buildAirConStatus(current); break;
    case LogIndex::ACTUAL_DWELL: statusValue = current.actualDwell; break;
    case LogIndex::STATUS5: statusValue = buildStatus5(current); break;
    case LogIndex::KNOCK_COUNT: statusValue = current.knockCount; break;
    case LogIndex::KNOCK_RETARD: statusValue = current.knockRetard; break;
#if (INJ_CHANNELS >= 5)
    case LogIndex::INJ5_PW: statusValue = fuelSchedule5.pw; break;
#endif
#if (INJ_CHANNELS >= 6)
    case LogIndex::INJ6_PW: statusValue = fuelSchedule6.pw; break;
#endif
#if (INJ_CHANNELS >= 7)
    case LogIndex::INJ7_PW: statusValue = fuelSchedule7.pw; break;
#endif
#if (INJ_CHANNELS >= 8)
    case LogIndex::INJ8_PW: statusValue = fuelSchedule8.pw; break;
#endif
    case LogIndex::SYSTEM_TEMP: statusValue = current.systemTemp; break;
    case LogIndex::LAUNCH_CORRECTION: statusValue = current.launchCorrection; break;
    case LogIndex::INJ_ANGLE: statusValue = current.injAngle; break;
    case LogIndex::NITROUS_STATUS: statusValue = current.nitrousStatus; break;
    default: break;// MISRA check
  }

  return statusValue;
}

#if defined(UNIT_TEST)
int16_t getMultiByteTSLogEntry(const statuses &current, uint8_t logIndex)
{
  return getMultiByteTSLogEntry(current, static_cast<LogIndex>(logIndex));
}
#endif

#if defined(FPU_MAX_SIZE) && FPU_MAX_SIZE >= 32 //cppcheck-suppress misra-c2012-20.9
float getReadableFloatTSLogEntry(const statuses &current, uint8_t logIndex)
{
  float statusValue = 0.0f;

  switch ((LogIndex)logIndex)
  {
    case LogIndex::BATTERY10:
    case LogIndex::O2:
    case LogIndex::O2_2:
    case LogIndex::AFR_TARGET:
      statusValue = getMultiByteTSLogEntry(current, (LogIndex)logIndex) / 10.0f; 
      break;
    case LogIndex::TPS: 
      statusValue = getMultiByteTSLogEntry(current, (LogIndex)logIndex) / 2.0f; // TPS (0% to 100% = 0 to 200)
      break;    
    case LogIndex::INJ1_PW:
    case LogIndex::INJ2_PW:
    case LogIndex::INJ3_PW:
    case LogIndex::INJ4_PW:
    case LogIndex::INJ5_PW:
    case LogIndex::INJ6_PW:
    case LogIndex::INJ7_PW:
    case LogIndex::INJ8_PW:
      statusValue = getMultiByteTSLogEntry(current, (LogIndex)logIndex) / 1000.0f; 
      break;

    default: statusValue = getMultiByteTSLogEntry(current, (LogIndex)logIndex); break; //If logIndex value is NOT a float based one, use the regular function
  }

  return statusValue;
}

#endif

enum class LogTransform : uint8_t
{
  RAW = 0,
  TEMP_OFFSET,
  SHR_1,
  DIV_100,
  DIV_10,       // Useful for legacy secondary serial (tpsDOT / 10, mapDOT / 10)
  SIGNED_BYTE,  // Useful when legacy secondary casts 16-bit angle to int8_t
};

static int16_t applyTransform(int16_t rawVal, LogTransform transform)
{
  int16_t transformed = rawVal;

  switch (transform)
  {
    case LogTransform::TEMP_OFFSET:
      transformed = temperatureAddOffset(rawVal);
      break;
    case LogTransform::SHR_1:
      transformed = rawVal >> 1U;
      break;
    case LogTransform::DIV_100:
      transformed = div100(rawVal);
      break;
    case LogTransform::DIV_10:
      transformed = rawVal / 10;
      break;
    case LogTransform::SIGNED_BYTE:
      transformed = static_cast<int8_t>(rawVal);
      break;
    case LogTransform::RAW:
      break;
    default:
      break;
  }

  return transformed;
}

struct LogDescriptor
{
  LogIndex logIndex;      // Logical channel ID
  bool isHighByte : 1;    // false = low byte, true = high byte
  uint8_t transform : 7;  // LogTransform applied to the logical value
};

#define DESC8(idx, xform) \
  { LogIndex::idx, false, static_cast<uint8_t>(LogTransform::xform) }

#define DESC8_RAW(idx) DESC8(idx, RAW)

#define DESC16(idx, xform) \
  { LogIndex::idx, false, static_cast<uint8_t>(LogTransform::xform) }, \
  { LogIndex::idx, true,  static_cast<uint8_t>(LogTransform::xform) }

#define DESC16_RAW(idx) DESC16(idx, RAW)

#define CANIN_PAIR(n) DESC16_RAW(CANIN_##n)
#define CANIN_ALL_16 \
  CANIN_PAIR(0),  CANIN_PAIR(1),  CANIN_PAIR(2),  CANIN_PAIR(3),  \
  CANIN_PAIR(4),  CANIN_PAIR(5),  CANIN_PAIR(6),  CANIN_PAIR(7),  \
  CANIN_PAIR(8),  CANIN_PAIR(9),  CANIN_PAIR(10), CANIN_PAIR(11), \
  CANIN_PAIR(12), CANIN_PAIR(13), CANIN_PAIR(14), CANIN_PAIR(15)

// This **must** be kept in the same order as the INI file - it's
// indexed by the output channel index
static const LogDescriptor primaryLogDescriptors[TS_PRIMARY_OUTPUT_CHANNELS] PROGMEM = {
  DESC8_RAW(SECL),
  DESC8_RAW(STATUS1),
  DESC8_RAW(ENGINE_STATUS),
  DESC8_RAW(SYNC_LOSS_COUNTER),
  DESC16_RAW(MAP),
  DESC8(IAT, TEMP_OFFSET),
  DESC8(COOLANT, TEMP_OFFSET),
  DESC8_RAW(BAT_CORRECTION),
  DESC8_RAW(BATTERY10),
  DESC8_RAW(O2),
  DESC8_RAW(EGO_CORRECTION),
  DESC8_RAW(IAT_CORRECTION),
  DESC8_RAW(WUE_CORRECTION),
  DESC16_RAW(RPM),
  DESC8(AE_AMOUNT, SHR_1),
  DESC16_RAW(CORRECTIONS),
  DESC8_RAW(VE1),
  DESC8_RAW(VE2),
  DESC8_RAW(AFR_TARGET),
  DESC16_RAW(TPS_DOT),
  DESC8_RAW(ADVANCE),
  DESC8_RAW(TPS),
  DESC16_RAW(LOOPS_PER_SECOND),
  DESC16_RAW(FREE_RAM),
  DESC8(BOOST_TARGET, SHR_1),
  DESC8(BOOST_DUTY, DIV_100),
  DESC8_RAW(STATUS2),
  DESC16_RAW(RPM_DOT),
  DESC8_RAW(ETHANOL_PCT),
  DESC8_RAW(FLEX_CORRECTION),
  DESC8_RAW(FLEX_IGN_CORRECTION),
  DESC8_RAW(IDLE_LOAD),
  DESC8_RAW(TEST_OUTPUT),
  DESC8_RAW(O2_2),
  DESC8_RAW(BARO),
  CANIN_ALL_16,
  DESC8_RAW(TPS_ADC),
  DESC8_RAW(NEXT_ERROR),
  DESC16_RAW(INJ1_PW),
  DESC16_RAW(INJ2_PW),
  DESC16_RAW(INJ3_PW),
  DESC16_RAW(INJ4_PW),
  DESC8_RAW(STATUS3),
  DESC8_RAW(ENGINE_PROTECT_STATUS),
  DESC16_RAW(FUEL_LOAD),
  DESC16_RAW(IGN_LOAD),
  DESC16_RAW(DWELL),
  DESC8_RAW(CL_IDLE_TARGET),
  DESC16_RAW(MAP_DOT),
  DESC16_RAW(VVT1_ANGLE),
  DESC8_RAW(VVT1_TARGET_ANGLE),
  DESC8_RAW(VVT1_DUTY),
  DESC16_RAW(FLEX_BOOST_CORRECTION),
  DESC8_RAW(BARO_CORRECTION),
  DESC8_RAW(VE),
  DESC8_RAW(ASE_VALUE),
  DESC16_RAW(VSS),
  DESC8_RAW(GEAR),
  DESC8_RAW(FUEL_PRESSURE),
  DESC8_RAW(OIL_PRESSURE),
  DESC8_RAW(WMI_PW),
  DESC8_RAW(STATUS4),
  DESC16_RAW(VVT2_ANGLE),
  DESC8_RAW(VVT2_TARGET_ANGLE),
  DESC8_RAW(VVT2_DUTY),
  DESC8_RAW(PROG_IO_STATUS),
  DESC8(FUEL_TEMP, TEMP_OFFSET),
  DESC8_RAW(FUEL_TEMP_CORRECTION),
  DESC8_RAW(ADVANCE1),
  DESC8_RAW(ADVANCE2),
  DESC8_RAW(SD_CARD_STATUS),
  DESC16_RAW(EMAP),
  DESC8_RAW(FAN_DUTY),
  DESC8_RAW(AIR_CON_STATUS),
  DESC16_RAW(ACTUAL_DWELL),
  DESC8_RAW(STATUS5),
  DESC8_RAW(KNOCK_COUNT),
  DESC8_RAW(KNOCK_RETARD),
  DESC16_RAW(INJ5_PW),
  DESC16_RAW(INJ6_PW),
  DESC16_RAW(INJ7_PW),
  DESC16_RAW(INJ8_PW),
  DESC8_RAW(SYSTEM_TEMP),
};

bool is2ByteEntry(uint8_t logIndex)
{
  if (logIndex<_countof(primaryLogDescriptors)-1U)
  {
    auto desc = copyObject_P(primaryLogDescriptors + logIndex); 
    auto descNext = copyObject_P(primaryLogDescriptors + logIndex + 1U); 
    return (desc.logIndex==descNext.logIndex)
        && !desc.isHighByte
        && descNext.isHighByte;
  }

  return false;
}

static uint8_t runDescriptorP(const statuses &current, const LogDescriptor *pDesc)
{
  auto desc = copyObject_P(pDesc); 
  int16_t scaled = applyTransform(getMultiByteTSLogEntry(current, desc.logIndex), (LogTransform)desc.transform);
  return desc.isHighByte ? highByte(scaled) : lowByte(scaled);
}

byte getPrimaryTSLogEntry(const statuses &current, uint8_t logIndex)
{
  if (logIndex<_countof(primaryLogDescriptors))
  {
    return runDescriptorP(current, primaryLogDescriptors + logIndex);
  }
  return 0;
}

// This **must** be kept in the same order as the INI file - it's
// indexed by the output channel index
static const LogDescriptor secondaryDescriptors[TS_SECONDARY_LOG_COUNT] PROGMEM = {
  DESC8_RAW(SECL),
  DESC8_RAW(STATUS1),
  DESC8_RAW(ENGINE_STATUS),
  DESC8(DWELL, DIV_100),
  DESC16_RAW(MAP),
  DESC8(IAT, TEMP_OFFSET),
  DESC8(COOLANT, TEMP_OFFSET),
  DESC8_RAW(BAT_CORRECTION),
  DESC8_RAW(BATTERY10),
  DESC8_RAW(O2),
  DESC8_RAW(EGO_CORRECTION),
  DESC8_RAW(IAT_CORRECTION),
  DESC8_RAW(WUE_CORRECTION),
  DESC16_RAW(RPM),
  DESC8_RAW(AE_AMOUNT),
  DESC8_RAW(CORRECTIONS),
  DESC8_RAW(VE),
  DESC8_RAW(AFR_TARGET),
  DESC16_RAW(INJ1_PW),
  DESC8(TPS_DOT, DIV_10),
  DESC8_RAW(ADVANCE),
  DESC8_RAW(TPS),
  DESC16_RAW(LOOPS_PER_SECOND),
  DESC16_RAW(FREE_RAM),
  DESC8(BOOST_TARGET, SHR_1),
  DESC8(BOOST_DUTY, DIV_100),
  DESC8_RAW(STATUS2),
  DESC16_RAW(RPM_DOT),
  DESC8_RAW(ETHANOL_PCT),
  DESC8_RAW(FLEX_CORRECTION),
  DESC8_RAW(FLEX_IGN_CORRECTION),
  DESC8_RAW(IDLE_LOAD),
  DESC8_RAW(TEST_OUTPUT),
  DESC8_RAW(O2_2),
  DESC8_RAW(BARO),
  CANIN_ALL_16,
  DESC8_RAW(TPS_ADC),
  DESC8_RAW(NEXT_ERROR),
  DESC8_RAW(LAUNCH_CORRECTION),
  DESC16_RAW(INJ2_PW),
  DESC16_RAW(INJ3_PW),
  DESC16_RAW(INJ4_PW),
  DESC8_RAW(STATUS3),
  DESC8_RAW(ENGINE_PROTECT_STATUS),
  DESC16_RAW(FUEL_LOAD),
  DESC16_RAW(IGN_LOAD),
  DESC16_RAW(INJ_ANGLE),
  DESC8_RAW(IDLE_LOAD), // Same as byte 37, see #1784
  DESC8_RAW(CL_IDLE_TARGET),
  DESC8(MAP_DOT, DIV_10),
  DESC8(VVT1_ANGLE, SIGNED_BYTE),
  DESC8_RAW(VVT1_TARGET_ANGLE),
  DESC8_RAW(VVT1_DUTY),
  DESC16_RAW(FLEX_BOOST_CORRECTION),
  DESC8_RAW(BARO_CORRECTION),
  DESC8_RAW(ASE_VALUE),
  DESC16_RAW(VSS),
  DESC8_RAW(GEAR),
  DESC8_RAW(FUEL_PRESSURE),
  DESC8_RAW(OIL_PRESSURE),
  DESC8_RAW(WMI_PW),
  DESC8_RAW(STATUS4),
  DESC8(VVT2_ANGLE, SIGNED_BYTE),
  DESC8_RAW(VVT2_TARGET_ANGLE),
  DESC8_RAW(VVT2_DUTY),
  DESC8_RAW(PROG_IO_STATUS),
  DESC8(FUEL_TEMP, TEMP_OFFSET),
  DESC8_RAW(FUEL_TEMP_CORRECTION),
  DESC8_RAW(VE1),
  DESC8_RAW(VE2),
  DESC8_RAW(ADVANCE1),
  DESC8_RAW(ADVANCE2),
  DESC8_RAW(NITROUS_STATUS),
  DESC8_RAW(SD_CARD_STATUS),
  DESC16_RAW(EMAP),
  DESC8_RAW(FAN_DUTY),
  DESC8_RAW(AIR_CON_STATUS),
};

byte getSecondaryTSLogEntry(const statuses &current, uint8_t logIndex)
{
  if (logIndex<_countof(secondaryDescriptors))
  {
    return runDescriptorP(current, secondaryDescriptors + logIndex);
  }
  return 0;
}
