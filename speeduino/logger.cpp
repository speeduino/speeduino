#include "globals.h"
#include "logger.h"
#include "decoders.h"
#include "init.h"
#include "maths.h"
#include "preprocessor.h"
#include "units.h"
#include "src/hal/board_definition.h" 
#include "decoder_init.h"
#include "scheduledIO_inj.h"
#include "src/controllers/reset/resetControl.h"
#include "scheduler_fuel_controller.h"
#include "src/controllers/progammableIO/programmableIOControl.h"

static byte setStatusBit(byte status, uint8_t index, bool bit)
{
  BIT_WRITE(status, index, bit);
  return status;
}

// Templated recursion terminates here
static inline byte setStatusBits(byte status, bool (&bits)[1]) noexcept
{
  return setStatusBit(status, 0U, bits[0U]);
}

template <uint8_t N>
static inline byte setStatusBits(byte status, bool (&bits)[N]) noexcept
{
  using shorter_t = bool(&)[N-1U];
  // Recurse 
  return setStatusBits(
    setStatusBit(status, N-1U, bits[N-1U]), 
    (shorter_t)bits);
}

static byte buildStatus1(const statuses &current)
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
  return setStatusBits(0U, bits);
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
  return setStatusBits(0U, bits);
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
  byte status3 = setStatusBits(0U, bits);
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
  return setStatusBits(0U, bits);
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
  return setStatusBits(0U, bits);
}

byte buildEngineStatus(const statuses &current)
{
  bool bits[] = {
    current.rotationStatus==EngineRotationStatus::Running,
    current.rotationStatus==EngineRotationStatus::Cranking,
    current.aseIsActive,
    current.wueIsActive,
    current.isAcceleratingTPS,
    current.isDeceleratingTPS,
  };
  return setStatusBits(0U, bits);
}

static byte buildTestOutput(const statuses &current)
{
  bool bits[] = {
    current.isTestModeActive,
  };
  return setStatusBits(0, bits);
}

byte buildSdCardStatus(const statuses &current)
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
  return setStatusBits(0, bits);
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
  return setStatusBits(0, bits);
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
  return setStatusBits(0, bits);
}

/** 
 * Returns a numbered byte-field (partial field in case of multi-byte fields) from "current status" structure in the format expected by TunerStudio
 * Notes on fields:
 * - Numbered field will be fields from @ref currentStatus, but not at all in the internal order of strct (e.g. field RPM value, number 14 will be
 *   2nd field in struct)
 * - The fields stored in multi-byte types will be accessed lowbyte and highbyte separately (e.g. PW1 will be broken into numbered byte-fields 75,76)
 * - Values have the value offsets and shifts expected by TunerStudio. They will not all be a 'human readable value'
 * @param byteNum - byte-Field number. This is not the entry number (As some entries have multiple byets), but the byte number that is needed
 * @return Field value in 1 byte size struct fields or 1 byte partial value (chunk) on multibyte fields.
 */
