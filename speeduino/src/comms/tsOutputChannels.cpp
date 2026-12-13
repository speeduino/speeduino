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

  switch(logIndex)
  {
    case 8: statusValue = getMultiByteTSLogEntry(current, LogIndex::BATTERY10) / 10.0f; break; //battery voltage
    case 9: statusValue = getMultiByteTSLogEntry(current, LogIndex::O2) / 10.0f; break;
    case 18: statusValue = getMultiByteTSLogEntry(current, LogIndex::AFR_TARGET) / 10.0f; break;
    case 21: statusValue = getMultiByteTSLogEntry(current, LogIndex::TPS) / 2.0f; break; // TPS (0% to 100% = 0 to 200)
    case 33: statusValue = getMultiByteTSLogEntry(current, LogIndex::O2_2) / 10.0f; break; //O2
    case 53: statusValue = getMultiByteTSLogEntry(current, LogIndex::INJ1_PW) / 1000.0f; break; //Pulsewidth 1 Have to convert from uS to mS.
    case 54: statusValue = getMultiByteTSLogEntry(current, LogIndex::INJ2_PW) / 1000.0f; break; //Pulsewidth 2 Have to convert from uS to mS.
    case 55: statusValue = getMultiByteTSLogEntry(current, LogIndex::INJ3_PW) / 1000.0f; break; //Pulsewidth 3 Have to convert from uS to mS.
    case 56: statusValue = getMultiByteTSLogEntry(current, LogIndex::INJ4_PW) / 1000.0f; break; //Pulsewidth 4 Have to convert from uS to mS.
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

// This **must** be kept in the same order as the INI file - it's
// indexed by the output channel index
static const LogDescriptor primaryLogDescriptors[TS_PRIMARY_OUTPUT_CHANNELS] PROGMEM = {
  { LogIndex::SECL,                false, (uint8_t)LogTransform::RAW },
  { LogIndex::STATUS1,             false, (uint8_t)LogTransform::RAW },
  { LogIndex::ENGINE_STATUS,       false, (uint8_t)LogTransform::RAW },
  { LogIndex::SYNC_LOSS_COUNTER,   false, (uint8_t)LogTransform::RAW },
  { LogIndex::MAP,                 false, (uint8_t)LogTransform::RAW },
  { LogIndex::MAP,                 true,  (uint8_t)LogTransform::RAW },
  { LogIndex::IAT,                 false, (uint8_t)LogTransform::TEMP_OFFSET },
  { LogIndex::COOLANT,             false, (uint8_t)LogTransform::TEMP_OFFSET },
  { LogIndex::BAT_CORRECTION,      false, (uint8_t)LogTransform::RAW },
  { LogIndex::BATTERY10,           false, (uint8_t)LogTransform::RAW },
  { LogIndex::O2,                  false, (uint8_t)LogTransform::RAW },
  { LogIndex::EGO_CORRECTION,      false, (uint8_t)LogTransform::RAW },
  { LogIndex::IAT_CORRECTION,      false, (uint8_t)LogTransform::RAW },
  { LogIndex::WUE_CORRECTION,      false, (uint8_t)LogTransform::RAW },
  { LogIndex::RPM,                 false, (uint8_t)LogTransform::RAW },
  { LogIndex::RPM,                 true,  (uint8_t)LogTransform::RAW },
  { LogIndex::AE_AMOUNT,           false, (uint8_t)LogTransform::SHR_1 },
  { LogIndex::CORRECTIONS,         false, (uint8_t)LogTransform::RAW },
  { LogIndex::CORRECTIONS,         true,  (uint8_t)LogTransform::RAW },
  { LogIndex::VE1,                 false, (uint8_t)LogTransform::RAW },
  { LogIndex::VE2,                 false, (uint8_t)LogTransform::RAW },
  { LogIndex::AFR_TARGET,          false, (uint8_t)LogTransform::RAW },
  { LogIndex::TPS_DOT,             false, (uint8_t)LogTransform::RAW },
  { LogIndex::TPS_DOT,             true,  (uint8_t)LogTransform::RAW },
  { LogIndex::ADVANCE,             false, (uint8_t)LogTransform::RAW },
  { LogIndex::TPS,                 false, (uint8_t)LogTransform::RAW },
  { LogIndex::LOOPS_PER_SECOND,    false, (uint8_t)LogTransform::RAW },
  { LogIndex::LOOPS_PER_SECOND,    true,  (uint8_t)LogTransform::RAW },
  { LogIndex::FREE_RAM,            false, (uint8_t)LogTransform::RAW },
  { LogIndex::FREE_RAM,            true,  (uint8_t)LogTransform::RAW },
  { LogIndex::BOOST_TARGET,        false, (uint8_t)LogTransform::SHR_1 },
  { LogIndex::BOOST_DUTY,          false, (uint8_t)LogTransform::DIV_100 },
  { LogIndex::STATUS2,             false, (uint8_t)LogTransform::RAW },
  { LogIndex::RPM_DOT,             false, (uint8_t)LogTransform::RAW },
  { LogIndex::RPM_DOT,             true,  (uint8_t)LogTransform::RAW },
  { LogIndex::ETHANOL_PCT,         false, (uint8_t)LogTransform::RAW },
  { LogIndex::FLEX_CORRECTION,     false, (uint8_t)LogTransform::RAW },
  { LogIndex::FLEX_IGN_CORRECTION, false, (uint8_t)LogTransform::RAW },
  { LogIndex::IDLE_LOAD,           false, (uint8_t)LogTransform::RAW },
  { LogIndex::TEST_OUTPUT,         false, (uint8_t)LogTransform::RAW },
  { LogIndex::O2_2,                false, (uint8_t)LogTransform::RAW },
  { LogIndex::BARO,                false, (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_0,             false, (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_0,             true,  (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_1,             false, (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_1,             true,  (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_2,             false, (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_2,             true,  (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_3,             false, (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_3,             true,  (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_4,             false, (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_4,             true,  (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_5,             false, (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_5,             true,  (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_6,             false, (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_6,             true,  (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_7,             false, (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_7,             true,  (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_8,             false, (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_8,             true,  (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_9,             false, (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_9,             true,  (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_10,            false, (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_10,            true,  (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_11,            false, (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_11,            true,  (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_12,            false, (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_12,            true,  (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_13,            false, (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_13,            true,  (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_14,            false, (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_14,            true,  (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_15,            false, (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_15,            true,  (uint8_t)LogTransform::RAW },
  { LogIndex::TPS_ADC,             false, (uint8_t)LogTransform::RAW },
  { LogIndex::NEXT_ERROR,          false, (uint8_t)LogTransform::RAW },
  { LogIndex::INJ1_PW,             false, (uint8_t)LogTransform::RAW },
  { LogIndex::INJ1_PW,             true,  (uint8_t)LogTransform::RAW },
  { LogIndex::INJ2_PW,             false, (uint8_t)LogTransform::RAW },
  { LogIndex::INJ2_PW,             true,  (uint8_t)LogTransform::RAW },
  { LogIndex::INJ3_PW,             false, (uint8_t)LogTransform::RAW },
  { LogIndex::INJ3_PW,             true,  (uint8_t)LogTransform::RAW },
  { LogIndex::INJ4_PW,             false, (uint8_t)LogTransform::RAW },
  { LogIndex::INJ4_PW,             true,  (uint8_t)LogTransform::RAW },
  { LogIndex::STATUS3,             false, (uint8_t)LogTransform::RAW },
  { LogIndex::ENGINE_PROTECT_STATUS, false, (uint8_t)LogTransform::RAW },
  { LogIndex::FUEL_LOAD,           false, (uint8_t)LogTransform::RAW },
  { LogIndex::FUEL_LOAD,           true,  (uint8_t)LogTransform::RAW },
  { LogIndex::IGN_LOAD,            false, (uint8_t)LogTransform::RAW },
  { LogIndex::IGN_LOAD,            true,  (uint8_t)LogTransform::RAW },
  { LogIndex::DWELL,               false, (uint8_t)LogTransform::RAW },
  { LogIndex::DWELL,               true,  (uint8_t)LogTransform::RAW },
  { LogIndex::CL_IDLE_TARGET,      false, (uint8_t)LogTransform::RAW },
  { LogIndex::MAP_DOT,             false, (uint8_t)LogTransform::RAW },
  { LogIndex::MAP_DOT,             true,  (uint8_t)LogTransform::RAW },
  { LogIndex::VVT1_ANGLE,          false, (uint8_t)LogTransform::RAW },
  { LogIndex::VVT1_ANGLE,          true,  (uint8_t)LogTransform::RAW },
  { LogIndex::VVT1_TARGET_ANGLE,   false, (uint8_t)LogTransform::RAW },
  { LogIndex::VVT1_DUTY,           false, (uint8_t)LogTransform::RAW },
  { LogIndex::FLEX_BOOST_CORRECTION, false, (uint8_t)LogTransform::RAW },
  { LogIndex::FLEX_BOOST_CORRECTION, true,  (uint8_t)LogTransform::RAW },
  { LogIndex::BARO_CORRECTION,     false, (uint8_t)LogTransform::RAW },
  { LogIndex::VE,                  false, (uint8_t)LogTransform::RAW },
  { LogIndex::ASE_VALUE,           false, (uint8_t)LogTransform::RAW },
  { LogIndex::VSS,                 false, (uint8_t)LogTransform::RAW },
  { LogIndex::VSS,                 true,  (uint8_t)LogTransform::RAW },
  { LogIndex::GEAR,                false, (uint8_t)LogTransform::RAW },
  { LogIndex::FUEL_PRESSURE,       false, (uint8_t)LogTransform::RAW },
  { LogIndex::OIL_PRESSURE,        false, (uint8_t)LogTransform::RAW },
  { LogIndex::WMI_PW,              false, (uint8_t)LogTransform::RAW },
  { LogIndex::STATUS4,             false, (uint8_t)LogTransform::RAW },
  { LogIndex::VVT2_ANGLE,          false, (uint8_t)LogTransform::RAW },
  { LogIndex::VVT2_ANGLE,          true,  (uint8_t)LogTransform::RAW },
  { LogIndex::VVT2_TARGET_ANGLE,   false, (uint8_t)LogTransform::RAW },
  { LogIndex::VVT2_DUTY,           false, (uint8_t)LogTransform::RAW },
  { LogIndex::PROG_IO_STATUS,      false, (uint8_t)LogTransform::RAW },
  { LogIndex::FUEL_TEMP,           false, (uint8_t)LogTransform::TEMP_OFFSET },
  { LogIndex::FUEL_TEMP_CORRECTION, false, (uint8_t)LogTransform::RAW },
  { LogIndex::ADVANCE1,            false, (uint8_t)LogTransform::RAW },
  { LogIndex::ADVANCE2,            false, (uint8_t)LogTransform::RAW },
  { LogIndex::SD_CARD_STATUS,      false, (uint8_t)LogTransform::RAW },
  { LogIndex::EMAP,                false, (uint8_t)LogTransform::RAW },
  { LogIndex::EMAP,                true,  (uint8_t)LogTransform::RAW },
  { LogIndex::FAN_DUTY,            false, (uint8_t)LogTransform::RAW },
  { LogIndex::AIR_CON_STATUS,      false, (uint8_t)LogTransform::RAW },
  { LogIndex::ACTUAL_DWELL,        false, (uint8_t)LogTransform::RAW },
  { LogIndex::ACTUAL_DWELL,        true,  (uint8_t)LogTransform::RAW },
  { LogIndex::STATUS5,             false, (uint8_t)LogTransform::RAW },
  { LogIndex::KNOCK_COUNT,         false, (uint8_t)LogTransform::RAW },
  { LogIndex::KNOCK_RETARD,        false, (uint8_t)LogTransform::RAW },
  { LogIndex::INJ5_PW,             false, (uint8_t)LogTransform::RAW },
  { LogIndex::INJ5_PW,             true,  (uint8_t)LogTransform::RAW },
  { LogIndex::INJ6_PW,             false, (uint8_t)LogTransform::RAW },
  { LogIndex::INJ6_PW,             true,  (uint8_t)LogTransform::RAW },
  { LogIndex::INJ7_PW,             false, (uint8_t)LogTransform::RAW },
  { LogIndex::INJ7_PW,             true,  (uint8_t)LogTransform::RAW },
  { LogIndex::INJ8_PW,             false, (uint8_t)LogTransform::RAW },
  { LogIndex::INJ8_PW,             true,  (uint8_t)LogTransform::RAW },
  { LogIndex::SYSTEM_TEMP,         false, (uint8_t)LogTransform::RAW },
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
  { LogIndex::SECL,                false, (uint8_t)LogTransform::RAW },
  { LogIndex::STATUS1,             false, (uint8_t)LogTransform::RAW },
  { LogIndex::ENGINE_STATUS,       false, (uint8_t)LogTransform::RAW },
  { LogIndex::DWELL,               false, (uint8_t)LogTransform::DIV_100 },
  { LogIndex::MAP,                 false, (uint8_t)LogTransform::RAW },
  { LogIndex::MAP,                 true,  (uint8_t)LogTransform::RAW },
  { LogIndex::IAT,                 false, (uint8_t)LogTransform::TEMP_OFFSET },
  { LogIndex::COOLANT,             false, (uint8_t)LogTransform::TEMP_OFFSET },
  { LogIndex::BAT_CORRECTION,      false, (uint8_t)LogTransform::RAW },
  { LogIndex::BATTERY10,           false, (uint8_t)LogTransform::RAW },
  { LogIndex::O2,                  false, (uint8_t)LogTransform::RAW },
  { LogIndex::EGO_CORRECTION,      false, (uint8_t)LogTransform::RAW },
  { LogIndex::IAT_CORRECTION,      false, (uint8_t)LogTransform::RAW },
  { LogIndex::WUE_CORRECTION,      false, (uint8_t)LogTransform::RAW },
  { LogIndex::RPM,                 false, (uint8_t)LogTransform::RAW },
  { LogIndex::RPM,                 true,  (uint8_t)LogTransform::RAW },
  { LogIndex::AE_AMOUNT,           false, (uint8_t)LogTransform::RAW },
  { LogIndex::CORRECTIONS,         false, (uint8_t)LogTransform::RAW },
  { LogIndex::VE,                  false, (uint8_t)LogTransform::RAW },
  { LogIndex::AFR_TARGET,          false, (uint8_t)LogTransform::RAW },
  { LogIndex::INJ1_PW,             false, (uint8_t)LogTransform::RAW },
  { LogIndex::INJ1_PW,             true,  (uint8_t)LogTransform::RAW },
  { LogIndex::TPS_DOT,             false, (uint8_t)LogTransform::DIV_10 },
  { LogIndex::ADVANCE,             false, (uint8_t)LogTransform::RAW },
  { LogIndex::TPS,                 false, (uint8_t)LogTransform::RAW },
  { LogIndex::LOOPS_PER_SECOND,    false, (uint8_t)LogTransform::RAW },
  { LogIndex::LOOPS_PER_SECOND,    true,  (uint8_t)LogTransform::RAW },
  { LogIndex::FREE_RAM,            false, (uint8_t)LogTransform::RAW },
  { LogIndex::FREE_RAM,            true,  (uint8_t)LogTransform::RAW },
  { LogIndex::BOOST_TARGET,        false, (uint8_t)LogTransform::SHR_1 },
  { LogIndex::BOOST_DUTY,          false, (uint8_t)LogTransform::DIV_100 },
  { LogIndex::STATUS2,             false, (uint8_t)LogTransform::RAW },
  { LogIndex::RPM_DOT,             false, (uint8_t)LogTransform::RAW },
  { LogIndex::RPM_DOT,             true,  (uint8_t)LogTransform::RAW },
  { LogIndex::ETHANOL_PCT,         false, (uint8_t)LogTransform::RAW },
  { LogIndex::FLEX_CORRECTION,     false, (uint8_t)LogTransform::RAW },
  { LogIndex::FLEX_IGN_CORRECTION, false, (uint8_t)LogTransform::RAW },
  { LogIndex::IDLE_LOAD,           false, (uint8_t)LogTransform::RAW },
  { LogIndex::TEST_OUTPUT,         false, (uint8_t)LogTransform::RAW },
  { LogIndex::O2_2,                false, (uint8_t)LogTransform::RAW },
  { LogIndex::BARO,                false, (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_0,             false, (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_0,             true,  (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_1,             false, (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_1,             true,  (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_2,             false, (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_2,             true,  (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_3,             false, (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_3,             true,  (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_4,             false, (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_4,             true,  (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_5,             false, (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_5,             true,  (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_6,             false, (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_6,             true,  (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_7,             false, (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_7,             true,  (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_8,             false, (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_8,             true,  (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_9,             false, (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_9,             true,  (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_10,            false, (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_10,            true,  (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_11,            false, (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_11,            true,  (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_12,            false, (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_12,            true,  (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_13,            false, (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_13,            true,  (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_14,            false, (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_14,            true,  (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_15,            false, (uint8_t)LogTransform::RAW },
  { LogIndex::CANIN_15,            true,  (uint8_t)LogTransform::RAW },
  { LogIndex::TPS_ADC,             false, (uint8_t)LogTransform::RAW },
  { LogIndex::NEXT_ERROR,          false, (uint8_t)LogTransform::RAW },
  { LogIndex::LAUNCH_CORRECTION,   false, (uint8_t)LogTransform::RAW },
  { LogIndex::INJ2_PW,             false, (uint8_t)LogTransform::RAW },
  { LogIndex::INJ2_PW,             true,  (uint8_t)LogTransform::RAW },
  { LogIndex::INJ3_PW,             false, (uint8_t)LogTransform::RAW },
  { LogIndex::INJ3_PW,             true,  (uint8_t)LogTransform::RAW },
  { LogIndex::INJ4_PW,             false, (uint8_t)LogTransform::RAW },
  { LogIndex::INJ4_PW,             true,  (uint8_t)LogTransform::RAW },
  { LogIndex::STATUS3,             false, (uint8_t)LogTransform::RAW },
  { LogIndex::ENGINE_PROTECT_STATUS, false, (uint8_t)LogTransform::RAW },
  { LogIndex::FUEL_LOAD,           false, (uint8_t)LogTransform::RAW },
  { LogIndex::FUEL_LOAD,           true,  (uint8_t)LogTransform::RAW },
  { LogIndex::IGN_LOAD,            false, (uint8_t)LogTransform::RAW },
  { LogIndex::IGN_LOAD,            true,  (uint8_t)LogTransform::RAW },
  { LogIndex::INJ_ANGLE,           false, (uint8_t)LogTransform::RAW },
  { LogIndex::INJ_ANGLE,           true,  (uint8_t)LogTransform::RAW },
  { LogIndex::IDLE_LOAD,           false, (uint8_t)LogTransform::RAW }, // Same as byte 37, see #1784
  { LogIndex::CL_IDLE_TARGET,      false, (uint8_t)LogTransform::RAW },
  { LogIndex::MAP_DOT,             false, (uint8_t)LogTransform::DIV_10 },
  { LogIndex::VVT1_ANGLE,          false, (uint8_t)LogTransform::SIGNED_BYTE },
  { LogIndex::VVT1_TARGET_ANGLE,   false, (uint8_t)LogTransform::RAW },
  { LogIndex::VVT1_DUTY,           false, (uint8_t)LogTransform::RAW },
  { LogIndex::FLEX_BOOST_CORRECTION, false, (uint8_t)LogTransform::RAW },
  { LogIndex::FLEX_BOOST_CORRECTION, true,  (uint8_t)LogTransform::RAW },
  { LogIndex::BARO_CORRECTION,     false, (uint8_t)LogTransform::RAW },
  { LogIndex::ASE_VALUE,           false, (uint8_t)LogTransform::RAW },
  { LogIndex::VSS,                 false, (uint8_t)LogTransform::RAW },
  { LogIndex::VSS,                 true,  (uint8_t)LogTransform::RAW },
  { LogIndex::GEAR,                false, (uint8_t)LogTransform::RAW },
  { LogIndex::FUEL_PRESSURE,       false, (uint8_t)LogTransform::RAW },
  { LogIndex::OIL_PRESSURE,        false, (uint8_t)LogTransform::RAW },
  { LogIndex::WMI_PW,              false, (uint8_t)LogTransform::RAW },
  { LogIndex::STATUS4,             false, (uint8_t)LogTransform::RAW },
  { LogIndex::VVT2_ANGLE,          false, (uint8_t)LogTransform::SIGNED_BYTE },
  { LogIndex::VVT2_TARGET_ANGLE,   false, (uint8_t)LogTransform::RAW },
  { LogIndex::VVT2_DUTY,           false, (uint8_t)LogTransform::RAW },
  { LogIndex::PROG_IO_STATUS,      false, (uint8_t)LogTransform::RAW },
  { LogIndex::FUEL_TEMP,           false, (uint8_t)LogTransform::TEMP_OFFSET },
  { LogIndex::FUEL_TEMP_CORRECTION, false, (uint8_t)LogTransform::RAW },
  { LogIndex::VE1,                 false, (uint8_t)LogTransform::RAW },
  { LogIndex::VE2,                 false, (uint8_t)LogTransform::RAW },
  { LogIndex::ADVANCE1,            false, (uint8_t)LogTransform::RAW },
  { LogIndex::ADVANCE2,            false, (uint8_t)LogTransform::RAW },
  { LogIndex::NITROUS_STATUS,      false, (uint8_t)LogTransform::RAW },
  { LogIndex::SD_CARD_STATUS,      false, (uint8_t)LogTransform::RAW },
  { LogIndex::EMAP,                false, (uint8_t)LogTransform::RAW },
  { LogIndex::EMAP,                true,  (uint8_t)LogTransform::RAW },
  { LogIndex::FAN_DUTY,            false, (uint8_t)LogTransform::RAW },
  { LogIndex::AIR_CON_STATUS,      false, (uint8_t)LogTransform::RAW },
};

byte getSecondaryTSLogEntry(const statuses &current, uint8_t logIndex)
{
  if (logIndex<_countof(secondaryDescriptors))
  {
    return runDescriptorP(current, secondaryDescriptors + logIndex);
  }
  return 0;
}
