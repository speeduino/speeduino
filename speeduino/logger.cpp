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
#include "resetControl.h"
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
byte getTSLogEntry(uint16_t byteNum)
{
  byte statusValue = 0;

  switch(byteNum)
  {
    case 0: statusValue = currentStatus.secl; break; //secl is simply a counter that increments each second. Used to track unexpected resets (Which will reset this count to 0)
    case 1: statusValue = buildStatus1(currentStatus); break; //status1 Bitfield
    case 2: statusValue = buildEngineStatus(currentStatus); break; //Engine Status Bitfield
    case 3: statusValue = currentStatus.syncLossCounter; break;
    case 4: statusValue = lowByte(currentStatus.MAP); break; //2 bytes for MAP
    case 5: statusValue = highByte(currentStatus.MAP); break;
    case 6: statusValue = temperatureAddOffset(currentStatus.IAT); break; //mat
    case 7: statusValue = temperatureAddOffset(currentStatus.coolant); break; //Coolant ADC
    case 8: statusValue = currentStatus.fuelCorrections.battery; break; //Battery voltage correction (%)
    case 9: statusValue = currentStatus.battery10; break; //battery voltage
    case 10: statusValue = currentStatus.O2; break; //O2
    case 11: statusValue = currentStatus.fuelCorrections.closedLoopAFR; break; //Exhaust gas correction (%)
    case 12: statusValue = currentStatus.fuelCorrections.iat; break; //Air temperature Correction (%)
    case 13: statusValue = currentStatus.fuelCorrections.wue; break; //Warmup enrichment (%)
    case 14: statusValue = lowByte(currentStatus.RPM); break; //rpm HB
    case 15: statusValue = highByte(currentStatus.RPM); break; //rpm LB
    case 16: statusValue = lowByte(currentStatus.fuelCorrections.acceleration >> 1U); break; //TPS acceleration enrichment (%) divided by 2 (Can exceed 255)
    case 17: statusValue = lowByte(currentStatus.totalFuelCorrectionPct); break; //Total GammaE (%)
    case 18: statusValue = highByte(currentStatus.totalFuelCorrectionPct); break; //Total GammaE (%)
    case 19: statusValue = currentStatus.VE1; break; //VE 1 (%)
    case 20: statusValue = currentStatus.VE2; break; //VE 2 (%)
    case 21: statusValue = currentStatus.afrTarget; break;
    case 22: statusValue = lowByte(currentStatus.tpsDOT); break; //TPS DOT
    case 23: statusValue = highByte(currentStatus.tpsDOT); break; //TPS DOT
    case 24: statusValue = currentStatus.advance; break;
    case 25: statusValue = currentStatus.TPS; break; // TPS (0% to 100%)
    
    case 26: 
      statusValue = lowByte(currentStatus.loopsPerSecond); 
      break;
    case 27: 
      statusValue = highByte(currentStatus.loopsPerSecond); 
      break;
    
    case 28: 
      currentStatus.freeRAM = freeRam();
      statusValue = lowByte(currentStatus.freeRAM); //(byte)((currentStatus.loopsPerSecond >> 8) & 0xFF);
      break; 
    case 29: 
      currentStatus.freeRAM = freeRam();
      statusValue = highByte(currentStatus.freeRAM); 
      break;

    case 30: statusValue = lowByte(currentStatus.boostTarget >> 1U); break; //Divide boost target by 2 to fit in a byte
    case 31: statusValue = lowByte(div100(currentStatus.boostDuty)); break;
    case 32: statusValue = buildStatus2(currentStatus); break; //Spark related bitfield

    //rpmDOT must be sent as a signed integer
    case 33: statusValue = lowByte(currentStatus.rpmDOT); break;
    case 34: statusValue = highByte(currentStatus.rpmDOT); break;

    case 35: statusValue = currentStatus.ethanolPct; break; //Flex sensor value (or 0 if not used)
    case 36: statusValue = currentStatus.fuelCorrections.flex; break; //Flex fuel correction (% above or below 100)
    case 37: statusValue = currentStatus.flexIgnCorrection; break; //Ignition correction (Increased degrees of advance) for flex fuel

    case 38: statusValue = currentStatus.idleLoad; break;
    case 39: statusValue = buildTestOutput(currentStatus); break;

    case 40: statusValue = currentStatus.O2_2; break; //O2
    case 41: statusValue = currentStatus.baro; break; //Barometer value

    case 42: statusValue = lowByte(currentStatus.canin[0]); break;
    case 43: statusValue = highByte(currentStatus.canin[0]); break;
    case 44: statusValue = lowByte(currentStatus.canin[1]); break;
    case 45: statusValue = highByte(currentStatus.canin[1]); break;
    case 46: statusValue = lowByte(currentStatus.canin[2]); break;
    case 47: statusValue = highByte(currentStatus.canin[2]); break;
    case 48: statusValue = lowByte(currentStatus.canin[3]); break;
    case 49: statusValue = highByte(currentStatus.canin[3]); break;
    case 50: statusValue = lowByte(currentStatus.canin[4]); break;
    case 51: statusValue = highByte(currentStatus.canin[4]); break;
    case 52: statusValue = lowByte(currentStatus.canin[5]); break;
    case 53: statusValue = highByte(currentStatus.canin[5]); break;
    case 54: statusValue = lowByte(currentStatus.canin[6]); break;
    case 55: statusValue = highByte(currentStatus.canin[6]); break;
    case 56: statusValue = lowByte(currentStatus.canin[7]); break;
    case 57: statusValue = highByte(currentStatus.canin[7]); break;
    case 58: statusValue = lowByte(currentStatus.canin[8]); break;
    case 59: statusValue = highByte(currentStatus.canin[8]); break;
    case 60: statusValue = lowByte(currentStatus.canin[9]); break;
    case 61: statusValue = highByte(currentStatus.canin[9]); break;
    case 62: statusValue = lowByte(currentStatus.canin[10]); break;
    case 63: statusValue = highByte(currentStatus.canin[10]); break;
    case 64: statusValue = lowByte(currentStatus.canin[11]); break;
    case 65: statusValue = highByte(currentStatus.canin[11]); break;
    case 66: statusValue = lowByte(currentStatus.canin[12]); break;
    case 67: statusValue = highByte(currentStatus.canin[12]); break;
    case 68: statusValue = lowByte(currentStatus.canin[13]); break;
    case 69: statusValue = highByte(currentStatus.canin[13]); break;
    case 70: statusValue = lowByte(currentStatus.canin[14]); break;
    case 71: statusValue = highByte(currentStatus.canin[14]); break;
    case 72: statusValue = lowByte(currentStatus.canin[15]); break;
    case 73: statusValue = highByte(currentStatus.canin[15]); break;

    case 74: statusValue = currentStatus.tpsADC; break;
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

    case 84: statusValue = buildStatus3(currentStatus); break;
    case 85: statusValue = buildEngineProtectStatus(currentStatus); break;
    case 86: statusValue = lowByte(currentStatus.fuelLoad); break;
    case 87: statusValue = highByte(currentStatus.fuelLoad); break;
    case 88: statusValue = lowByte(currentStatus.ignLoad); break;
    case 89: statusValue = highByte(currentStatus.ignLoad); break;
    case 90: statusValue = lowByte(currentStatus.dwell); break;
    case 91: statusValue = highByte(currentStatus.dwell); break;
    case 92: statusValue = currentStatus.CLIdleTarget; break;
    case 93: statusValue = lowByte(currentStatus.mapDOT); break;
    case 94: statusValue = highByte(currentStatus.mapDOT); break;
    case 95: statusValue = lowByte(currentStatus.vvt1.angle); break; //2 bytes for vvt1.angle
    case 96: statusValue = highByte(currentStatus.vvt1.angle); break;
    case 97: statusValue = currentStatus.vvt1.targetAngle; break;
    case 98: statusValue = currentStatus.vvt1.duty; break;
    case 99: statusValue = lowByte(currentStatus.flexBoostCorrection); break;
    case 100: statusValue = highByte(currentStatus.flexBoostCorrection); break;
    case 101: statusValue = currentStatus.fuelCorrections.baro; break;
    case 102: statusValue = currentStatus.VE; break; //Current VE (%). Can be equal to VE1 or VE2 or a calculated value from both of them
    case 103: statusValue = currentStatus.fuelCorrections.ase; break; //Current ASE (%)
    case 104: statusValue = lowByte(currentStatus.vss); break;
    case 105: statusValue = highByte(currentStatus.vss); break;
    case 106: statusValue = currentStatus.gear; break;
    case 107: statusValue = currentStatus.fuelPressure; break;
    case 108: statusValue = currentStatus.oilPressure; break;
    case 109: statusValue = currentStatus.wmiPW; break;
    case 110: statusValue = buildStatus4(currentStatus); break;
    case 111: statusValue = lowByte(currentStatus.vvt2.angle); break; //2 bytes for vvt2.angle
    case 112: statusValue = highByte(currentStatus.vvt2.angle); break;
    case 113: statusValue = currentStatus.vvt2.targetAngle; break;
    case 114: statusValue = currentStatus.vvt2.duty; break;
    case 115: statusValue = getProgrammableIOOutputStatus(); break;
    case 116: statusValue = temperatureAddOffset(currentStatus.fuelTemp); break; //Fuel temperature from flex sensor
    case 117: statusValue = currentStatus.fuelCorrections.fuelTemp; break; //Fuel temperature Correction (%)
    case 118: statusValue = currentStatus.advance1; break; //advance 1 (%)
    case 119: statusValue = currentStatus.advance2; break; //advance 2 (%)
    case 120: statusValue = buildSdCardStatus(currentStatus); break; //SD card status
    case 121: statusValue = lowByte(currentStatus.EMAP); break; //2 bytes for EMAP
    case 122: statusValue = highByte(currentStatus.EMAP); break;
    case 123: statusValue = currentStatus.fanDuty; break;
    case 124: statusValue = buildAirConStatus(currentStatus); break;
    case 125: statusValue = lowByte(currentStatus.actualDwell); break;
    case 126: statusValue = highByte(currentStatus.actualDwell); break;
    case 127: statusValue = buildStatus5(currentStatus); break;
    case 128: statusValue = currentStatus.knockCount; break;
    case 129: statusValue = currentStatus.knockRetard; break;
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
    case 138: statusValue = currentStatus.systemTemp; break;
    default: statusValue = 0; // MISRA check
  }

  return statusValue;
}