TESTABLE_STATIC byte getTSLogEntry(const statuses &current, uint16_t byteNum)
{
  byte statusValue = 0;

  switch(byteNum)
  {
    case 0: statusValue = current.secl; break; //secl is simply a counter that increments each second. Used to track unexpected resets (Which will reset this count to 0)
    case 1: statusValue = buildStatus1(current); break; //status1 Bitfield
    case 2: statusValue = buildEngineStatus(current); break; //Engine Status Bitfield
    case 3: statusValue = current.syncLossCounter; break;
    case 4: statusValue = lowByte(current.MAP); break; //2 bytes for MAP
    case 5: statusValue = highByte(current.MAP); break;
    case 6: statusValue = temperatureAddOffset(current.IAT); break; //mat
    case 7: statusValue = temperatureAddOffset(current.coolant); break; //Coolant ADC
    case 8: statusValue = current.batCorrection; break; //Battery voltage correction (%)
    case 9: statusValue = current.battery10; break; //battery voltage
    case 10: statusValue = current.O2; break; //O2
    case 11: statusValue = current.egoCorrection; break; //Exhaust gas correction (%)
    case 12: statusValue = current.iatCorrection; break; //Air temperature Correction (%)
    case 13: statusValue = current.wueCorrection; break; //Warmup enrichment (%)
    case 14: statusValue = lowByte(current.RPM); break; //rpm HB
    case 15: statusValue = highByte(current.RPM); break; //rpm LB
    case 16: statusValue = lowByte(current.AEamount >> 1U); break; //TPS acceleration enrichment (%) divided by 2 (Can exceed 255)
    case 17: statusValue = lowByte(current.corrections); break; //Total GammaE (%)
    case 18: statusValue = highByte(current.corrections); break; //Total GammaE (%)
    case 19: statusValue = current.VE1; break; //VE 1 (%)
    case 20: statusValue = current.VE2; break; //VE 2 (%)
    case 21: statusValue = current.afrTarget; break;
    case 22: statusValue = lowByte(current.tpsDOT); break; //TPS DOT
    case 23: statusValue = highByte(current.tpsDOT); break; //TPS DOT
    case 24: statusValue = current.advance; break;
    case 25: statusValue = current.TPS; break; // TPS (0% to 100%)
    
    case 26: 
      statusValue = lowByte(current.loopsPerSecond); 
      break;
    case 27: 
      statusValue = highByte(current.loopsPerSecond); 
      break;
    
    case 28: statusValue = lowByte(freeRam()); break; 
    case 29: statusValue = highByte(freeRam()); break;

    case 30: statusValue = lowByte(current.boostTarget >> 1U); break; //Divide boost target by 2 to fit in a byte
    case 31: statusValue = lowByte(div100(current.boostDuty)); break;
    case 32: statusValue = buildStatus2(current); break; //Spark related bitfield

    //rpmDOT must be sent as a signed integer
    case 33: statusValue = lowByte(current.rpmDOT); break;
    case 34: statusValue = highByte(current.rpmDOT); break;

    case 35: statusValue = current.ethanolPct; break; //Flex sensor value (or 0 if not used)
    case 36: statusValue = current.flexCorrection; break; //Flex fuel correction (% above or below 100)
    case 37: statusValue = current.flexIgnCorrection; break; //Ignition correction (Increased degrees of advance) for flex fuel

    case 38: statusValue = current.idleLoad; break;
    case 39: statusValue = buildTestOutput(current); break;

    case 40: statusValue = current.O2_2; break; //O2
    case 41: statusValue = current.baro; break; //Barometer value

    case 42: statusValue = lowByte(current.canin[0]); break;
    case 43: statusValue = highByte(current.canin[0]); break;
    case 44: statusValue = lowByte(current.canin[1]); break;
    case 45: statusValue = highByte(current.canin[1]); break;
    case 46: statusValue = lowByte(current.canin[2]); break;
    case 47: statusValue = highByte(current.canin[2]); break;
    case 48: statusValue = lowByte(current.canin[3]); break;
    case 49: statusValue = highByte(current.canin[3]); break;
    case 50: statusValue = lowByte(current.canin[4]); break;
    case 51: statusValue = highByte(current.canin[4]); break;
    case 52: statusValue = lowByte(current.canin[5]); break;
    case 53: statusValue = highByte(current.canin[5]); break;
    case 54: statusValue = lowByte(current.canin[6]); break;
    case 55: statusValue = highByte(current.canin[6]); break;
    case 56: statusValue = lowByte(current.canin[7]); break;
    case 57: statusValue = highByte(current.canin[7]); break;
    case 58: statusValue = lowByte(current.canin[8]); break;
    case 59: statusValue = highByte(current.canin[8]); break;
    case 60: statusValue = lowByte(current.canin[9]); break;
    case 61: statusValue = highByte(current.canin[9]); break;
    case 62: statusValue = lowByte(current.canin[10]); break;
    case 63: statusValue = highByte(current.canin[10]); break;
    case 64: statusValue = lowByte(current.canin[11]); break;
    case 65: statusValue = highByte(current.canin[11]); break;
    case 66: statusValue = lowByte(current.canin[12]); break;
    case 67: statusValue = highByte(current.canin[12]); break;
    case 68: statusValue = lowByte(current.canin[13]); break;
    case 69: statusValue = highByte(current.canin[13]); break;
    case 70: statusValue = lowByte(current.canin[14]); break;
    case 71: statusValue = highByte(current.canin[14]); break;
    case 72: statusValue = lowByte(current.canin[15]); break;
    case 73: statusValue = highByte(current.canin[15]); break;

    case 74: statusValue = current.tpsADC; break;
    case 75: statusValue = 0U /*getNextError()*/; break;

    case 76: statusValue = lowByte(fuelSchedule1.pw); break;
    case 77: statusValue = highByte(fuelSchedule1.pw); break;
#if (INJ_CHANNELS >= 2)
    case 78: statusValue = lowByte(fuelSchedule2.pw); break;
    case 79: statusValue = highByte(fuelSchedule2.pw); break;
#endif
#if (INJ_CHANNELS >= 3)
    case 80: statusValue = lowByte(fuelSchedule3.pw); break;
    case 81: statusValue = highByte(fuelSchedule3.pw); break;
#endif
#if (INJ_CHANNELS >= 4)
    case 82: statusValue = lowByte(fuelSchedule4.pw); break;
    case 83: statusValue = highByte(fuelSchedule4.pw); break;
#endif

    case 84: statusValue = buildStatus3(current); break;
    case 85: statusValue = buildEngineProtectStatus(current); break;
    case 86: statusValue = lowByte(current.fuelLoad); break;
    case 87: statusValue = highByte(current.fuelLoad); break;
    case 88: statusValue = lowByte(current.ignLoad); break;
    case 89: statusValue = highByte(current.ignLoad); break;
    case 90: statusValue = lowByte(current.dwell); break;
    case 91: statusValue = highByte(current.dwell); break;
    case 92: statusValue = current.CLIdleTarget; break;
    case 93: statusValue = lowByte(current.mapDOT); break;
    case 94: statusValue = highByte(current.mapDOT); break;
    case 95: statusValue = lowByte(current.vvt1.angle); break; //2 bytes for vvt1.angle
    case 96: statusValue = highByte(current.vvt1.angle); break;
    case 97: statusValue = current.vvt1.targetAngle; break;
    case 98: statusValue = current.vvt1.duty; break;
    case 99: statusValue = lowByte(current.flexBoostCorrection); break;
    case 100: statusValue = highByte(current.flexBoostCorrection); break;
    case 101: statusValue = current.baroCorrection; break;
    case 102: statusValue = current.VE; break; //Current VE (%). Can be equal to VE1 or VE2 or a calculated value from both of them
    case 103: statusValue = current.ASEValue; break; //Current ASE (%)
    case 104: statusValue = lowByte(current.vss); break;
    case 105: statusValue = highByte(current.vss); break;
    case 106: statusValue = current.gear; break;
    case 107: statusValue = current.fuelPressure; break;
    case 108: statusValue = current.oilPressure; break;
    case 109: statusValue = current.wmiPW; break;
    case 110: statusValue = buildStatus4(current); break;
    case 111: statusValue = lowByte(current.vvt2.angle); break; //2 bytes for vvt2.angle
    case 112: statusValue = highByte(current.vvt2.angle); break;
    case 113: statusValue = current.vvt2.targetAngle; break;
    case 114: statusValue = current.vvt2.duty; break;
    case 115: statusValue = getProgrammableIOOutputStatus(); break;
    case 116: statusValue = temperatureAddOffset(current.fuelTemp); break; //Fuel temperature from flex sensor
    case 117: statusValue = current.fuelTempCorrection; break; //Fuel temperature Correction (%)
    case 118: statusValue = current.advance1; break; //advance 1 (%)
    case 119: statusValue = current.advance2; break; //advance 2 (%)
    case 120: statusValue = buildSdCardStatus(current); break; //SD card status
    case 121: statusValue = lowByte(current.EMAP); break; //2 bytes for EMAP
    case 122: statusValue = highByte(current.EMAP); break;
    case 123: statusValue = current.fanDuty; break;
    case 124: statusValue = buildAirConStatus(current); break;
    case 125: statusValue = lowByte(current.actualDwell); break;
    case 126: statusValue = highByte(current.actualDwell); break;
    case 127: statusValue = buildStatus5(current); break;
    case 128: statusValue = current.knockCount; break;
    case 129: statusValue = current.knockRetard; break;
#if INJ_CHANNELS >= 5
    case 130: statusValue = lowByte(fuelSchedule5.pw); break;
    case 131: statusValue = highByte(fuelSchedule5.pw); break;
#endif
#if INJ_CHANNELS >= 6
    case 132: statusValue = lowByte(fuelSchedule6.pw); break;
    case 133: statusValue = highByte(fuelSchedule6.pw); break;
#endif
#if INJ_CHANNELS >= 7
    case 134: statusValue = lowByte(fuelSchedule7.pw); break;
    case 135: statusValue = highByte(fuelSchedule7.pw); break;
#endif
#if INJ_CHANNELS >= 8
    case 136: statusValue = lowByte(fuelSchedule8.pw); break;
    case 137: statusValue = highByte(fuelSchedule8.pw); break;
#endif
    case 138: statusValue = current.systemTemp; break;
    default: statusValue = 0; // MISRA check
  }

  return statusValue;
}

