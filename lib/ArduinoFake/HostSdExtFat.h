// SdExFat backed by a disk image instead of an SD card.
#pragma once
#include "SdFat.h"
#include "MemoryBlockDevice.h"

class HostSdExFat : public SdExFat {
 public:
  HostSdExFat(void)
  : dev_(buffer_, NUM_SECTORS)
  {
    ExFatFormatter fmt;
    fmt.format(device(), ExFatVolume::end(), nullptr);
  }
  // Hides SdExFat::begin(). Arguments such as a chip-select pin are ignored.
  template <class... Args>
  bool begin(Args...) {
    // Try a partitioned image first, then one with no partition table.
    return ExFatVolume::begin(device()) || ExFatVolume::begin(device(), true, 0);
  }
  void end() {
    ExFatVolume::end();
    dev_.end();
  }
  FsBlockDeviceInterface* device() { return &dev_; }

 private:
  static constexpr size_t NUM_SECTORS = 0X100000;
  uint8_t buffer_[NUM_SECTORS*MemoryBlockDevice::SECTOR_SIZE];
  MemoryBlockDevice dev_;
};