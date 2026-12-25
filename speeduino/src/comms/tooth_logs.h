/**
 * @file 
 * @brief Shared tooth log write functions 
 */
#pragma once

#include <Arduino.h>
#include "shared.h"
#include "statuses.h"

//SerialStatus writeToothLog(Stream &serial, statuses &current, uint8_t &startIndex);
SerialStatus writeCompositeLog(Stream &serial, statuses &current, uint8_t &startIndex);
