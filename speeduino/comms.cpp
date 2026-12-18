/*
Speeduino - Simple engine management for the Arduino Mega 2560 platform
Copyright (C) Josh Stewart
A full copy of the license may be found in the projects root directory
*/
/** @file
   * Process Incoming and outgoing serial communications.
 */
#include "globals.h"
#include "comms.h"
#include "comms_secondary.h"
#include "elapsed_time.h"
#include "storage.h"
#include "maths.h"
#include "decoders.h"
#include "src/controllers/tsCommand/tsCommandController.h"
#include "pages.h"
#include "page_crc.h"
#include "logger.h"
#include "comms_legacy.h"
#include <FastCRC.h>
#ifdef RTC_ENABLED
  #include "rtc_common.h"
  #include "comms_sd.h"
#endif
#ifdef SD_LOGGING
  #include "SD_logger.h"
#endif
#include "units.h"
#include "sensors.h"
#include "resetControl.h"
#include "preprocessor.h"

/** @defgroup group-serial-comms-impl Serial comms implementation
 * @{
 */

// Forward declarations

/** @brief Processes a message once it has been fully received */
void processSerialCommand(void);

/** @brief Should be called when ::serialStatusFlag == SERIAL_TRANSMIT_TOOTH_INPROGRESS, */
TESTABLE_STATIC void sendToothLog(Stream &serial);

/** @brief Should be called when ::serialStatusFlag == LOG_SEND_COMPOSITE */
TESTABLE_STATIC void sendCompositeLog(Stream &serial);

/// @defgroup group-serial-return-codes Serial return codes sent to TS
/// @{
static constexpr byte SERIAL_RC_OK         = 0x00U; //!< Success
static constexpr byte SERIAL_RC_REALTIME   = 0x01U; //!< Unused
static constexpr byte SERIAL_RC_PAGE       = 0x02U; //!< Unused
static constexpr byte SERIAL_RC_BURN_OK    = 0x04U; //!< EEPROM write succeeded
static constexpr byte SERIAL_RC_TIMEOUT    = 0x80U; //!< Timeout error
static constexpr byte SERIAL_RC_CRC_ERR    = 0x82U; //!< CRC mismatch
static constexpr byte SERIAL_RC_UKWN_ERR   = 0x83U; //!< Unknown command
static constexpr byte SERIAL_RC_RANGE_ERR  = 0x84U; //!< Incorrect range. TS will not retry command
static constexpr byte SERIAL_RC_BUSY_ERR   = 0x85U; //!< TS will wait and retry
///@}

static constexpr uint8_t SEND_OUTPUT_CHANNELS = 48U; //!< Code for the "send output channels command"

#if defined(RTC_ENABLED) && defined(SD_LOGGING)
  #define COMMS_SD            
#endif

/// @defgroup group-serial-hard-coded-responses Hard coded response for some TS messages
/// @{
static constexpr byte serialVersion[] PROGMEM = {SERIAL_RC_OK, '0', '0', '2'};
static constexpr byte canId[] PROGMEM = {SERIAL_RC_OK, 0};
static constexpr byte codeVersion[] PROGMEM = { SERIAL_RC_OK, 's','p','e','e','d','u','i','n','o',' ','2','0','2','5','0','4','-','d','e','v'} ; //Note no null terminator in array and status variable at the start
static constexpr byte productString[] PROGMEM = { SERIAL_RC_OK, 'S', 'p', 'e', 'e', 'd', 'u', 'i', 'n', 'o', ' ', '2', '0', '2', '5', '.', '0', '4', '-', 'd', 'e', 'v'};
//static constexpr byte codeVersion[] PROGMEM = { SERIAL_RC_OK, 's','p','e','e','d','u','i','n','o',' ','2','0','2','5','0','1'} ; //Note no null terminator in array and status variable at the start
//static constexpr byte productString[] PROGMEM = { SERIAL_RC_OK, 'S', 'p', 'e', 'e', 'd', 'u', 'i', 'n', 'o', ' ', '2', '0', '2', '5', '.', '0', '1'};
static constexpr byte testCommsResponse[] PROGMEM = { SERIAL_RC_OK, 255 };
/// @}

/** 
 * @brief The number of bytes received or transmitted to date during nonblocking I/O.
 * @note We can share one variable between rx & tx because we only support simplex serial comms. 
 * I.e. we can only be receiving or transmitting at any one time.
 */
static uint16_t serialBytesRxTx = 0; 

static constexpr uint16_t SERIAL_TIMEOUT = 400; //!< Timeout threshold in milliseconds
uint32_t serialReceiveStartTime = 0; //!< The time in milliseconds at which the serial receive started. Used for calculating whether a timeout has occurred

static FastCRC32 CRC32_serial; //!< Support accumulation of a CRC during non-blocking operations
static FastCRC32 CRC32_calibration; //!< Support accumulation of a CRC during calibration loads. Must be a separate instance to CRC32_serial due to calibration data being sent in multiple packets
using crc_t = uint32_t;

#ifdef COMMS_SD
#undef TS_SERIAL_BUFFER_SIZE
/** @brief Serial payload buffer must be significantly larger for boards that support SD logging.
 * 
 * Large enough to contain 4 sectors + overhead 
 */
#define TS_SERIAL_BUFFER_SIZE (2048 + 3)
static uint16_t SDcurrentDirChunk;
static uint32_t SDreadStartSector;
static uint32_t SDreadNumSectors;
static uint32_t SDreadCompletedSectors = 0;
#endif
static uint8_t serialPayload[TS_SERIAL_BUFFER_SIZE]; //!< Serial payload buffer. */
static uint16_t serialPayloadLength = 0; //!< How many bytes in serialPayload were received or sent */
Stream* pPrimarySerial;
static uint32_t deferEEPROMWritesStart = 0; //!< Time (µS) at which the current EEPROM write deferral began
static uint32_t deferEEPROMWritesDelay = 0; //!< How long (µS) after deferEEPROMWritesStart before page writing can resume
static constexpr uint32_t EEPROM_DEFER_DELAY = MICROS_PER_SEC; //1.0 second pause after large comms before writing to EEPROM

/** @brief Defer storage writes for @p delay_uS from now. */
static void setStorageWriteTimeout(uint32_t delay_uS) {
  deferEEPROMWritesStart = micros();
  deferEEPROMWritesDelay = delay_uS;
}

#if defined(CORE_AVR)
#pragma GCC push_options
// This minimizes RAM usage at no performance cost
#pragma GCC optimize ("Os") 
#endif

/** @brief Has the current receive operation timed out? */
bool isRxTimeout(void) 
{
  return hasIntervalElapsed(millis(), serialReceiveStartTime, SERIAL_TIMEOUT);
}

