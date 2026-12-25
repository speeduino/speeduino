#include "toothLogger.h"


namespace decoders {

namespace tooth_logger {

void tooth_log_t::pad(uint32_t tooth, uint8_t composite)
{
  while(toothHistoryIndex < _countof(log))
  {
    log[toothHistoryIndex] = { tooth, composite };
    toothHistoryIndex++;
  }
}

}
}