// LCOV_EXCL_START
byte getTSLogEntry(uint16_t byteNum)
{
  return getTSLogEntry(currentStatus, byteNum);
}
// LCOV_EXCL_STOP

/** 
 * Similar to the @ref getTSLogEntry function, however this returns a full, unadjusted (ie human readable) log entry value.
 * See logger.h for the field names and order
 * @param logIndex - The log index required. Note that this is NOT the byte number, but the index in the log
 * @return Raw, unadjusted value of the log entry. No offset or multiply is applied like it is with the TS log
 */
TESTABLE_STATIC int16_t getReadableLogEntry(const statuses &current, uint16_t logIndex)
{
  int16_t statusValue = 0;

  switch(logIndex)
  {
    case 0: statusValue = current.secl; break; //secl is simply a counter that increments each second. Used to track unexpected resets (Which will reset this count to 0)
    case 1: statusValue = buildStatus1(current); break; //status1 Bitfield
    case 2: statusValue = buildEngineStatus(current); break; //Engine Status Bitfield
    case 3: statusValue = current.syncLossCounter; break;
    case 4: statusValue = current.MAP; break; //2 bytes for MAP
    case 5: statusValue = current.IAT; break; //mat
    case 6: statusValue = current.coolant; break; //Coolant ADC
    case 7: statusValue = current.batCorrection; break; //Battery voltage correction (%)
    case 8: statusValue = current.battery10; break; //battery voltage
    case 9: statusValue = current.O2; break; //O2
    case 10: statusValue = current.egoCorrection; break; //Exhaust gas correction (%)
    case 11: statusValue = current.iatCorrection; break; //Air temperature Correction (%)
    case 12: statusValue = current.wueCorrection; break; //Warmup enrichment (%)
    case 13: statusValue = current.RPM; break; //rpm HB
    case 14: statusValue = current.AEamount; break; //TPS acceleration enrichment (%)
    case 15: statusValue = current.corrections; break; //Total GammaE (%)
    case 16: statusValue = current.VE1; break; //VE 1 (%)
    case 17: statusValue = current.VE2; break; //VE 2 (%)
    case 18: statusValue = current.afrTarget; break;
    case 19: statusValue = current.tpsDOT; break; //TPS DOT
    case 20: statusValue = current.advance; break;
    case 21: statusValue = current.TPS; break; // TPS (0% to 100%)
    case 22: statusValue = current.loopsPerSecond; break;
    
    case 23: statusValue = freeRam(); break; 

    case 24: statusValue = current.boostTarget; break;
    case 25: statusValue = current.boostDuty; break;
    case 26: statusValue = buildStatus2(current); break; //Spark related bitfield
    case 27: statusValue = current.rpmDOT; break;
    case 28: statusValue = current.ethanolPct; break; //Flex sensor value (or 0 if not used)
    case 29: statusValue = current.flexCorrection; break; //Flex fuel correction (% above or below 100)
    case 30: statusValue = current.flexIgnCorrection; break; //Ignition correction (Increased degrees of advance) for flex fuel
    case 31: statusValue = current.idleLoad; break;
    case 32: statusValue = buildTestOutput(current); break;
    case 33: statusValue = current.O2_2; break; //O2
    case 34: statusValue = current.baro; break; //Barometer value

    case 35: statusValue = current.canin[0]; break;
    case 36: statusValue = current.canin[1]; break;
    case 37: statusValue = current.canin[2]; break;
    case 38: statusValue = current.canin[3]; break;
    case 39: statusValue = current.canin[4]; break;
    case 40: statusValue = current.canin[5]; break;
    case 41: statusValue = current.canin[6]; break;
    case 42: statusValue = current.canin[7]; break;
    case 43: statusValue = current.canin[8]; break;
    case 44: statusValue = current.canin[9]; break;
    case 45: statusValue = current.canin[10]; break;
    case 46: statusValue = current.canin[11]; break;
    case 47: statusValue = current.canin[12]; break;
    case 48: statusValue = current.canin[13]; break;
    case 49: statusValue = current.canin[14]; break;
    case 50: statusValue = current.canin[15]; break;
    
    case 51: statusValue = current.tpsADC; break;
    case 52: statusValue = 0U /*getNextError()*/; break;

    case 53: statusValue = fuelSchedule1.pw; break;
#if (INJ_CHANNELS >= 2)
    case 54: statusValue = fuelSchedule2.pw; break;
#endif
#if (INJ_CHANNELS >= 3)
    case 55: statusValue = fuelSchedule3.pw; break;
#endif
#if (INJ_CHANNELS >= 4)
    case 56: statusValue = fuelSchedule4.pw; break;
#endif

    case 57: statusValue = buildStatus3(current); break;
    case 58: statusValue = buildEngineProtectStatus(current); break;

    case 59: break; //UNUSED!!

    case 60: statusValue = current.fuelLoad; break;
    case 61: statusValue = current.ignLoad; break;
    case 62: statusValue = (int16_t)current.dwell; break;
    case 63: statusValue = current.CLIdleTarget; break;
    case 64: statusValue = current.mapDOT; break;
    case 65: statusValue = current.vvt1.angle; break;
    case 66: statusValue = current.vvt1.targetAngle; break;
    case 67: statusValue = current.vvt1.duty; break;
    case 68: statusValue = current.flexBoostCorrection; break;
    case 69: statusValue = current.baroCorrection; break;
    case 70: statusValue = current.VE; break; //Current VE (%). Can be equal to VE1 or VE2 or a calculated value from both of them
    case 71: statusValue = current.ASEValue; break; //Current ASE (%)
    case 72: statusValue = current.vss; break;
    case 73: statusValue = current.gear; break;
    case 74: statusValue = current.fuelPressure; break;
    case 75: statusValue = current.oilPressure; break;
    case 76: statusValue = current.wmiPW; break;
    case 77: statusValue = buildStatus4(current); break;
    case 78: statusValue = current.vvt2.angle; break; //2 bytes for vvt2.angle
    case 79: statusValue = current.vvt2.targetAngle; break;
    case 80: statusValue = current.vvt2.duty; break;
    case 81: statusValue = getProgrammableIOOutputStatus(); break;
    case 82: statusValue = current.fuelTemp; break; //Fuel temperature from flex sensor
    case 83: statusValue = current.fuelTempCorrection; break; //Fuel temperature Correction (%)
    case 84: statusValue = current.advance1; break; //advance 1 (%)
    case 85: statusValue = current.advance2; break; //advance 2 (%)
    case 86: statusValue = buildSdCardStatus(current); break; //SD card status
    case 87: statusValue = current.EMAP; break;
    case 88: statusValue = current.fanDuty; break;
    case 89: statusValue = buildAirConStatus(current); break;
    case 90: statusValue = current.actualDwell; break;
    case 91: statusValue = buildStatus5(current); break;
    case 92: statusValue = current.knockCount; break;
    case 93: statusValue = current.knockRetard; break;
#if INJ_CHANNELS >= 5
    case 94: statusValue = fuelSchedule5.pw; break;
#endif
#if INJ_CHANNELS >= 6
    case 95: statusValue = fuelSchedule6.pw; break;
#endif
#if INJ_CHANNELS >= 7
    case 96: statusValue = fuelSchedule7.pw; break;
#endif
#if INJ_CHANNELS >= 8
    case 97: statusValue = fuelSchedule8.pw; break;
#endif
    case 98: statusValue = current.systemTemp; break;
    default: statusValue = 0; // MISRA check
  }

  return statusValue;
}