/** 
 * Similar to the @ref getTSLogEntry function, however this returns a full, unadjusted (ie human readable) log entry value.
 * See logger.h for the field names and order
 * @param logIndex - The log index required. Note that this is NOT the byte number, but the index in the log
 * @return Raw, unadjusted value of the log entry. No offset or multiply is applied like it is with the TS log
 */
int16_t getReadableLogEntry(uint16_t logIndex)
{
  int16_t statusValue = 0;

  switch(logIndex)
  {
    case 0: statusValue = currentStatus.secl; break; //secl is simply a counter that increments each second. Used to track unexpected resets (Which will reset this count to 0)
    case 1: statusValue = buildStatus1(currentStatus); break; //status1 Bitfield
    case 2: statusValue = buildEngineStatus(currentStatus); break; //Engine Status Bitfield
    case 3: statusValue = currentStatus.syncLossCounter; break;
    case 4: statusValue = currentStatus.MAP; break; //2 bytes for MAP
    case 5: statusValue = currentStatus.IAT; break; //mat
    case 6: statusValue = currentStatus.coolant; break; //Coolant ADC
    case 7: statusValue = currentStatus.fuelCorrections.battery; break; //Battery voltage correction (%)
    case 8: statusValue = currentStatus.battery10; break; //battery voltage
    case 9: statusValue = currentStatus.O2; break; //O2
    case 10: statusValue = currentStatus.fuelCorrections.closedLoopAFR; break; //Exhaust gas correction (%)
    case 11: statusValue = currentStatus.fuelCorrections.iat; break; //Air temperature Correction (%)
    case 12: statusValue = currentStatus.fuelCorrections.wue; break; //Warmup enrichment (%)
    case 13: statusValue = currentStatus.RPM; break; //rpm HB
    case 14: statusValue = currentStatus.fuelCorrections.acceleration; break; //TPS acceleration enrichment (%)
    case 15: statusValue = currentStatus.totalFuelCorrectionPct; break; //Total GammaE (%)
    case 16: statusValue = currentStatus.VE1; break; //VE 1 (%)
    case 17: statusValue = currentStatus.VE2; break; //VE 2 (%)
    case 18: statusValue = currentStatus.afrTarget; break;
    case 19: statusValue = currentStatus.tpsDOT; break; //TPS DOT
    case 20: statusValue = currentStatus.advance; break;
    case 21: statusValue = currentStatus.TPS; break; // TPS (0% to 100%)
    
    case 22: 
      if(currentStatus.loopsPerSecond > 60000U) { currentStatus.loopsPerSecond = 60000U;}
      statusValue = currentStatus.loopsPerSecond; 
      break;
    
    case 23: 
      currentStatus.freeRAM = freeRam();
      statusValue = currentStatus.freeRAM;
      break; 

    case 24: statusValue = currentStatus.boostTarget; break;
    case 25: statusValue = currentStatus.boostDuty; break;
    case 26: statusValue = buildStatus2(currentStatus); break; //Spark related bitfield
    case 27: statusValue = currentStatus.rpmDOT; break;
    case 28: statusValue = currentStatus.ethanolPct; break; //Flex sensor value (or 0 if not used)
    case 29: statusValue = currentStatus.fuelCorrections.flex; break; //Flex fuel correction (% above or below 100)
    case 30: statusValue = currentStatus.flexIgnCorrection; break; //Ignition correction (Increased degrees of advance) for flex fuel
    case 31: statusValue = currentStatus.idleLoad; break;
    case 32: statusValue = buildTestOutput(currentStatus); break;
    case 33: statusValue = currentStatus.O2_2; break; //O2
    case 34: statusValue = currentStatus.baro; break; //Barometer value

    case 35: statusValue = currentStatus.canin[0]; break;
    case 36: statusValue = currentStatus.canin[1]; break;
    case 37: statusValue = currentStatus.canin[2]; break;
    case 38: statusValue = currentStatus.canin[3]; break;
    case 39: statusValue = currentStatus.canin[4]; break;
    case 40: statusValue = currentStatus.canin[5]; break;
    case 41: statusValue = currentStatus.canin[6]; break;
    case 42: statusValue = currentStatus.canin[7]; break;
    case 43: statusValue = currentStatus.canin[8]; break;
    case 44: statusValue = currentStatus.canin[9]; break;
    case 45: statusValue = currentStatus.canin[10]; break;
    case 46: statusValue = currentStatus.canin[11]; break;
    case 47: statusValue = currentStatus.canin[12]; break;
    case 48: statusValue = currentStatus.canin[13]; break;
    case 49: statusValue = currentStatus.canin[14]; break;
    case 50: statusValue = currentStatus.canin[15]; break;
    
    case 51: statusValue = currentStatus.tpsADC; break;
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

    case 57: statusValue = buildStatus3(currentStatus); break;
    case 58: statusValue = buildEngineProtectStatus(currentStatus); break;

    case 59: break; //UNUSED!!

    case 60: statusValue = currentStatus.fuelLoad; break;
    case 61: statusValue = currentStatus.ignLoad; break;
    case 62: statusValue = (int16_t)currentStatus.dwell; break;
    case 63: statusValue = currentStatus.CLIdleTarget; break;
    case 64: statusValue = currentStatus.mapDOT; break;
    case 65: statusValue = currentStatus.vvt1.angle; break;
    case 66: statusValue = currentStatus.vvt1.targetAngle; break;
    case 67: statusValue = currentStatus.vvt1.duty; break;
    case 68: statusValue = currentStatus.flexBoostCorrection; break;
    case 69: statusValue = currentStatus.fuelCorrections.baro; break;
    case 70: statusValue = currentStatus.VE; break; //Current VE (%). Can be equal to VE1 or VE2 or a calculated value from both of them
    case 71: statusValue = currentStatus.fuelCorrections.ase; break; //Current ASE (%)
    case 72: statusValue = currentStatus.vss; break;
    case 73: statusValue = currentStatus.gear; break;
    case 74: statusValue = currentStatus.fuelPressure; break;
    case 75: statusValue = currentStatus.oilPressure; break;
    case 76: statusValue = currentStatus.wmiPW; break;
    case 77: statusValue = buildStatus4(currentStatus); break;
    case 78: statusValue = currentStatus.vvt2.angle; break; //2 bytes for vvt2.angle
    case 79: statusValue = currentStatus.vvt2.targetAngle; break;
    case 80: statusValue = currentStatus.vvt2.duty; break;
    case 81: statusValue = getProgrammableIOOutputStatus(); break;
    case 82: statusValue = currentStatus.fuelTemp; break; //Fuel temperature from flex sensor
    case 83: statusValue = currentStatus.fuelCorrections.fuelTemp; break; //Fuel temperature Correction (%)
    case 84: statusValue = currentStatus.advance1; break; //advance 1 (%)
    case 85: statusValue = currentStatus.advance2; break; //advance 2 (%)
    case 86: statusValue = buildSdCardStatus(currentStatus); break; //SD card status
    case 87: statusValue = currentStatus.EMAP; break;
    case 88: statusValue = currentStatus.fanDuty; break;
    case 89: statusValue = buildAirConStatus(currentStatus); break;
    case 90: statusValue = currentStatus.actualDwell; break;
    case 91: statusValue = buildStatus5(currentStatus); break;
    case 92: statusValue = currentStatus.knockCount; break;
    case 93: statusValue = currentStatus.knockRetard; break;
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
    case 98: statusValue = currentStatus.systemTemp; break;
    default: statusValue = 0; // MISRA check
  }

  return statusValue;
}