// ====================================== Endianness Support =============================

/**
 * @brief Flush all remaining bytes from the rx serial buffer
 */
void flushRXbuffer(void)
{
  while (primarySerial.available() > 0) { primarySerial.read(); }
}

/** @brief Reverse the byte order of a uint32_t
 * 
 * @attention noinline is needed to prevent enlarging callers stack frame, which in turn throws
 * off free ram reporting.
 * */
static __attribute__((noinline)) uint32_t reverse_bytes(uint32_t i)
{
  // Mask first so the shift operands are promoted to unsigned long (at least 32 bits).
  return  ((i & 0xff000000UL) >> 24U) |
          ((i & 0x0000ff00UL) << 8U) |
          ((i & 0x00ff0000UL) >> 8U) |
          ((i & 0x000000ffUL) << 24U);
}

// ====================================== Blocking IO Support ================================

void writeByteReliableBlocking(Stream &serial, byte value) 
{
  // Some platforms (I'm looking at you Teensy 3.5) do not mimic the Arduino 1.0
  // contract which synchronously blocks. 
  // https://github.com/PaulStoffregen/cores/blob/master/teensy3/usb_primarySerial.c#L215
  do
  {
    // LCOV_EXCL_BR_START
    // Hardware backpressure is outside the framed-stream tests.
    while (!serial.availableForWrite()) { /* Wait for the buffer to free up space */ }
    // LCOV_EXCL_BR_STOP
  } while (serial.write(value) != 1U);
}

// ====================================== Multibyte Primitive Type IO Support =============================

/** @brief Read from the serial port into the supplied buffer 
 * @attention The buffer is filled in reverse, since TS comms is little-endian.
*/
static void readSerialTimeout(char *buffer, size_t length) {
  // Teensy 3.5: Serial.available() should only be used as a boolean test
  // See https://www.pjrc.com/teensy/td_serial.html#singlebytepackets
  while( (length > 0U) && (!isRxTimeout()) )
  {
    if(primarySerial.available() != 0) { buffer[--length] = (byte)primarySerial.read(); } 
  }
}

/**
 * @brief Reads an integral type, timing out if necessary
 * 
 * @tparam TIntegral The integral type. E.g. uint16_t 
 */
template <typename TIntegral>
static __attribute__((noinline)) TIntegral readSerialIntegralTimeout(void) 
{
  // We use type punning to read into a buffer and convert to the appropriate type
  union {
    char raw[sizeof(TIntegral)];
    TIntegral value;
  } buffer;
  readSerialTimeout(buffer.raw, sizeof(buffer.raw));

  if(isRxTimeout()) {
    return TIntegral();
  }
  return buffer.value;
}

/** @brief Write a uint32_t to Serial 
 * @returns The value as transmitted on the wire
*/
static uint32_t serialWrite(Stream &serial, uint32_t value)
{
  const unsigned long wireValue = value;
  writeByteReliableBlocking(serial, (wireValue >> 24U) & 255UL);
  writeByteReliableBlocking(serial, (wireValue >> 16U) & 255UL);
  writeByteReliableBlocking(serial, (wireValue >> 8U) & 255UL);
  writeByteReliableBlocking(serial, wireValue & 255UL);
  // Callers use the returned byte-swapped value when accumulating the wire CRC.
  return reverse_bytes(value);
}

/** @brief Write a uint16_t to Serial */
static void serialWrite(Stream &serial, uint16_t value)
{
  writeByteReliableBlocking(serial, (value >> 8U) & 255U);
  writeByteReliableBlocking(serial, value & 255U);
}

// ====================================== Non-blocking IO Support =============================

/** @brief Send as much data as possible without blocking the caller
 * @return Number of bytes sent
 */
static uint16_t writeNonBlocking(const byte *buffer, size_t length)
{
  uint16_t bytesTransmitted = 0;

  while (bytesTransmitted<length 
        && primarySerial.availableForWrite() != 0 
        // Just in case
        && primarySerial.write(buffer[bytesTransmitted]) == 1)
  {
    bytesTransmitted++;
  }

  return bytesTransmitted;

  // This doesn't work on Teensy.
  // See https://github.com/PaulStoffregen/cores/issues/10#issuecomment-61514955
  // size_t capacity = min((size_t)Serial.availableForWrite(), length);
  // return Serial.write(buffer, capacity);
}

/** @brief Write a uint32_t to Serial without blocking the caller
 * @return Number of bytes sent
 */
static size_t writeNonBlocking(size_t start, uint32_t value)
{
  value = reverse_bytes(value);
  const byte *pBuffer = (const byte*)&value;
  return writeNonBlocking(pBuffer+start, sizeof(value)-start); //cppcheck-suppress misra-c2012-17.2
}


/** @brief Send the buffer, followed by it's CRC
 * 
 * This is supposed to be called multiple times for the same buffer until
 * it's all sent.
 * 
 * @param buffer The buffer
 * @param start Index into the buffer to start sending at. [0, length)
 * @param length Total size of the buffer
 * @return Cumulative total number of bytes written . I.e. the next start value
 */
static uint16_t sendBufferAndCrcNonBlocking(const byte *buffer, size_t start, size_t length)
{
  if (start<length)
  {
    start = start + writeNonBlocking(buffer+start, length-start);
  }
  
  if (start>=length && start<length+sizeof(crc_t))
  {
    start = start + writeNonBlocking(start-length, CRC32_serial.crc32(buffer, length));
  }

  return start;
}

/** @brief Start sending the shared serialPayload buffer.
 * 
 * ::serialStatusFlag will be signal the result of the send:<br>
 * ::serialStatusFlag == SERIAL_INACTIVE: send is complete <br>
 * ::serialStatusFlag == SERIAL_TRANSMIT_INPROGRESS: partial send, subsequent calls to continueSerialTransmission
 * will finish sending serialPayload
 * 
 * @param payloadLength How many bytes to send [0, sizeof(serialPayload))
*/
static void sendSerialPayloadNonBlocking(uint16_t payloadLength)
{
  //Start new transmission session
  serialStatusFlag = SERIAL_TRANSMIT_INPROGRESS;
  serialWrite(primarySerial, payloadLength);
  serialPayloadLength = payloadLength;
  serialBytesRxTx = sendBufferAndCrcNonBlocking(serialPayload, 0, payloadLength);
  serialStatusFlag = serialBytesRxTx==payloadLength+sizeof(crc_t) ? SERIAL_INACTIVE : SERIAL_TRANSMIT_INPROGRESS;
}

// ====================================== TS Message Support =============================