// LCOV_EXCL_START
int16_t getReadableLogEntry(uint16_t logIndex)
{
  return getReadableLogEntry(currentStatus, logIndex);
}
// LCOV_EXCL_STOP

#if defined(FPU_MAX_SIZE) && FPU_MAX_SIZE >= 32 //cppcheck-suppress misra-c2012-20.9
/** 
 * An expansion to the @ref getReadableLogEntry function for systems that have an FPU. It will provide a floating point value for any parameter that this is appropriate for, otherwise will return the result of @ref getReadableLogEntry.
 * See logger.h for the field names and order
 * @param logIndex - The log index required. Note that this is NOT the byte number, but the index in the log
 * @return float value of the requested log entry. 
 */
TESTABLE_STATIC float getReadableFloatLogEntry(const statuses &current, uint16_t logIndex)
{
  float statusValue = 0.0;

  switch(logIndex)
  {
    case 8: statusValue = current.battery10 / 10.0; break; //battery voltage
    case 9: statusValue = current.O2 / 10.0; break;
    case 18: statusValue = current.afrTarget / 10.0; break;
    case 21: statusValue = current.TPS / 2.0; break; // TPS (0% to 100% = 0 to 200)
    case 33: statusValue = current.O2_2 / 10.0; break; //O2

    case 53: statusValue = fuelSchedule1.pw / 1000.0; break; //Pulsewidth 1 Have to convert from uS to mS.
#if (INJ_CHANNELS >= 2)
    case 54: statusValue = fuelSchedule2.pw / 1000.0; break; //Pulsewidth 2 Have to convert from uS to mS.
#endif
#if (INJ_CHANNELS >= 3)
    case 55: statusValue = fuelSchedule3.pw / 1000.0; break; //Pulsewidth 3 Have to convert from uS to mS.
#endif
#if (INJ_CHANNELS >= 4)
    case 56: statusValue = fuelSchedule4.pw / 1000.0; break; //Pulsewidth 4 Have to convert from uS to mS.
#endif

    default: statusValue = getReadableLogEntry(logIndex); break; //If logIndex value is NOT a float based one, use the regular function
  }

  return statusValue;
}

