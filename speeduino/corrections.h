/*
All functions in the gamma file return
*/
#ifndef CORRECTIONS_H
#define CORRECTIONS_H

#include "src/corrections/fuel_corrections_t.h"

/// @cond
// Forward declarations
struct config2;
struct config4;
struct statuses; 
struct table3d16RpmLoad;
/// @endcond

void initialiseCorrections(void);
void resetCorrections(void);

/** @brief Returns true if deceleration fuel cutoff should be on, false if its off */
bool isDFCOActive(const statuses &current, const config2 &page2, const config4 &page4);

void updateFuelCorrections(statuses &current);
uint8_t calculateAfrTarget(table3d16RpmLoad &afrLookUpTable, const statuses &current, const config2 &page2, const config6 &page6);

int8_t correctionsIgn(int8_t advance);
int8_t correctionFixedTiming(int8_t advance);
int8_t correctionCrankingFixedTiming(int8_t advance);

uint16_t correctionsDwell(uint16_t dwell);


#endif // CORRECTIONS_H
