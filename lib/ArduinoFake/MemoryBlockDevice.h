#include <FsLib/FsLib.h>
#include <cstdint>
#include <cstring>

class MemoryBlockDevice : public FsBlockDeviceInterface {
 public:
  MemoryBlockDevice(uint8_t* buffer, Sector_t sector_count)
      : buf_(buffer), count_(sector_count) {}

  void end() override {
    buf_ = nullptr;
    count_ = 0;
  }

  bool isBusy() override { return false; }
  Sector_t sectorCount() override { return count_; }
  bool syncDevice() override { return buf_ != nullptr; }
  bool readSector(Sector_t s, uint8_t* dst) override { return readSectors(s, dst, 1); }
  bool writeSector(Sector_t s, const uint8_t* src) override { return writeSectors(s, src, 1); }

  bool readSectors(Sector_t s, uint8_t* dst, size_t ns) override {
    if (!inRange(s, ns) || buf_ == nullptr || dst == nullptr) return false;
    std::memcpy(dst, buf_ + offset(s), ns * SECTOR_SIZE);
    return true;
  }

  bool writeSectors(Sector_t s, const uint8_t* src, size_t ns) override {
    if (!inRange(s, ns) || buf_ == nullptr || src == nullptr) return false;
    std::memcpy(buf_ + offset(s), src, ns * SECTOR_SIZE);
    return true;
  }

  static constexpr size_t SECTOR_SIZE = 512;

private:

  bool inRange(Sector_t s, size_t ns) const { return s <= count_ && ns <= count_ - s; }
  static size_t offset(Sector_t s) { return static_cast<size_t>(s) * SECTOR_SIZE; }

  uint8_t* buf_ = nullptr;
  Sector_t count_ = 0;
};