/** @brief Send a message to TS containing only a return code.
 * 
 * This is used when TS asks for an action to happen (E.g. start a logger) or
 * to signal an error condition to TS
 * 
 * @attention This is a blocking operation
 */
static void sendReturnCodeMsg(byte returnCode)
{
  serialWrite(primarySerial, (uint16_t)sizeof(returnCode));
  writeByteReliableBlocking(primarySerial, returnCode);
  (void)serialWrite(primarySerial, CRC32_serial.crc32(&returnCode, sizeof(returnCode)));
}

// ====================================== Command/Action Support =============================

// The functions in this section are abstracted out to prevent enlarging callers stack frame,
// which in turn throws off free ram reporting.

/** @brief Add two 16-bit values in 32-bit arithmetic so the sum cannot wrap.
 *
 * On AVR `int` is 16-bit, so `a + b` for two uint16_t operands is evaluated at
 * 16 bits and can overflow. Widening to uint32_t first guarantees an exact sum,
 * which matters when the result is used in a bounds check against attacker-supplied
 * offset/length values.
 */
static inline uint32_t addWithoutOverflow(uint16_t a, uint16_t b) {
  return (uint32_t)a + (uint32_t)b;
}

/**
 * @brief Update a pages contents from a buffer
 * 
 * @param pageNum The index of the page to update
 * @param offset Offset into the page
 * @param buffer The buffer to read from
 * @param length The buffer length
 * @return true if page updated successfully
 * @return false if page cannot be updated
 */
static bool updatePageValues(uint8_t pageNum, uint16_t offset, const byte *buffer, uint16_t length)
{
  if ( addWithoutOverflow(offset, length) <= getPageSize(pageNum) )
  {
    for(uint16_t i = 0; i < length; i++)
    {
      setPageValue(pageNum, (offset + i), buffer[i]);
    }
    setStorageWriteTimeout(EEPROM_DEFER_DELAY);
    return true;
  }

  return false;
}

/**
 * @brief Loads a pages contents into a buffer
 * 
 * @param pageNum The index of the page to update
 * @param offset Offset into the page
 * @param buffer The buffer to read from
 * @param length The buffer length
 */
static void loadPageValuesToBuffer(uint8_t pageNum, uint16_t offset, byte *buffer, uint16_t length)
{
  for(uint16_t i = 0; i < length; i++)
  {
    buffer[i] = getPageValue(pageNum, offset + i);
  }
}

/** @brief Send a status record back to tuning/logging SW.
 * This will "live" information from @ref currentStatus struct.
 * @param offset - Start field number
 * @param packetLength - Length of actual message (after possible ack/confirm headers)
 * E.g. tuning sw command 'A' (Send all values) will send data from field number 0, LOG_ENTRY_SIZE fields.
 */
static void generateLiveValues(uint16_t offset, uint16_t packetLength)
{  
  if(firstCommsRequest) 
  { 
    firstCommsRequest = false;
    currentStatus.secl = 0; 
  }

  serialPayload[0] = SERIAL_RC_OK;
  for(uint16_t x=0; x<packetLength; x++)
  {
    serialPayload[x+1U] = getTSLogEntry(offset+x); 
  }
  // Reset any flags that are being used to trigger page refreshes
  currentStatus.vssUiRefresh = false;
}

// Abstract the FastCrC32 functions 
// - they have have very slight differences in signatures, which causes the Arduino
// compiler to fail for some boards (the Platform IO compiler works fine though)
static inline uint32_t initializeCrc(uint8_t buffer) {
  return CRC32_calibration.crc32(&buffer, 1U);
}
static inline uint32_t updateCrc(uint8_t buffer) {
  return CRC32_calibration.crc32_upd(&buffer, 1U);
}

/**
 * @brief Update the oxygen sensor table from serialPayload
 * 
 * @param offset Offset into serialPayload and the table
 * @param chunkSize Number of bytes available in serialPayload
 */
static void loadO2CalibrationChunk(uint16_t offset, uint16_t chunkSize)
{
  using pCrcCalc = uint32_t (*)(uint8_t);
  // First pass through the loop, we need to INITIALIZE the CRC
  pCrcCalc pCrcFun = offset==0U ? &initializeCrc : &updateCrc;
  uint32_t calibrationCRC = 0U;

  //Read through the current chunk (Should be 256 bytes long)
  // Note there are 2 loops here: 
  //    [x, chunkSize)
  //    [offset, offset+chunkSize)
  for(uint16_t x = 0; x < chunkSize; ++x, ++offset)
  {
    //TS sends a total of 1024 bytes of calibration data, broken up into 256 byte chunks
    //As we're using an interpolated 2D table, we only need to store 32 values out of this 1024
    if( (x % 32U) == 0U )
    {
      o2CalibrationTable.values[offset/32U] = serialPayload[x+7U]; //O2 table stores 8 bit values
      o2CalibrationTable.axis[offset/32U]   = offset;
    }

    //Update the CRC
    calibrationCRC = (*pCrcFun)(serialPayload[x+7U]);
    // Subsequent passes through the loop, we need to UPDATE the CRC
    pCrcFun = &updateCrc;
  }
 
  if( offset >= 1023U ) 
  {
    //All chunks have been received (1024 values). Finalise the CRC and burn to EEPROM
    saveCalibrationCrc(SensorCalibrationTable::O2Sensor, calibrationCRC);
    saveCalibrationTable(SensorCalibrationTable::O2Sensor);
  }
}

/**
 * @brief Convert 2 bytes into an offset temperature in degrees Celsius
 * @attention Returned value will be in storage temperatures
 */
static uint8_t toTemperature(byte lo, byte hi)
{
  int16_t tempValue = (int16_t)(word(hi, lo)); //Combine the 2 bytes into a single, signed 16-bit value
  tempValue = tempValue / 10; //TS sends values multiplied by 10 so divide back to whole degrees. 
  tempValue = ((tempValue - 32) * 5) / 9; //Convert from F to C
  //Apply the temp offset and check that it results in all values being positive
  return (std::max)( temperatureAddOffset(tempValue), (uint8_t)0U );
}

/**
 * @brief Update a temperature calibration table from serialPayload
  * 
 * @param calibrationLength The chunk size received from TS
 * @param calibrationPage Index of the table
 * @param values The table values
 * @param bins The table bin values
 */