// LCOV_EXCL_START
float getReadableFloatLogEntry(uint16_t logIndex)
{
  return getReadableFloatLogEntry(currentStatus, logIndex);
}
// LCOV_EXCL_STOP

#endif

TESTABLE_STATIC uint8_t getLegacySecondarySerialLogEntry(const statuses &current, uint16_t byteNum)
{
  uint8_t statusValue = 0;

  switch(byteNum)
  {
    default:
    case 0: statusValue = current.secl; break; //secl is simply a counter that increments each second. Used to track unexpected resets (Which will reset this count to 0)
    case 1: statusValue = buildStatus1(current); break; //status1 Bitfield, inj1Status(0), inj2Status(1), inj3Status(2), inj4Status(3), DFCOOn(4), boostCutFuel(5), toothLog1Ready(6), toothLog2Ready(7)
    case 2: statusValue = buildEngineStatus(current); break; //Engine Status Bitfield, running(0), crank(1), ase(2), warmup(3), tpsaccaen(4), tpsacden(5), mapaccaen(6), mapaccden(7)
    case 3: statusValue = (byte)div100(current.dwell); break; //Dwell in ms * 10
    case 4: statusValue = lowByte(current.MAP); break; //2 bytes for MAP
    case 5: statusValue = highByte(current.MAP); break;
    case 6: statusValue = temperatureAddOffset(current.IAT); break; //mat
    case 7: statusValue = temperatureAddOffset(current.coolant); break; //Coolant ADC
    case 8: statusValue = current.batCorrection; break; //Battery voltage correction (%)
    case 9: statusValue = current.battery10; break; //battery voltage
    case 10: statusValue = current.O2; break; //O2
    case 11: statusValue = current.egoCorrection; break; //Exhaust gas correction (%)
    case 12: statusValue = current.iatCorrection; break; //Air temperature Correction (%)
    case 13: statusValue = current.wueCorrection; break; //Warmup enrichment (%)
    case 14: statusValue = lowByte(current.RPM); break; //rpm HB
    case 15: statusValue = highByte(current.RPM); break; //rpm LB
    case 16: statusValue = current.AEamount; break; //acceleration enrichment (%)
    case 17: statusValue = current.corrections; break; //Total GammaE (%)
    case 18: statusValue = current.VE; break; //Current VE 1 (%)
    case 19: statusValue = current.afrTarget; break;
    case 20: statusValue = lowByte(fuelSchedule1.pw); break; //Pulsewidth 1 multiplied by 10 in ms. Have to convert from uS to mS.
    case 21: statusValue = highByte(fuelSchedule1.pw); break; //Pulsewidth 1 multiplied by 10 in ms. Have to convert from uS to mS.
    case 22: statusValue = (uint8_t)(current.tpsDOT / 10); break; //TPS DOT
    case 23: statusValue = current.advance; break;
    case 24: statusValue = current.TPS; break; // TPS (0% to 100%)
    case 25: statusValue = lowByte(current.loopsPerSecond); break;
    case 26: statusValue = highByte(current.loopsPerSecond); break;

    case 27: statusValue = lowByte(freeRam()); break;
    case 28: statusValue = highByte(freeRam()); break;

    case 29: statusValue = current.boostTarget / 2; break; //Divide boost target by 2 to fit in a byte
    case 30: statusValue = current.boostDuty / 100; break;
    case 31: statusValue = buildStatus2(current); break; //Spark related bitfield, launchHard(0), launchSoft(1), hardLimitOn(2), softLimitOn(3), boostCutSpark(4), error(5), idleControlOn(6), sync(7)
    case 32: statusValue = lowByte(current.rpmDOT); break;
    case 33: statusValue = highByte(current.rpmDOT); break;
    case 34: statusValue = current.ethanolPct; break; //Flex sensor value (or 0 if not used)
    case 35: statusValue = current.flexCorrection; break; //Flex fuel correction (% above or below 100)
    case 36: statusValue = current.flexIgnCorrection; break; //Ignition correction (Increased degrees of advance) for flex fuel
    case 37: statusValue = current.idleLoad; break;
    case 38: statusValue = buildTestOutput(current); break; // testEnabled(0), testActive(1)
    case 39: statusValue = current.O2_2; break; //O2
    case 40: statusValue = current.baro; break; //Barometer value
    case 41: statusValue = lowByte(current.canin[0]); break;
    case 42: statusValue = highByte(current.canin[0]); break;
    case 43: statusValue = lowByte(current.canin[1]); break;
    case 44: statusValue = highByte(current.canin[1]); break;
    case 45: statusValue = lowByte(current.canin[2]); break;
    case 46: statusValue = highByte(current.canin[2]); break;
    case 47: statusValue = lowByte(current.canin[3]); break;
    case 48: statusValue = highByte(current.canin[3]); break;
    case 49: statusValue = lowByte(current.canin[4]); break;
    case 50: statusValue = highByte(current.canin[4]); break;
    case 51: statusValue = lowByte(current.canin[5]); break;
    case 52: statusValue = highByte(current.canin[5]); break;
    case 53: statusValue = lowByte(current.canin[6]); break;
    case 54: statusValue = highByte(current.canin[6]); break;
    case 55: statusValue = lowByte(current.canin[7]); break;
    case 56: statusValue = highByte(current.canin[7]); break;
    case 57: statusValue = lowByte(current.canin[8]); break;
    case 58: statusValue = highByte(current.canin[8]); break;
    case 59: statusValue = lowByte(current.canin[9]); break;
    case 60: statusValue = highByte(current.canin[9]); break;
    case 61: statusValue = lowByte(current.canin[10]); break;
    case 62: statusValue = highByte(current.canin[10]); break;
    case 63: statusValue = lowByte(current.canin[11]); break;
    case 64: statusValue = highByte(current.canin[11]); break;
    case 65: statusValue = lowByte(current.canin[12]); break;
    case 66: statusValue = highByte(current.canin[12]); break;
    case 67: statusValue = lowByte(current.canin[13]); break;
    case 68: statusValue = highByte(current.canin[13]); break;
    case 69: statusValue = lowByte(current.canin[14]); break;
    case 70: statusValue = highByte(current.canin[14]); break;
    case 71: statusValue = lowByte(current.canin[15]); break;
    case 72: statusValue = highByte(current.canin[15]); break;

    case 73: statusValue = current.tpsADC; break;
    case 74: statusValue = 0U /*getNextError()*/; break; // errorNum (0:1), currentError(2:7)

    case 75: statusValue = current.launchCorrection; break;
#if INJ_CHANNELS>=2
    case 76: statusValue = lowByte(fuelSchedule2.pw); break; //Pulsewidth 2 multiplied by 10 in ms. Have to convert from uS to mS.
    case 77: statusValue = highByte(fuelSchedule2.pw); break; //Pulsewidth 2 multiplied by 10 in ms. Have to convert from uS to mS.
#endif
#if INJ_CHANNELS>=3
    case 78: statusValue = lowByte(fuelSchedule3.pw); break; //Pulsewidth 3 multiplied by 10 in ms. Have to convert from uS to mS.
    case 79: statusValue = highByte(fuelSchedule3.pw); break; //Pulsewidth 3 multiplied by 10 in ms. Have to convert from uS to mS.
#endif
#if INJ_CHANNELS>=4
    case 80: statusValue = lowByte(fuelSchedule4.pw); break; //Pulsewidth 4 multiplied by 10 in ms. Have to convert from uS to mS.
    case 81: statusValue = highByte(fuelSchedule4.pw); break; //Pulsewidth 4 multiplied by 10 in ms. Have to convert from uS to mS.
#endif

    case 82: statusValue = buildStatus3(current); break;
    case 83: statusValue = buildEngineProtectStatus(current); break; //RPM(0), MAP(1), OIL(2), AFR(3), Unused(4:7)
    case 84: statusValue = lowByte(current.fuelLoad); break;
    case 85: statusValue = highByte(current.fuelLoad); break;
    case 86: statusValue = lowByte(current.ignLoad); break;
    case 87: statusValue = highByte(current.ignLoad); break;
    case 88: statusValue = lowByte(current.injAngle); break; 
    case 89: statusValue = highByte(current.injAngle); break; 
    case 90: statusValue = current.idleLoad; break;
    case 91: statusValue = current.CLIdleTarget; break; //closed loop idle target
    case 92: statusValue = current.mapDOT / 10; break; //rate of change of the map 
    case 93: statusValue = (int8_t)current.vvt1.angle; break;
    case 94: statusValue = current.vvt1.targetAngle; break;
    case 95: statusValue = current.vvt1.duty; break;
    case 96: statusValue = lowByte(current.flexBoostCorrection); break;
    case 97: statusValue = highByte(current.flexBoostCorrection); break;
    case 98: statusValue = current.baroCorrection; break;
    case 99: statusValue = current.ASEValue; break; //Current ASE (%)
    case 100: statusValue = lowByte(current.vss); break; //speed reading from the speed sensor
    case 101: statusValue = highByte(current.vss); break;
    case 102: statusValue = current.gear; break; 
    case 103: statusValue = current.fuelPressure; break;
    case 104: statusValue = current.oilPressure; break;
    case 105: statusValue = current.wmiPW; break;
    case 106: statusValue = buildStatus4(current); break;
    case 107: statusValue = (int8_t)current.vvt2.angle; break;
    case 108: statusValue = current.vvt2.targetAngle; break;
    case 109: statusValue = current.vvt2.duty; break;
    case 110: statusValue = getProgrammableIOOutputStatus(); break;
    case 111: statusValue = temperatureAddOffset(current.fuelTemp); break; //Fuel temperature from flex sensor
    case 112: statusValue = current.fuelTempCorrection; break; //Fuel temperature Correction (%)
    case 113: statusValue = current.VE1; break; //VE 1 (%)
    case 114: statusValue = current.VE2; break; //VE 2 (%)
    case 115: statusValue = current.advance1; break; //advance 1 
    case 116: statusValue = current.advance2; break; //advance 2 
    case 117: statusValue = current.nitrousStatus; break;
    case 118: statusValue = buildSdCardStatus(current); break; //SD card status
    case 119: statusValue = lowByte(current.EMAP); break; //2 bytes for EMAP
    case 120: statusValue = highByte(current.EMAP); break;
    case 121: statusValue = current.fanDuty; break;
    case 122: statusValue = buildAirConStatus(current); break;
  }

  return statusValue;
}

