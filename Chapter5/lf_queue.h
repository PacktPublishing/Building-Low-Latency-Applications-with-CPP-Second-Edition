#pragma once

#include <atomic>
#include <cstddef>
#include <stdexcept>
#include <vector>

#include "macros.h"

namespace Common {
  /// Bounded single-producer/single-consumer queue. Only the consumer may call
  /// getNextToRead(), including through a const reference.
  template<typename T>
  class LFQueue final {
  public:
    explicit LFQueue(std::size_t num_elems) : store_(num_elems) {
      if (num_elems == 0) {
        throw std::invalid_argument("LFQueue capacity must be greater than zero.");
      }
    }

    [[nodiscard]] T *getNextToWriteTo() {
      const auto write_index = producer_.local_index;
      if (write_index - producer_.cached_read_index >= store_.size()) [[unlikely]] {
        producer_.cached_read_index = consumer_.index.load(std::memory_order_acquire);
        ASSERT(write_index - producer_.cached_read_index < store_.size(), "LFQueue is full.");
      }
      return &store_[producer_.position];
    }

    void updateWriteIndex() noexcept {
      if (++producer_.position == store_.size())
        producer_.position = 0;
      producer_.index.store(++producer_.local_index, std::memory_order_release);
    }

    [[nodiscard]] const T *getNextToRead() const noexcept {
      const auto read_index = consumer_.local_index;
      if (read_index == consumer_.cached_write_index) {
        consumer_.cached_write_index = producer_.index.load(std::memory_order_acquire);
        if (read_index == consumer_.cached_write_index)
          return nullptr;
      }
      return &store_[consumer_.position];
    }

    void updateReadIndex() noexcept {
      const auto read_index = consumer_.local_index;
      if (read_index == consumer_.cached_write_index) [[unlikely]] {
        consumer_.cached_write_index = producer_.index.load(std::memory_order_acquire);
        ASSERT(read_index != consumer_.cached_write_index, "Read an invalid element from LFQueue.");
      }
      if (++consumer_.position == store_.size())
        consumer_.position = 0;
      consumer_.index.store(++consumer_.local_index, std::memory_order_release);
    }

    [[nodiscard]] std::size_t size() const noexcept {
      const auto read_index = consumer_.index.load(std::memory_order_acquire);
      const auto write_index = producer_.index.load(std::memory_order_acquire);
      return write_index >= read_index ? write_index - read_index : 0;
    }

    LFQueue() = delete;
    LFQueue(const LFQueue &) = delete;
    LFQueue(LFQueue &&) = delete;
    LFQueue &operator=(const LFQueue &) = delete;
    LFQueue &operator=(LFQueue &&) = delete;

  private:
    std::vector<T> store_;
    // Each side refreshes its peer's published index only when its cached
    // snapshot no longer proves that a slot is available.
    struct alignas(64) ProducerState {
      std::atomic<std::size_t> index{0};
      alignas(64) std::size_t position = 0;
      std::size_t local_index = 0;
      std::size_t cached_read_index = 0;
    } producer_;
    struct alignas(64) ConsumerState {
      std::atomic<std::size_t> index{0};
      alignas(64) std::size_t position = 0;
      std::size_t local_index = 0;
      mutable std::size_t cached_write_index = 0;
    } consumer_;
  };
}
