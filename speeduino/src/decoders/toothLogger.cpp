#include "toothLogger.h"


namespace decoders {

namespace tooth_logger {

void tooth_log_t::pad(uint32_t tooth, uint8_t composite)
{
  while(toothHistoryIndex < _countof(toothHistory))
  {
    toothHistory[toothHistoryIndex] = tooth;
    compositeLogHistory[toothHistoryIndex] = composite;
    toothHistoryIndex++;
  }
}

}
}