// LCOV_EXCL_START
uint8_t getLegacySecondarySerialLogEntry(uint16_t byteNum)
{
  return getLegacySecondarySerialLogEntry(currentStatus, byteNum);
}
// LCOV_EXCL_STOP

/** 
 * Searches the log 2 byte array to determine whether a given index is a regular single byte or a 2 byte field
 * Uses a boundless binary search for improved performance, but requires the fsIntIndex to remain in order
 * 
 * @param key - Index in the log array to check
 * @return True if the index is a 2 byte log field. False if it is a single byte
 */
bool is2ByteEntry(uint8_t key)
{
  // This array indicates which index values from the log are 2 byte values
  // This array MUST remain in ascending order
  // !!!! WARNING: If any value above 255 is required in this array, changes MUST be made to is2ByteEntry() function !!!!
  static constexpr byte PROGMEM fsIntIndex[] = {4, 14, 17, 22, 26, 28, 33, 42, 44, 46, 48, 50, 52, 54, 56, 58, 60, 62, 64, 66, 68, 70, 72, 76, 78, 80, 82, 86, 88, 90, 93, 95, 99, 104, 111, 121, 125, 130, 132, 134, 136 };

  unsigned int bot = 0U;
  unsigned int mid = _countof(fsIntIndex);
  
  while (mid > 1U)
  {  
    if (key >= pgm_read_byte( &fsIntIndex[bot + mid / 2U]) )
    {
      bot += mid++ / 2U;
    }
    mid /= 2U;
  }

  return key == pgm_read_byte(&fsIntIndex[bot]);
}