static void processTemperatureCalibrationTableUpdate(uint16_t calibrationLength, SensorCalibrationTable calibrationPage, uint8_t *values, uint16_t *bins)
{
  //Temperature calibrations are sent as 32 16-bit values
  if(calibrationLength == 64U)
  {
    for (uint16_t x = 0; x < 32U; x++)
    {
      values[x] = toTemperature(serialPayload[(2U * x) + 7U], serialPayload[(2U * x) + 8U]);
      bins[x] = (x * 33U); // 0*33=0 to 31*33=1023
    }
    saveCalibrationCrc(calibrationPage, CRC32_serial.crc32(&serialPayload[7], 64));
    saveCalibrationTable(calibrationPage);
    sendReturnCodeMsg(SERIAL_RC_OK);
  }
  else 
  { 
    sendReturnCodeMsg(SERIAL_RC_RANGE_ERR); 
  }
}

// ====================================== End Internal Functions =============================


static void processReceivedFrame(uint32_t incomingCrc)
{
  if ((serialPayloadLength == 0U) || (serialPayloadLength > _countof(serialPayload)))
  {
    sendReturnCodeMsg(SERIAL_RC_RANGE_ERR);
  }
  else if (incomingCrc == CRC32_serial.crc32(serialPayload, serialPayloadLength))
  {
    //CRC is correct. Process the command
    processSerialCommand();
    currentStatus.allowLegacyComms = false; //Lock out legacy commands until next power cycle
  }
  else {
    //CRC Error. Need to send an error message
    sendReturnCodeMsg(SERIAL_RC_CRC_ERR);
    flushRXbuffer();
  }
}

/** Processes the incoming data on the serial buffer based on the command sent.
Can be either data for a new command or a continuation of data for command that is already in progress:

Commands are single byte (letter symbol) commands.
*/
void serialReceive(void)
{
  //Check for an existing legacy command in progress
  if(serialStatusFlag==SERIAL_COMMAND_INPROGRESS_LEGACY)
  {
    legacySerialCommand();
    return;
  }

  if (primarySerial.available()!=0 && serialStatusFlag == SERIAL_INACTIVE)
  { 
    //New command received
    //Need at least 2 bytes to read the length of the command
    byte highByte = (byte)primarySerial.peek();

    //Check for DTR reset byte. This is sent by Windows upon initial connection and causes issues if treated as the first real byte. It should simply be ignored. See https://github.com/speeduino/speeduino/issues/1112
    if(highByte == 0xF0) { primarySerial.read(); return; }

    //Check if the command is legacy using the call/response mechanism
    if(highByte == 'F')
    {
      //F command is always allowed as it provides the initial serial protocol version. 
      legacySerialCommand();
      return;
    }
    else if( (((highByte >= 'A') && (highByte <= 'z')) || (highByte == '?')) && (currentStatus.allowLegacyComms) )
    {
      //Handle legacy cases here
      legacySerialCommand();
      return;
    }
    else
    {
      serialReceiveStartTime = millis();
      serialPayloadLength = readSerialIntegralTimeout<uint16_t>();
      if (!isRxTimeout()) 
      {
        serialBytesRxTx = 0U;
        serialStatusFlag = SERIAL_RECEIVE_INPROGRESS; //Flag the serial receive as being in progress
      }
    }
  }

  //If there is a serial receive in progress, read as much from the buffer as possible or until we receive all bytes
  while( (primarySerial.available() > 0) && (serialStatusFlag == SERIAL_RECEIVE_INPROGRESS) )
  {
    if (serialBytesRxTx < serialPayloadLength)
    {
      const byte received = (byte)primarySerial.read();
      // Drain an oversized frame without writing outside the payload buffer.
      // Keeping its declared length preserves framing across receive calls.
      if (serialPayloadLength <= _countof(serialPayload)) { serialPayload[serialBytesRxTx] = received; }
      ++serialBytesRxTx;
    }
    else
    {
      uint32_t incomingCrc = readSerialIntegralTimeout<uint32_t>();
      serialStatusFlag = SERIAL_INACTIVE; //The serial receive is now complete

      if (!isRxTimeout()) // CRC read can timeout also!
      {
        processReceivedFrame(incomingCrc);
      }
      // else timeout - code below will kick in.
    }
  } //Data in serial buffer and serial receive in progress

  //Check for a timeout
  if( isRxTimeout() )
  {
    serialStatusFlag = SERIAL_INACTIVE; //Reset the serial receive

    flushRXbuffer();
    sendReturnCodeMsg(SERIAL_RC_TIMEOUT);
  } //Timeout
}

void serialTransmit(void)
{
  switch (serialStatusFlag)
  {
    case SERIAL_TRANSMIT_INPROGRESS_LEGACY:
      sendValues(logItemsTransmitted, inProgressLength, SEND_OUTPUT_CHANNELS, Serial, serialStatusFlag);
      break;

    case SERIAL_TRANSMIT_TOOTH_INPROGRESS:
      sendToothLog(primarySerial);
      break;

    case SERIAL_TRANSMIT_TOOTH_INPROGRESS_LEGACY:
      sendToothLog_legacy(logItemsTransmitted);
      break;

    case SERIAL_TRANSMIT_COMPOSITE_INPROGRESS:
      sendCompositeLog(primarySerial);
      break;

    case SERIAL_TRANSMIT_INPROGRESS:
      serialBytesRxTx = sendBufferAndCrcNonBlocking(serialPayload, serialBytesRxTx, serialPayloadLength);
      serialStatusFlag = serialBytesRxTx==serialPayloadLength+sizeof(crc_t) ? SERIAL_INACTIVE : SERIAL_TRANSMIT_INPROGRESS;
      break;

    default: // Nothing to do
      break;
  }
}

static void burnSinglePage(uint8_t page)
{
  if( storageWriteTimeoutExpired()) { 
    savePage(page); 
  } else { 
    setEepromWritePending(true); 
  }
}

// Minimum header size, including the command byte. Check before reading fields.
static uint8_t minimumCommandLength(byte command)
{
  switch (command)
  {
    case 'b': case 'B': case 'd': case 'E': case 'k': return 3U;
    case 'M': case 'p': case 'r': case 't': case 'w': return 7U;
    default: return 1U;
  }
}

#ifdef COMMS_SD
static uint8_t minimumSdWriteLength(uint8_t command, uint16_t arg1, uint16_t arg2)
{
  if (command == SD_RTC_PAGE)
  {
    return ((arg1 == SD_RTC_WRITE_ARG1) && (arg2 == SD_RTC_WRITE_ARG2)) ? 15U : 7U;
  }
  if (command != SD_READWRITE_PAGE) { return 7U; }
  if ((arg1 == SD_WRITE_DO_ARG1) && (arg2 == SD_WRITE_DO_ARG2)) { return 8U; }
  if ((arg1 == SD_WRITE_DIR_ARG1) && (arg2 == SD_WRITE_DIR_ARG2)) { return 9U; }
  if ((arg1 == SD_WRITE_READ_SEC_ARG1) && (arg2 == SD_WRITE_READ_SEC_ARG2)) { return 11U; }
  if ((arg1 == SD_ERASEFILE_ARG1) && (arg2 == SD_ERASEFILE_ARG2)) { return 11U; }
  if ((arg1 == SD_WRITE_COMP_ARG1) && (arg2 == SD_WRITE_COMP_ARG2)) { return 15U; }
  return 7U;
}
#endif

