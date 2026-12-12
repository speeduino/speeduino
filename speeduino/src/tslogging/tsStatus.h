/**
 * @file 
 * @brief TunerStudio status logging
 */
#pragma once

#include "statuses.h"

constexpr uint8_t READABLE_LOG_ENTRY_SIZE = 98;

/** 
 * @brief Similar to the @ref getPrimaryTSLogEntry function, however this returns a full, unadjusted (ie human readable) log entry value.
 * 
 * @param logIndex The log index required. Note that this is NOT the byte number, but the index in the log
 * @return Raw, unadjusted value of the log entry. No offset or multiply is applied like it is with the TS log
 */
int16_t getMultiByteTSLogEntry(const statuses &current, uint8_t logIndex);

#if defined(FPU_MAX_SIZE) && FPU_MAX_SIZE >= 32
/** 
 * @brief An expansion to the @ref getMultiByteLogEntry function for systems that have an FPU. It will provide a floating point value for any parameter that this is appropriate for, otherwise will return the result of @ref getReadableLogEntry.
 * 
 * @param logIndex - The log index required. Note that this is NOT the byte number, but the index in the log
 * @return float value of the requested log entry. 
 */
float getReadableFloatTSLogEntry(const statuses &current, uint8_t logIndex);
#endif

constexpr uint8_t LOG_ENTRY_SIZE = 139; /**< The size of the live data packet. This MUST match ochBlockSize setting in the ini file */

/** 
 * @brief Returns a numbered byte-field (partial field in case of multi-byte fields) from "current status" structure in the format expected by TunerStudio
 * 
 * Notes on fields:
 * - Numbered field will be fields from @ref current, but not at all in the internal order of strct (e.g. field RPM value, number 14 will be
 *   2nd field in struct)
 * - The fields stored in multi-byte types will be accessed lowbyte and highbyte separately (e.g. PW1 will be broken into numbered byte-fields 75,76)
 * - Values have the value offsets and shifts expected by TunerStudio. They will not all be a 'human readable value'
 * @param logIndex byte-Field number. This is not the entry number (As some entries have multiple byets), but the byte number that is needed
 * @return Field value in 1 byte size struct fields or 1 byte partial value (chunk) on multibyte fields.
 */
byte getPrimaryTSLogEntry(const statuses &current, uint8_t logIndex);

constexpr uint8_t SECONDARY_LOG_ENTRY_SIZE = 122; /**< The size of the live data packet. This MUST match ochBlockSize setting in the ini file */

byte getSecondaryTSLogEntry(const statuses &current, uint8_t logIndex);

using pLogFunction_t = uint8_t (*)(const statuses &, uint8_t);

bool is2ByteEntry(uint8_t key);
