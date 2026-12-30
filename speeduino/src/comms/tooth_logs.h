/**
 * @file 
 * @brief Shared tooth log write function
 */
#pragma once

#include <Arduino.h>
#include "shared.h"
#include "statuses.h"

SerialStatus writeToothLog(Stream &serial, decoders::tooth_logger::tooth_log_t &toothLog, uint8_t &startIndex);
