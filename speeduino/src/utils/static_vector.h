#pragma once

#include <stdint.h>
#include "nominmax.h"
#include <array>

template <typename T, uint8_t Capacity>
class StaticVector {
private:
  std::array<T, Capacity> data_;
  uint8_t size_ = 0;

public:

  // Element Access
  auto& operator[](uint8_t index) { return data_[index]; }
  auto& operator[](uint8_t index) const { return data_[index]; }

  auto& at(uint8_t index) {
    index = std::min(index, size_);
    return data_.at(index);
  }
  auto& at(uint8_t index) const {
    index = std::min(index, size_);
    return data_.at(index);
  }

  auto& front() { return data_.front(); }
  auto& front() const { return data_.front(); }
  auto& back() { return at(size_ - 1); }
  auto& back() const { return at(size_ - 1); }

  auto data() { return data_.data(); }
  auto data() const { return data_.data(); }

  // Iterators
  T* begin() { return data_[0]; }
  const T* begin() const { return data_[0]; }
  T* end() { return data_[size_]; }
  const T* end() const { return data_[size_]; }

  // Capacity & Size Queries
  bool empty() const { return size_ == 0; }
  bool full() const { return size_ == Capacity; }
  uint8_t size() const { return size_; }
  constexpr uint8_t capacity() const { return Capacity; }
  constexpr uint8_t max_size() const { return Capacity; }

  // Modifiers
  void push_back(const T& value) {
    if (!full()) {
      data_[size_] = value;
      ++size_;
    }
  }

  void clear() {
    size_ = 0;
  }
};