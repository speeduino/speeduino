/**
 * @file 
 * @brief TunerStudio status logging
 */
#pragma once

#include "statuses.h"

int16_t getMultiByteTSLogEntry(const statuses &current, uint8_t logIndex);

byte getPrimaryTSLogEntry(const statuses &current, uint8_t logIndex);

byte getSecondaryTSLogEntry(const statuses &current, uint8_t logIndex);