#if defined(FPU_MAX_SIZE) && FPU_MAX_SIZE >= 32 //cppcheck-suppress misra-c2012-20.9
/** 
 * An expansion to the @ref getReadableLogEntry function for systems that have an FPU. It will provide a floating point value for any parameter that this is appropriate for, otherwise will return the result of @ref getReadableLogEntry.
 * See logger.h for the field names and order
 * @param logIndex - The log index required. Note that this is NOT the byte number, but the index in the log
 * @return float value of the requested log entry. 
 */
float getReadableFloatLogEntry(uint16_t logIndex)
{
  float statusValue = 0.0;

  switch(logIndex)
  {
    case 8: statusValue = currentStatus.battery10 / 10.0; break; //battery voltage
    case 9: statusValue = currentStatus.O2 / 10.0; break;
    case 18: statusValue = currentStatus.afrTarget / 10.0; break;
    case 21: statusValue = currentStatus.TPS / 2.0; break; // TPS (0% to 100% = 0 to 200)
    case 33: statusValue = currentStatus.O2_2 / 10.0; break; //O2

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
#endif

uint8_t getLegacySecondarySerialLogEntry(uint16_t byteNum)
{
  uint8_t statusValue = 0;

  switch(byteNum)
  {
    default:
    case 0: statusValue = currentStatus.secl; break; //secl is simply a counter that increments each second. Used to track unexpected resets (Which will reset this count to 0)
    case 1: statusValue = buildStatus1(currentStatus); break; //status1 Bitfield, inj1Status(0), inj2Status(1), inj3Status(2), inj4Status(3), DFCOOn(4), boostCutFuel(5), toothLog1Ready(6), toothLog2Ready(7)
    case 2: statusValue = buildEngineStatus(currentStatus); break; //Engine Status Bitfield, running(0), crank(1), ase(2), warmup(3), tpsaccaen(4), tpsacden(5), mapaccaen(6), mapaccden(7)
    case 3: statusValue = (byte)div100(currentStatus.dwell); break; //Dwell in ms * 10
    case 4: statusValue = lowByte(currentStatus.MAP); break; //2 bytes for MAP
    case 5: statusValue = highByte(currentStatus.MAP); break;
    case 6: statusValue = temperatureAddOffset(currentStatus.IAT); break; //mat
    case 7: statusValue = temperatureAddOffset(currentStatus.coolant); break; //Coolant ADC
    case 8: statusValue = currentStatus.fuelCorrections.battery; break; //Battery voltage correction (%)
    case 9: statusValue = currentStatus.battery10; break; //battery voltage
    case 10: statusValue = currentStatus.O2; break; //O2
    case 11: statusValue = currentStatus.fuelCorrections.closedLoopAFR; break; //Exhaust gas correction (%)
    case 12: statusValue = currentStatus.fuelCorrections.iat; break; //Air temperature Correction (%)
    case 13: statusValue = currentStatus.fuelCorrections.wue; break; //Warmup enrichment (%)
    case 14: statusValue = lowByte(currentStatus.RPM); break; //rpm HB
    case 15: statusValue = highByte(currentStatus.RPM); break; //rpm LB
    case 16: statusValue = currentStatus.fuelCorrections.acceleration; break; //acceleration enrichment (%)
    case 17: statusValue = currentStatus.totalFuelCorrectionPct; break; //Total GammaE (%)
    case 18: statusValue = currentStatus.VE; break; //Current VE 1 (%)
    case 19: statusValue = currentStatus.afrTarget; break;
    case 20: statusValue = lowByte(fuelSchedule1.pw); break; //Pulsewidth 1 multiplied by 10 in ms. Have to convert from uS to mS.
    case 21: statusValue = highByte(fuelSchedule1.pw); break; //Pulsewidth 1 multiplied by 10 in ms. Have to convert from uS to mS.
    case 22: statusValue = (uint8_t)(currentStatus.tpsDOT / 10); break; //TPS DOT
    case 23: statusValue = currentStatus.advance; break;
    case 24: statusValue = currentStatus.TPS; break; // TPS (0% to 100%)
    case 25: statusValue = lowByte(currentStatus.loopsPerSecond); break;
    case 26: statusValue = highByte(currentStatus.loopsPerSecond); break;

    case 27: currentStatus.freeRAM = freeRam(); statusValue = lowByte(currentStatus.freeRAM); break; //(byte)((currentStatus.loopsPerSecond >> 8) & 0xFF); break;
    case 28: currentStatus.freeRAM = freeRam(); statusValue = highByte(currentStatus.freeRAM); break;

    case 29: statusValue = currentStatus.boostTarget / 2; break; //Divide boost target by 2 to fit in a byte
    case 30: statusValue = currentStatus.boostDuty / 100; break;
    case 31: statusValue = buildStatus2(currentStatus); break; //Spark related bitfield, launchHard(0), launchSoft(1), hardLimitOn(2), softLimitOn(3), boostCutSpark(4), error(5), idleControlOn(6), sync(7)
    case 32: statusValue = lowByte(currentStatus.rpmDOT); break;
    case 33: statusValue = highByte(currentStatus.rpmDOT); break;
    case 34: statusValue = currentStatus.ethanolPct; break; //Flex sensor value (or 0 if not used)
    case 35: statusValue = currentStatus.fuelCorrections.flex; break; //Flex fuel correction (% above or below 100)
    case 36: statusValue = currentStatus.flexIgnCorrection; break; //Ignition correction (Increased degrees of advance) for flex fuel
    case 37: statusValue = currentStatus.idleLoad; break;
    case 38: statusValue = buildTestOutput(currentStatus); break; // testEnabled(0), testActive(1)
    case 39: statusValue = currentStatus.O2_2; break; //O2
    case 40: statusValue = currentStatus.baro; break; //Barometer value
    case 41: statusValue = lowByte(currentStatus.canin[0]); break;
    case 42: statusValue = highByte(currentStatus.canin[0]); break;
    case 43: statusValue = lowByte(currentStatus.canin[1]); break;
    case 44: statusValue = highByte(currentStatus.canin[1]); break;
    case 45: statusValue = lowByte(currentStatus.canin[2]); break;
    case 46: statusValue = highByte(currentStatus.canin[2]); break;
    case 47: statusValue = lowByte(currentStatus.canin[3]); break;
    case 48: statusValue = highByte(currentStatus.canin[3]); break;
    case 49: statusValue = lowByte(currentStatus.canin[4]); break;
    case 50: statusValue = highByte(currentStatus.canin[4]); break;
    case 51: statusValue = lowByte(currentStatus.canin[5]); break;
    case 52: statusValue = highByte(currentStatus.canin[5]); break;
    case 53: statusValue = lowByte(currentStatus.canin[6]); break;
    case 54: statusValue = highByte(currentStatus.canin[6]); break;
    case 55: statusValue = lowByte(currentStatus.canin[7]); break;
    case 56: statusValue = highByte(currentStatus.canin[7]); break;
    case 57: statusValue = lowByte(currentStatus.canin[8]); break;
    case 58: statusValue = highByte(currentStatus.canin[8]); break;
    case 59: statusValue = lowByte(currentStatus.canin[9]); break;
    case 60: statusValue = highByte(currentStatus.canin[9]); break;
    case 61: statusValue = lowByte(currentStatus.canin[10]); break;
    case 62: statusValue = highByte(currentStatus.canin[10]); break;
    case 63: statusValue = lowByte(currentStatus.canin[11]); break;
    case 64: statusValue = highByte(currentStatus.canin[11]); break;
    case 65: statusValue = lowByte(currentStatus.canin[12]); break;
    case 66: statusValue = highByte(currentStatus.canin[12]); break;
    case 67: statusValue = lowByte(currentStatus.canin[13]); break;
    case 68: statusValue = highByte(currentStatus.canin[13]); break;
    case 69: statusValue = lowByte(currentStatus.canin[14]); break;
    case 70: statusValue = highByte(currentStatus.canin[14]); break;
    case 71: statusValue = lowByte(currentStatus.canin[15]); break;
    case 72: statusValue = highByte(currentStatus.canin[15]); break;

    case 73: statusValue = currentStatus.tpsADC; break;
    case 74: statusValue = 0U /*getNextError()*/; break; // errorNum (0:1), currentError(2:7)

    case 75: statusValue = currentStatus.fuelCorrections.launch; break;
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

    case 82: statusValue = buildStatus3(currentStatus); break;
    case 83: statusValue = buildEngineProtectStatus(currentStatus); break; //RPM(0), MAP(1), OIL(2), AFR(3), Unused(4:7)
    case 84: statusValue = lowByte(currentStatus.fuelLoad); break;
    case 85: statusValue = highByte(currentStatus.fuelLoad); break;
    case 86: statusValue = lowByte(currentStatus.ignLoad); break;
    case 87: statusValue = highByte(currentStatus.ignLoad); break;
    case 88: statusValue = lowByte(currentStatus.injAngle); break; 
    case 89: statusValue = highByte(currentStatus.injAngle); break; 
    case 90: statusValue = currentStatus.idleLoad; break;
    case 91: statusValue = currentStatus.CLIdleTarget; break; //closed loop idle target
    case 92: statusValue = currentStatus.mapDOT / 10; break; //rate of change of the map 
    case 93: statusValue = (int8_t)currentStatus.vvt1.angle; break;
    case 94: statusValue = currentStatus.vvt1.targetAngle; break;
    case 95: statusValue = currentStatus.vvt1.duty; break;
    case 96: statusValue = lowByte(currentStatus.flexBoostCorrection); break;
    case 97: statusValue = highByte(currentStatus.flexBoostCorrection); break;
    case 98: statusValue = currentStatus.fuelCorrections.baro; break;
    case 99: statusValue = currentStatus.fuelCorrections.ase; break; //Current ASE (%)
    case 100: statusValue = lowByte(currentStatus.vss); break; //speed reading from the speed sensor
    case 101: statusValue = highByte(currentStatus.vss); break;
    case 102: statusValue = currentStatus.gear; break; 
    case 103: statusValue = currentStatus.fuelPressure; break;
    case 104: statusValue = currentStatus.oilPressure; break;
    case 105: statusValue = currentStatus.wmiPW; break;
    case 106: statusValue = buildStatus4(currentStatus); break;
    case 107: statusValue = (int8_t)currentStatus.vvt2.angle; break;
    case 108: statusValue = currentStatus.vvt2.targetAngle; break;
    case 109: statusValue = currentStatus.vvt2.duty; break;
    case 110: statusValue = getProgrammableIOOutputStatus(); break;
    case 111: statusValue = temperatureAddOffset(currentStatus.fuelTemp); break; //Fuel temperature from flex sensor
    case 112: statusValue = currentStatus.fuelCorrections.fuelTemp; break; //Fuel temperature Correction (%)
    case 113: statusValue = currentStatus.VE1; break; //VE 1 (%)
    case 114: statusValue = currentStatus.VE2; break; //VE 2 (%)
    case 115: statusValue = currentStatus.advance1; break; //advance 1 
    case 116: statusValue = currentStatus.advance2; break; //advance 2 
    case 117: statusValue = currentStatus.nitrousStatus; break;
    case 118: statusValue = buildSdCardStatus(currentStatus); break; //SD card status
    case 119: statusValue = lowByte(currentStatus.EMAP); break; //2 bytes for EMAP
    case 120: statusValue = highByte(currentStatus.EMAP); break;
    case 121: statusValue = currentStatus.fanDuty; break;
    case 122: statusValue = buildAirConStatus(currentStatus); break;
  }

  return statusValue;
}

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
