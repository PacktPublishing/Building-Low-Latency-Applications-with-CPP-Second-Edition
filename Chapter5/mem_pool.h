#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>
#include <utility>
#include <vector>

#include "macros.h"

namespace Common {
  /// Fixed-capacity pool that constructs objects in-place and reuses freed slots.
  /// The pool owns every live object and destroys any remaining objects on teardown.
  template<typename T>
  class MemPool final {
  public:
    explicit MemPool(std::size_t num_elems) : store_(num_elems) {}

    ~MemPool() {
      for (auto& block : store_) {
        if (block.occupied_) {
          std::destroy_at(block.object());
        }
      }
    }

    template<typename... Args>
    [[nodiscard]] T *allocate(Args&&... args) {
      if (store_.empty()) {
        throw std::bad_alloc{};
      }

      // Start at the next candidate slot (the latest freed slot, when available) and scan circularly.
      for (std::size_t offset = 0; offset < store_.size(); ++offset) {
        const auto index = (next_free_index_ + offset) % store_.size();
        auto& block = store_[index];
        if (!block.occupied_) {
          T *object = std::construct_at(reinterpret_cast<T *>(block.storage_),
                                        std::forward<Args>(args)...);
          block.occupied_ = true;
          next_free_index_ = (index + 1) % store_.size();
          return object;
        }
      }

      throw std::bad_alloc{};
    }

    void deallocate(const T *elem) noexcept {
      const auto base = reinterpret_cast<std::uintptr_t>(store_.data());
      const auto address = reinterpret_cast<std::uintptr_t>(elem);
      const auto bytes = store_.size() * sizeof(ObjectBlock);
      ASSERT(address >= base && address - base < bytes &&
                 (address - base) % sizeof(ObjectBlock) == 0,
             "Element being deallocated does not belong to this pool.");

      const auto index = (address - base) / sizeof(ObjectBlock);
      auto& block = store_[index];
      ASSERT(block.occupied_ && block.object() == elem,
             "Element being deallocated does not belong to this pool or is already free.");
      std::destroy_at(block.object());
      block.occupied_ = false;
      next_free_index_ = index;
    }

    MemPool() = delete;
    MemPool(const MemPool &) = delete;
    MemPool(MemPool &&) = delete;
    MemPool &operator=(const MemPool &) = delete;
    MemPool &operator=(MemPool &&) = delete;

  private:
    struct ObjectBlock {
      alignas(T) std::byte storage_[sizeof(T)];
      bool occupied_ = false;

      [[nodiscard]] T *object() noexcept {
        return std::launder(reinterpret_cast<T *>(storage_));
      }
    };

    std::vector<ObjectBlock> store_;
    std::size_t next_free_index_ = 0;
  };
}
