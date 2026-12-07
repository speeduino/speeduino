/**
 * @file 
 * @brief Shared stream read functions 
 */
#pragma once

#include <Arduino.h>
#include "write_utils.h"

/** @brief Read a uint16_t from the stream MSB first */
uint16_t readU16BigEndian(Stream &serial);

/** @brief Read a uint16_t from the stream MSB first */
uint16_t readU16BigEndianTimeout(Stream &serial);

/** @brief Read a uint32_t from the stream MSB first */
uint32_t readU32BigEndianTimeout(Stream &serial);

/** @brief Read a uint16_t from the stream LSB first */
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