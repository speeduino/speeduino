#include "toothLogger.h"

namespace decoders {

namespace tooth_logger {

void tooth_log_t::pad(uint32_t tooth, uint8_t composite)
{
  log_entry_t padEntry = { tooth, composite };
  while (!log.full())
  {
    log.push_back(padEntry);
  }
}

}
}