void processSerialCommand(void)
{
  if ((serialPayloadLength == 0U) || (serialPayloadLength < minimumCommandLength(serialPayload[0])))
  {
    sendReturnCodeMsg(SERIAL_RC_RANGE_ERR);
    return;
  }
  switch (serialPayload[0])
  {

    case 'A': // send x bytes of realtime values in legacy support format
      generateLiveValues(0, LOG_ENTRY_SIZE); 
      break;

    case 'b': // New EEPROM burn command to only burn a single page at a time 
      burnSinglePage(serialPayload[2]);     
      sendReturnCodeMsg(SERIAL_RC_BURN_OK);
      break;

    case 'B': // Same as above, but for the comms compat mode. Slows down the burn rate and increases the defer time
      currentStatus.commCompat = true; //Force the compat mode
      deferEEPROMWritesDelay += EEPROM_DEFER_DELAY/4U; //Add 25% more to the EEPROM defer time
      burnSinglePage(serialPayload[2]);      
      sendReturnCodeMsg(SERIAL_RC_BURN_OK);
      break;

    case 'C': // test communications. This is used by Tunerstudio to see whether there is an ECU on a given serial port
      (void)memcpy_P(serialPayload, testCommsResponse, sizeof(testCommsResponse) );
      sendSerialPayloadNonBlocking(sizeof(testCommsResponse));
      break;

    case 'd': // Send a CRC32 hash of a given page
    {
      uint32_t CRC32_val = reverse_bytes(calculatePageCRC32( serialPayload[2] ));

      serialPayload[0] = SERIAL_RC_OK;
      (void)memcpy(&serialPayload[1], (byte*)&CRC32_val, sizeof(CRC32_val));
      sendSerialPayloadNonBlocking(5);      
      break;
    }

    case 'E': // receive command button commands
      (void)handleTsCommand(word(serialPayload[1], serialPayload[2]), currentStatus, configPage2);
      sendReturnCodeMsg(SERIAL_RC_OK);
      break;

    case 'f': //Send serial capability details
      serialPayload[0] = SERIAL_RC_OK;
      serialPayload[1] = 2; //Serial protocol version
      serialPayload[2] = highByte(BLOCKING_FACTOR);
      serialPayload[3] = lowByte(BLOCKING_FACTOR);
      serialPayload[4] = highByte(TABLE_BLOCKING_FACTOR);
      serialPayload[5] = lowByte(TABLE_BLOCKING_FACTOR);
      
      sendSerialPayloadNonBlocking(6);
      break;

    case 'F': // send serial protocol version
      (void)memcpy_P(serialPayload, serialVersion, sizeof(serialVersion) );
      sendSerialPayloadNonBlocking(sizeof(serialVersion));
      break;

    case 'H': //Start the tooth logger
      startToothLogger();
      sendReturnCodeMsg(SERIAL_RC_OK);
      break;

    case 'h': //Stop the tooth logger
      stopToothLogger();
      sendReturnCodeMsg(SERIAL_RC_OK);
      break;

    case 'I': // send CAN ID
      (void)memcpy_P(serialPayload, canId, sizeof(canId) );
      sendSerialPayloadNonBlocking(sizeof(serialVersion));
      break;

    case 'J': //Start the composite logger
      startCompositeLogger();
      sendReturnCodeMsg(SERIAL_RC_OK);
      break;

    case 'j': //Stop the composite logger
      stopCompositeLogger();
      sendReturnCodeMsg(SERIAL_RC_OK);
      break;

    case 'k': //Send CRC values for the calibration pages
    {
      uint32_t CRC32_val = reverse_bytes(loadCalibrationCrc((SensorCalibrationTable)serialPayload[2])); //Get the CRC for the requested page

      serialPayload[0] = SERIAL_RC_OK;
      (void)memcpy(&serialPayload[1], (byte*)&CRC32_val, sizeof(CRC32_val));
      sendSerialPayloadNonBlocking(5);
      break;
    }

    case 'M':
    {
      //New write command
      //7 bytes required:
      //2 - Page identifier
      //2 - offset
      //2 - Length
      //1 - 1st New value
      const uint16_t length = word(serialPayload[6], serialPayload[5]);
      if ((length <= (serialPayloadLength - 7U)) &&
          updatePageValues(serialPayload[2], word(serialPayload[4], serialPayload[3]), &serialPayload[7], length))
      {
        sendReturnCodeMsg(SERIAL_RC_OK);    
      }
      else
      {
        //This should never happen, but just in case
        sendReturnCodeMsg(SERIAL_RC_RANGE_ERR);
      }
      break;
    }  

    case 'O': //Start the composite logger 2nd cam (teritary)
      startCompositeLoggerTertiary();
      sendReturnCodeMsg(SERIAL_RC_OK);
      break;

    case 'o': //Stop the composite logger 2nd cam (tertiary)
      stopCompositeLoggerTertiary();
      sendReturnCodeMsg(SERIAL_RC_OK);
      break;

    case 'X': //Start the composite logger 2nd cam (teritary)
      startCompositeLoggerCams();
      sendReturnCodeMsg(SERIAL_RC_OK);
      break;

    case 'x': //Stop the composite logger 2nd cam (tertiary)
      stopCompositeLoggerCams();
      sendReturnCodeMsg(SERIAL_RC_OK);
      break;

    /*
    * New method for sending page values (MS command equivalent is 'r')
    */
    case 'p':
    {
      //6 bytes required:
      //2 - Page identifier
      //2 - offset
      //2 - Length
      uint16_t length = word(serialPayload[6], serialPayload[5]);

      if (length < _countof(serialPayload))
      {
        //Setup the transmit buffer
        serialPayload[0] = SERIAL_RC_OK;
        loadPageValuesToBuffer(serialPayload[2], word(serialPayload[4], serialPayload[3]), &serialPayload[1], length);
        sendSerialPayloadNonBlocking(length + 1U);
      }
      else
      {
        sendReturnCodeMsg(SERIAL_RC_RANGE_ERR);
      }
      break;
    }

    case 'Q': // send code version
      (void)memcpy_P(serialPayload, codeVersion, sizeof(codeVersion) );
      sendSerialPayloadNonBlocking(sizeof(codeVersion));
      break;

    case 'r': //New format for the optimised OutputChannels
    {
      uint8_t cmd = serialPayload[2];
      uint16_t offset = word(serialPayload[4], serialPayload[3]);
      uint16_t length = word(serialPayload[6], serialPayload[5]);
#ifdef COMMS_SD     
      uint16_t SD_arg1 = word(serialPayload[3], serialPayload[4]);
      uint16_t SD_arg2 = word(serialPayload[5], serialPayload[6]);
#endif

      if(cmd == SEND_OUTPUT_CHANNELS) //Send output channels command 0x30 is 48dec
      {
        if (length < _countof(serialPayload))
        {
          generateLiveValues(offset, length);
          sendSerialPayloadNonBlocking(length + 1U);
        }
        else
        {
          sendReturnCodeMsg(SERIAL_RC_RANGE_ERR);
        }
      }
      else if(cmd == 0x0fU)
      {
        //Request for signature
        (void)memcpy_P(serialPayload, codeVersion, sizeof(codeVersion) );
        sendSerialPayloadNonBlocking(sizeof(codeVersion));
      }
#ifdef COMMS_SD
      else if(cmd == SD_RTC_PAGE) //Request to read SD card RTC
      {
        serialPayload[0] = SERIAL_RC_OK;
        serialPayload[1] = rtc_getSecond(); //Seconds
        serialPayload[2] = rtc_getMinute(); //Minutes
        serialPayload[3] = rtc_getHour(); //Hours
        serialPayload[4] = rtc_getDOW(); //Day of week
        serialPayload[5] = rtc_getDay(); //Day of month
        serialPayload[6] = rtc_getMonth(); //Month
        serialPayload[7] = highByte(rtc_getYear()); //Year
        serialPayload[8] = lowByte(rtc_getYear()); //Year
        sendSerialPayloadNonBlocking(9);
      }
      else if(cmd == SD_READWRITE_PAGE) //Request SD card extended parameters
      {
        //SD read commands use the offset and length fields to indicate the request type
        if((SD_arg1 == SD_READ_STAT_ARG1) && (SD_arg2 == SD_READ_STAT_ARG2))
        {
          //Read the status of the SD card
          
          serialPayload[0] = SERIAL_RC_OK;

          serialPayload[1] = buildSdCardStatus(currentStatus);
          serialPayload[2] = 0; //Error code
 
          //Sector size = 512
          serialPayload[3] = 2;
          serialPayload[4] = 0;

          //Max blocks (4 bytes)
          uint32_t sectors = sectorCount();
          serialPayload[5] = ((sectors >> 24) & 255);
          serialPayload[6] = ((sectors >> 16) & 255);
          serialPayload[7] = ((sectors >> 8) & 255);
          serialPayload[8] = (sectors & 255);

          //Max roots (Number of files)
          uint16_t numLogFiles = getNextSDLogFileNumber() - 2; // -1 because this returns the NEXT file name not the current one and -1 because TS expects a 0 based index
          serialPayload[9] = highByte(numLogFiles);
          serialPayload[10] = lowByte(numLogFiles);

          //Dir Start (4 bytes)
          serialPayload[11] = 0;
          serialPayload[12] = 0;
          serialPayload[13] = 0;
          serialPayload[14] = 0;

          //Unknown purpose for last 2 bytes
          serialPayload[15] = 0;
          serialPayload[16] = 0;

          sendSerialPayloadNonBlocking(17);

        }
        else if((SD_arg1 == SD_READ_DIR_ARG1) && (SD_arg2 == SD_READ_DIR_ARG2))
        {
          //Send file details
          serialPayload[0] = SERIAL_RC_OK;

          uint16_t logFileNumber = (SDcurrentDirChunk * 16) + 1;
          uint8_t filesInCurrentChunk = 0;
          uint16_t payloadIndex = 1;
          while((filesInCurrentChunk < 16) && (getSDLogFileDetails(&serialPayload[payloadIndex], logFileNumber) == true))
          {
            logFileNumber++;
            filesInCurrentChunk++;
            payloadIndex += 32;
          }
          serialPayload[payloadIndex] = lowByte(SDcurrentDirChunk);
          serialPayload[payloadIndex + 1] = highByte(SDcurrentDirChunk);

          sendSerialPayloadNonBlocking(payloadIndex + 2);
        }
      }
      else if(cmd == SD_READFILE_PAGE)
      {
        //Fetch data from file
        if(SD_arg2 == SD_READ_COMP_ARG2)
        {
          //arg1 is the block number to return
          serialPayload[0] = SERIAL_RC_OK;
          serialPayload[1] = highByte(SD_arg1);
          serialPayload[2] = lowByte(SD_arg1);

          uint32_t currentSector = SDreadStartSector + (SD_arg1 * 4);
          
          int32_t numSectorsToSend = 0;
          if(SDreadNumSectors > SDreadCompletedSectors)
          {
            numSectorsToSend = SDreadNumSectors - SDreadCompletedSectors;
            if(numSectorsToSend > 4) //Maximum of 4 sectors at a time
            {
              numSectorsToSend = 4;
            }
          }
          SDreadCompletedSectors += numSectorsToSend;
          
          if(numSectorsToSend <= 0) { sendReturnCodeMsg(SERIAL_RC_OK); }
          else
          {
            readSDSectors(&serialPayload[3], currentSector, numSectorsToSend); 
            sendSerialPayloadNonBlocking(numSectorsToSend * SD_SECTOR_SIZE + 3);
          }
        }
      }
#endif
      else
      {
        //No other r/ commands should be called
      }
      break;
    }

    case 'S': // send code version
      (void)memcpy_P(serialPayload, productString, sizeof(productString) );
      sendSerialPayloadNonBlocking(sizeof(productString));
      currentStatus.secl = 0; //This is required in TS3 due to its stricter timings
      break;

    case 'T': //Send 256 tooth log entries to Tuner Studios tooth logger
      logItemsTransmitted = 0;
      if(currentStatus.toothLogEnabled == true) { sendToothLog(primarySerial); } //Sends tooth log values as ints
      else if (currentStatus.compositeTriggerUsed > 0U) { sendCompositeLog(primarySerial); }
      else { /* MISRA no-op */ }
      break;

    case 't': // receive new Calibration info. Command structure: "t", <tble_idx> <data array>.
    {
      SensorCalibrationTable cmd = (SensorCalibrationTable)serialPayload[2];
      uint16_t offset = word(serialPayload[3], serialPayload[4]);
      uint16_t calibrationLength = word(serialPayload[5], serialPayload[6]); // Should be 256

      // Validate source bytes before either calibration path can alter tables/storage.
      if (calibrationLength > (serialPayloadLength - 7U))
      {
        sendReturnCodeMsg(SERIAL_RC_RANGE_ERR);
        break;
      }
      if(cmd == SensorCalibrationTable::O2Sensor)
      {
        // TS sends a 1024-byte calibration domain in chunks. Widen before adding
        // because uint16_t arithmetic wraps on AVR.
        if ((calibrationLength == 0U) || (addWithoutOverflow(offset, calibrationLength) > 1024U))
        {
          sendReturnCodeMsg(SERIAL_RC_RANGE_ERR);
          break;
        }
        loadO2CalibrationChunk(offset, calibrationLength);
        sendReturnCodeMsg(SERIAL_RC_OK);
        primarySerial.flush(); //This is safe because engine is assumed to not be running during calibration
      }
      else if(cmd == SensorCalibrationTable::IntakeAirTempSensor)
      {
        processTemperatureCalibrationTableUpdate(calibrationLength, cmd, iatCalibrationTable.values, iatCalibrationTable.axis);
      }
      else if(cmd == SensorCalibrationTable::CoolantSensor)
      {
        processTemperatureCalibrationTableUpdate(calibrationLength, cmd, cltCalibrationTable.values, cltCalibrationTable.axis);
      }
      else
      {
        sendReturnCodeMsg(SERIAL_RC_RANGE_ERR);
      }
      break;
    }

    case 'U': //User wants to reset the Arduino (probably for FW update)
      if (getResetControlMode() != ResetControlMode::Disabled)
      {
      #ifndef SMALL_FLASH_MODE
        if (serialStatusFlag == SERIAL_INACTIVE) { primarySerial.println(F("Comms halted. Next byte will reset the Arduino.")); }
      #endif

        while (primarySerial.available() == 0) { }
        digitalWrite(pinNumbers.pinResetControl, LOW);
      }
      else
      {
      #ifndef SMALL_FLASH_MODE
        if (serialStatusFlag == SERIAL_INACTIVE) { primarySerial.println(F("Reset control is currently disabled.")); }
      #endif
      }
      break;

    case 'w':
    {
#ifdef COMMS_SD
      uint8_t cmd = serialPayload[2];
      uint16_t SD_arg1 = word(serialPayload[3], serialPayload[4]);
      uint16_t SD_arg2 = word(serialPayload[5], serialPayload[6]);
      if (serialPayloadLength < minimumSdWriteLength(cmd, SD_arg1, SD_arg2))
      {
        sendReturnCodeMsg(SERIAL_RC_RANGE_ERR);
        break;
      }
      if(cmd == SD_READWRITE_PAGE)
        { 
          if((SD_arg1 == SD_WRITE_DO_ARG1) && (SD_arg2 == SD_WRITE_DO_ARG2))
          {
            /*
            SD DO command. Single byte of data where the commands are:
            0 Reset
            1 Reset
            2 Stop logging
            3 Start logging
            4 Load status variable
            5 Init SD card
            */
            uint8_t command = serialPayload[7];
            if(command == 2) { endSDLogging(); manualLogActive = false; }
            else if(command == 3) { beginSDLogging(); manualLogActive = true; }
            else if(command == 4) { setTS_SD_status(); }
            //else if(command == 5) { initSD(); }
            
            sendReturnCodeMsg(SERIAL_RC_OK);
          }
          else if((SD_arg1 == SD_WRITE_DIR_ARG1) && (SD_arg2 == SD_WRITE_DIR_ARG2))
          {
            //Begin SD directory read. Value in payload represents the directory chunk to read
            //Directory chunks are each 16 files long
            SDcurrentDirChunk = word(serialPayload[7], serialPayload[8]);
            sendReturnCodeMsg(SERIAL_RC_OK);
          }
          else if((SD_arg1 == SD_WRITE_READ_SEC_ARG1) && (SD_arg2 == SD_WRITE_READ_SEC_ARG2))
          {
            //Read sector Init? Unsure what this is meant to do however it is sent at the beginning of a Card Format request and requires an OK response
            //Provided the sector being requested is x0 x0 x0 x0, we treat this as a SD Card format request
            if( (serialPayload[7] == 0) && (serialPayload[8] == 0) && (serialPayload[9] == 0) && (serialPayload[10] == 0) )
            {
              //SD Card format request
              formatExFat();
            }
            sendReturnCodeMsg(SERIAL_RC_OK);
          }
          else if((SD_arg1 == SD_WRITE_WRITE_SEC_ARG1) && (SD_arg2 == SD_WRITE_WRITE_SEC_ARG2))
          {
            //SD write sector command
          }
          else if((SD_arg1 == SD_ERASEFILE_ARG1) && (SD_arg2 == SD_ERASEFILE_ARG2))
          {
            //Erase file command
            //We just need the 4 ASCII characters of the file name
            char log1 = serialPayload[7];
            char log2 = serialPayload[8];
            char log3 = serialPayload[9];
            char log4 = serialPayload[10];

            deleteLogFile(log1, log2, log3, log4);
            sendReturnCodeMsg(SERIAL_RC_OK);
          }
          else if((SD_arg1 == SD_SPD_TEST_ARG1) && (SD_arg2 == SD_SPD_TEST_ARG2))
          {
            //Perform a speed test on the SD card
            //First 4 bytes are the sector number to write to
            #if 0
            TODO: Need to write test routine
            uint32_t sector;
            uint8_t sector1 = serialPayload[7];
            uint8_t sector2 = serialPayload[8];
            uint8_t sector3 = serialPayload[9];
            uint8_t sector4 = serialPayload[10];
            sector = (sector1 << 24) | (sector2 << 16) | (sector3 << 8) | sector4;


            //Last 4 bytes are the number of sectors to test
            uint32_t testSize;
            uint8_t testSize1 = serialPayload[11];
            uint8_t testSize2 = serialPayload[12];
            uint8_t testSize3 = serialPayload[13];
            uint8_t testSize4 = serialPayload[14];
            testSize = (testSize1 << 24) | (testSize2 << 16) | (testSize3 << 8) | testSize4; 
            #endif

            sendReturnCodeMsg(SERIAL_RC_OK);

          }
          else if((SD_arg1 == SD_WRITE_COMP_ARG1) && (SD_arg2 == SD_WRITE_COMP_ARG2))
          {
            //Prepare to read a 2024 byte chunk of data from the SD card
            uint8_t sector1 = serialPayload[7];
            uint8_t sector2 = serialPayload[8];
            uint8_t sector3 = serialPayload[9];
            uint8_t sector4 = serialPayload[10];
            //SDreadStartSector = (sector1 << 24) | (sector2 << 16) | (sector3 << 8) | sector4;
            SDreadStartSector = (sector4 << 24) | (sector3 << 16) | (sector2 << 8) | sector1;
            //SDreadStartSector = sector4 | (sector3 << 8) | (sector2 << 16) | (sector1 << 24);

            //Next 4 bytes are the number of sectors to write
            uint8_t sectorCount1 = serialPayload[11];
            uint8_t sectorCount2 = serialPayload[12];
            uint8_t sectorCount3 = serialPayload[13];
            uint8_t sectorCount4 = serialPayload[14];
            SDreadNumSectors = (sectorCount1 << 24) | (sectorCount2 << 16) | (sectorCount3 << 8) | sectorCount4;

            //Reset the sector counter
            SDreadCompletedSectors = 0;

            sendReturnCodeMsg(SERIAL_RC_OK);
          }
        }
        else if(cmd == SD_RTC_PAGE)
        {
          //Used for setting RTC settings
          if((SD_arg1 == SD_RTC_WRITE_ARG1) && (SD_arg2 == SD_RTC_WRITE_ARG2))
          {
            //Set the RTC date/time
            byte second = serialPayload[7];
            byte minute = serialPayload[8];
            byte hour = serialPayload[9];
            //byte dow = serialPayload[10]; //Not used
            byte day = serialPayload[11];
            byte month = serialPayload[12];
            uint16_t year = word(serialPayload[13], serialPayload[14]);
            rtc_setTime(second, minute, hour, day, month, year);
            sendReturnCodeMsg(SERIAL_RC_OK);
          }
        }
#endif
      break;
    }

    default:
      //Unknown command
      sendReturnCodeMsg(SERIAL_RC_UKWN_ERR);
      break;
  }
}

