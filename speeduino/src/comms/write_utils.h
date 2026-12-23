/**
 * @file 
 * @brief Shared stream write functions 
 */
#pragma once

#include <Arduino.h>

/// @{
/** @brief Reverse the byte order of the multi-byte parameter */
static inline uint32_t reverse_bytes(uint32_t i)
{
  return __builtin_bswap32(i);
}
static inline uint16_t reverse_bytes(uint16_t i)
{
  return __builtin_bswap16(i);
}
static inline int16_t reverse_bytes(int16_t i)
{
  return (uint16_t)__builtin_bswap16((uint16_t)i);
}
/// @}

/** @brief A Stream::write() wrapper for reliable blocking writes */
void writeByteReliableBlocking(Stream &serial, byte value);

/// @{
/**
 * @brief Write the parameter to Serial in LSB order 
 * 
 * @returns The value as transmitted on the wire
 */
uint32_t writeLittleEndian(Stream &serial, uint32_t value);
uint16_t writeLittleEndian(Stream &serial, uint16_t value);
int16_t writeLittleEndian(Stream &serial, int16_t value);
/// @}

/// @{
/**
 * @brief Write the parameter to Serial in MSB order 
 * 
 * @returns The value as transmitted on the wire
 */
static inline uint32_t writeBigEndian(Stream &serial, uint32_t value)
{
  return writeLittleEndian(serial, reverse_bytes(value)); 
}
static inline uint16_t writeBigEndian(Stream &serial, uint16_t value)
{
  return writeLittleEndian(serial, reverse_bytes(value)); 
}
static inline int16_t writeBigEndian(Stream &serial, int16_t value)
{
  return writeLittleEndian(serial, reverse_bytes(value)); 
}
/// @}

/** @brief Write count copies of a fill byte to the stream */
void fill(Stream &serial, uint16_t count, char fill);


/** @brief Send as much data as possible without blocking the caller
 * @return Number of bytes sent
 */
uint16_t writeNonBlocking(Stream &serial, const byte *buffer, size_t length);

/** @brief Write a uint32_t to Serial without blocking the caller
 * @return Number of bytes sent
 */
size_t writeNonBlocking(Stream &serial, size_t start, uint32_t value);
