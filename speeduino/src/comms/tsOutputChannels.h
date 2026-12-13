/**
 * @file 
 * @brief TunerStudio status "log" getters
 * 
 * See the INI file [OutputChannels] section.
 */
#pragma once

#include "statuses.h"

#if defined(FPU_MAX_SIZE) && FPU_MAX_SIZE >= 32
/** 
 * @brief An expansion to the getMultiByteLogEntry() function for systems that have an FPU.
 * 
 * It will provide a floating point value for any parameter that this is appropriate for, otherwise 
 * will return the result of @ref getMultiByteLogEntry.
 * 
 * @param current Current state
 * @param logIndex The log index required. This is **NOT** the same index passed into getPrimaryTSLogEntry()
 * @return float value of the requested log entry. 
 */
float getReadableFloatTSLogEntry(const statuses &current, uint8_t logIndex);
#endif

/** @brief Total size of all **primary** output channels in bytes. This MUST match ochBlockSize setting in the ini file */
constexpr uint8_t TS_PRIMARY_OUTPUT_CHANNELS = 139;

/** 
 * @brief Extracts a byte that matches corresponding byte defined in the INI file [OutputChannels] section.
 * 
 * @note Return values have the value offsets and shifts expected by TunerStudio. They will not all be a human readable value
 * 
 * @param current Current state
 * @param logIndex Output channel byte index, [0, @ref TS_PRIMARY_OUTPUT_CHANNELS)
 * @return The **byte** as defined in the INI. Multi-byte state fields are chopped into partial fields, sub-byte fields are compressed into a byte
 */
byte getPrimaryTSLogEntry(const statuses &current, uint8_t logIndex);

/**
 * @brief Is the logIndex the initial byte of a 16-bit pair?
 * 
 * @param logIndex Output channel byte index **as passed into getPrimaryTSLogEntry()**
 */
bool is2ByteEntry(uint8_t logIndex);

/** @brief Total size of all **secondary** output channels in bytes. */
constexpr uint8_t TS_SECONDARY_LOG_COUNT = 123;

/**
 * @brief As per getPrimaryTSLogEntry(), but for the secondary channel
 * 
 * @param current Current state
 * @param logIndex Output channel byte index, [0, @ref TS_SECONDARY_LOG_COUNT)
 * @return The byte for the TS OutputChannel.
 */
byte getSecondaryTSLogEntry(const statuses &current, uint8_t logIndex);

using pLogFunction_t = decltype(getPrimaryTSLogEntry);