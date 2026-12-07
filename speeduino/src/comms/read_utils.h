/**
 * @file 
 * @brief Shared stream read functions 
 */
#pragma once

#include <Arduino.h>
#include "write_utils.h"

/** @brief Read a uint16_t from the stream */
uint16_t readU16BigEndian(Stream &serial);
static inline uint16_t readU16LittleEndian(Stream &serial)
{
  return reverse_bytes(readU16BigEndian(serial));
}

/** @brief Read and discard count bytes from the stream */
void drain(Stream &serial, uint16_t count);

/**
 * @brief Flush all remaining bytes from the rx serial buffer
 */
void flushRXbuffer(Stream &serial);