/** 
 * 
*/
TESTABLE_STATIC void sendToothLog(Stream &serial)
{
  //We need TOOTH_LOG_SIZE number of records to send to TunerStudio. If there aren't that many in the buffer then we just return and wait for the next call
  if (currentStatus.isToothLog1Full == false) 
  {
    //If the buffer is not yet full but TS has timed out, pad the rest of the buffer with 0s
    while(toothHistoryIndex < _countof(toothHistory))
    {
      toothHistory[toothHistoryIndex] = 0;
      toothHistoryIndex++;
    }
  }

  uint32_t CRC32_val = 0U;
  if(logItemsTransmitted == 0U)
  {
    //Transmit the size of the packet
    (void)serialWrite(serial, (uint16_t)(sizeof(toothHistory) + 1U)); //Size of the tooth log (uint32_t values) plus the return code
    //Begin new CRC hash
    const uint8_t returnCode = SERIAL_RC_OK;
    CRC32_val = CRC32_serial.crc32(&returnCode, 1);

    //Send the return code
    writeByteReliableBlocking(serial, returnCode);
  }
  
  for (; logItemsTransmitted < _countof(toothHistory); logItemsTransmitted++)
  {
    //Check whether the tx buffer still has space
    if(serial.availableForWrite() < 4) 
    { 
      //tx buffer is full. Store the current state so it can be resumed later
      serialStatusFlag = SERIAL_TRANSMIT_TOOTH_INPROGRESS;
      return;
    }

    //Transmit the tooth time
    uint32_t transmitted = serialWrite(serial, toothHistory[logItemsTransmitted]);
    CRC32_val = CRC32_serial.crc32_upd((const byte*)&transmitted, sizeof(transmitted));
  }
  currentStatus.isToothLog1Full = false;
  serialStatusFlag = SERIAL_INACTIVE;
  toothHistoryIndex = 0;
  logItemsTransmitted = 0;

  //Send the CRC
  (void)serialWrite(serial, CRC32_val);
}

