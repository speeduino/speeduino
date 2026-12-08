/** \file logger.h
 * @brief File for generating log files and meta data
 * @author Josh Stewart
 * 
 * This file contains functions for creating a log file for use with by TunerStudio directly or to be written to an SD card
 * 
 */

#ifndef LOGGER_H
#define LOGGER_H

#include "statuses.h"

constexpr uint8_t LOG_ENTRY_SIZE = 138; /**< The size of the live data packet. This MUST match ochBlockSize setting in the ini file */
byte getTSLogEntry(uint16_t byteNum);

constexpr uint8_t READABLE_LOG_ENTRY_SIZE = 98;
int16_t getReadableLogEntry(uint16_t logIndex);

float getReadableFloatLogEntry(uint16_t logIndex);

constexpr uint8_t SECONDARY_LOG_ENTRY_SIZE = 122; /**< The size of the live data packet. This MUST match ochBlockSize setting in the ini file */
uint8_t getLegacySecondarySerialLogEntry(uint16_t byteNum);

bool is2ByteEntry(uint8_t key);

void startToothLogger(void);
void stopToothLogger(void);

void startCompositeLogger(void);
void stopCompositeLogger(void);

void startCompositeLoggerTertiary(void);
void stopCompositeLoggerTertiary(void);

void startCompositeLoggerCams(void);
void stopCompositeLoggerCams(void);

/** @brief Build the TunerStudio engine status byte from the current status */
byte buildEngineStatus(const statuses &current);

/** @brief Build the TunerStudio SD card status byte from the current status */
byte buildSdCardStatus(const statuses &current);

#endif
