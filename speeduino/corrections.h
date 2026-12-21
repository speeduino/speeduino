/*
All functions in the gamma file return
*/
#ifndef CORRECTIONS_H
#define CORRECTIONS_H

/// @cond
// Forward declarations
struct config2;
struct config4;
struct statuses; 
struct table3d16RpmLoad;
/// @endcond

void initialiseCorrections(void);
void resetCorrections(void);

void updateFuelCorrections(statuses &current);
uint8_t calculateAfrTarget(table3d16RpmLoad &afrLookUpTable, const statuses &current, const config2 &page2, const config6 &page6);

int8_t correctionsIgn(int8_t advance);
int8_t correctionFixedTiming(int8_t advance);
int8_t correctionCrankingFixedTiming(int8_t advance);

uint16_t correctionsDwell(uint16_t dwell);


#endif // CORRECTIONS_H