TESTABLE_STATIC void sendCompositeLog(Stream &serial)
{
  if ( currentStatus.isToothLog1Full == false )
  {
    //If the buffer is not yet full but TS has timed out, pad the rest of the buffer with 0s
    while(toothHistoryIndex < _countof(toothHistory))
    {
      toothHistory[toothHistoryIndex] = toothHistoryIndex == 0U ? 0U : toothHistory[toothHistoryIndex-1U]; //Composite logger needs a realistic time value to display correctly. Copy the last value
      compositeLogHistory[toothHistoryIndex] = 0U;
      toothHistoryIndex++;
    }
  }

  uint32_t CRC32_val = 0;
  if(logItemsTransmitted == 0U)
  { 
    //Transmit the size of the packet
    (void)serialWrite(serial, (uint16_t)(sizeof(toothHistory) + sizeof(compositeLogHistory) + 1U)); //Size of the tooth log (uint32_t values) plus the return code
    
    //Begin new CRC hash
    const uint8_t returnCode = SERIAL_RC_OK;
    CRC32_val = CRC32_serial.crc32(&returnCode, 1);

    //Send the return code
    writeByteReliableBlocking(serial, returnCode);
  }

  for (; logItemsTransmitted < _countof(toothHistory); logItemsTransmitted++)
  {
    //Check whether the tx buffer still has space
    if((uint16_t)serial.availableForWrite() < sizeof(toothHistory[logItemsTransmitted])+sizeof(compositeLogHistory[logItemsTransmitted])) 
    { 
      //tx buffer is full. Store the current state so it can be resumed later
      serialStatusFlag = SERIAL_TRANSMIT_COMPOSITE_INPROGRESS;
      return;
    }

    uint32_t transmitted = serialWrite(serial, toothHistory[logItemsTransmitted]); //This combined runtime (in us) that the log was going for by this record
    (void)CRC32_serial.crc32_upd((const byte*)&transmitted, sizeof(transmitted));

    //The status byte (Indicates the trigger edge, whether it was a pri/sec pulse, the sync status)
    writeByteReliableBlocking(serial, compositeLogHistory[logItemsTransmitted]);
    CRC32_val = CRC32_serial.crc32_upd((const byte*)&compositeLogHistory[logItemsTransmitted], sizeof(compositeLogHistory[logItemsTransmitted]));
  }
  currentStatus.isToothLog1Full = false;
  toothHistoryIndex = 0;
  serialStatusFlag = SERIAL_INACTIVE;
  logItemsTransmitted = 0;

  //Send the CRC
  (void)serialWrite(serial, CRC32_val);
}

bool storageWriteTimeoutExpired(void) {
  return hasIntervalElapsed(micros(), deferEEPROMWritesStart, deferEEPROMWritesDelay);
}

#if defined(CORE_AVR)
#pragma GCC pop_options
#endif

///@}