static inline void attachLoggerInterrupt(uint8_t pin, void (*loggerISR)(void))
{
  detachInterrupt( digitalPinToInterrupt(pin) );
  attachInterrupt( digitalPinToInterrupt(pin), loggerISR, CHANGE );
}

void startToothLogger(void)
{
  currentStatus.toothLogEnabled = true;
  currentStatus.compositeTriggerUsed = 0U; //Safety first (Should never be required)
  currentStatus.isToothLog1Full = false;
  toothHistoryIndex = 0U;

  //Disconnect the standard interrupt and add the logger version
  attachLoggerInterrupt( pinNumbers.pinTrigger, loggerPrimaryISR );

  if(VSS_USES_RPM2() != true)
  {
    attachLoggerInterrupt( pinNumbers.pinTrigger2, loggerSecondaryISR );
  }
}

static inline void detachLoggerInterrupt(uint8_t pin, interrupt_t &decoderInterrupt)
{
  detachInterrupt( digitalPinToInterrupt(pin) );
 (void)decoderInterrupt.attach(pin);
}

void stopToothLogger(void)
{
  currentStatus.toothLogEnabled = false;

  //Disconnect the logger interrupts and attach the normal ones
  detachLoggerInterrupt( pinNumbers.pinTrigger, currentStatus.decoder.primary );

  if(VSS_USES_RPM2() != true)
  {
    detachLoggerInterrupt( pinNumbers.pinTrigger2, currentStatus.decoder.secondary );
  }
}

