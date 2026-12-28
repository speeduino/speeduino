#include "statuses.h"
#include "config_pages.h"
#include "units.h"

static uint8_t dfcoDelay = 0;

static inline bool dfcoConditionsInEffect(const statuses &current, const config2 &page2, const config4 &page4)
{
  return   (current.TPS < page4.dfcoTPSThresh) 
        && (current.coolant >= temperatureRemoveOffset(page2.dfcoMinCLT)) 
        && (current.RPM > (RPM_MEDIUM.toUser(page4.dfcoRPM) + RPM_FINE.toUser(page4.dfcoHyster)))
        && (current.aseIsActive == false)
        ;
}

static inline uint8_t nextDfcoDelay(const statuses &current, bool dfcoIsActive)
{
  if (!dfcoIsActive)
  {
    return BIT_CHECK(current.LOOP_TIMER, BIT_TIMER_10HZ) ? dfcoDelay+1 : dfcoDelay;
  }
  return 0;
}

bool isDFCOActive(const statuses &current, const config2 &page2, const config4 &page4)
{
  bool dfcoActive = false;
  if ( page2.dfcoEnabled )
  {
    if ( current.isDFCOActive ) 
    {
      dfcoActive = ( current.RPM > RPM_MEDIUM.toUser( page4.dfcoRPM) ) && ( current.TPS < page4.dfcoTPSThresh ); 
    }
    else 
    {
      dfcoActive = dfcoConditionsInEffect(current, page2, page4) && (dfcoDelay >= page2.dfcoDelay);
    } // DFCO active check
    dfcoDelay = nextDfcoDelay(current, dfcoActive);
  } // DFCO enabled check
  return dfcoActive;
}
