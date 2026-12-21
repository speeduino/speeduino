/**
 * @file 
 * @brief Test for Deceleration Fuel Cut Off
 */
#pragma once

/// @cond
// Forward declarations
struct config2;
struct config4;
struct statuses; 
/// @endcond

/** @brief Are Deceleration Fuel Cut Off (DFCO) conditions in effect? */
bool isDFCOActive(const statuses &current, const config2 &page2, const config4 &page4);