void startCompositeLogger(void)
{
  currentStatus.compositeTriggerUsed = 2U;
  currentStatus.toothLogEnabled = false; //Safety first (Should never be required)
  currentStatus.isToothLog1Full = false;
  toothHistoryIndex = 0U;

  //Disconnect the standard interrupt and add the logger version
  attachLoggerInterrupt( pinNumbers.pinTrigger, loggerPrimaryISR );

  if( (VSS_USES_RPM2() != true) && (FLEX_USES_RPM2() != true) )
  {
    attachLoggerInterrupt( pinNumbers.pinTrigger2, loggerSecondaryISR );
  }
}

void stopCompositeLogger(void)
{
  currentStatus.compositeTriggerUsed = 0U;

  //Disconnect the logger interrupts and attach the normal ones
  detachLoggerInterrupt( pinNumbers.pinTrigger, currentStatus.decoder.primary );

  if( (VSS_USES_RPM2() != true) && (FLEX_USES_RPM2() != true) )
  {
    detachLoggerInterrupt( pinNumbers.pinTrigger2, currentStatus.decoder.secondary );
  }
}

void startCompositeLoggerTertiary(void)
{
  currentStatus.compositeTriggerUsed = 3U;
  currentStatus.toothLogEnabled = false; //Safety first (Should never be required)
  currentStatus.isToothLog1Full = false;
  toothHistoryIndex = 0U;

  //Disconnect the standard interrupt and add the logger version
  attachLoggerInterrupt( pinNumbers.pinTrigger, loggerPrimaryISR );
  attachLoggerInterrupt( pinNumbers.pinTrigger3, loggerTertiaryISR );
}

void stopCompositeLoggerTertiary(void)
{
  currentStatus.compositeTriggerUsed = 0;

  //Disconnect the logger interrupts and attach the normal ones
  detachLoggerInterrupt( pinNumbers.pinTrigger, currentStatus.decoder.primary );
  detachLoggerInterrupt( pinNumbers.pinTrigger3, currentStatus.decoder.tertiary );
}


void startCompositeLoggerCams(void)
{
  currentStatus.compositeTriggerUsed = 4;
  currentStatus.toothLogEnabled = false; //Safety first (Should never be required)
  currentStatus.isToothLog1Full = false;
  toothHistoryIndex = 0;

  //Disconnect the standard interrupt and add the logger version
  if( (VSS_USES_RPM2() != true) && (FLEX_USES_RPM2() != true) )
  {
    attachLoggerInterrupt( pinNumbers.pinTrigger2, loggerSecondaryISR );
  }

  attachLoggerInterrupt( pinNumbers.pinTrigger3, loggerTertiaryISR );
}

void stopCompositeLoggerCams(void)
{
  currentStatus.compositeTriggerUsed = false;

  //Disconnect the logger interrupts and attach the normal ones
  if( (VSS_USES_RPM2() != true) && (FLEX_USES_RPM2() != true) )
  {
    detachLoggerInterrupt( pinNumbers.pinTrigger2, currentStatus.decoder.secondary );
  }

  detachLoggerInterrupt( pinNumbers.pinTrigger3, currentStatus.decoder.tertiary );
}
