#pragma once

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <string>

#include "perf_utils.h"

namespace Common {
  /// Represent a nanosecond timestamp.
  using Nanos = std::int64_t;

  /// Convert between nanos, micros, millis and secs.
  constexpr Nanos NANOS_TO_MICROS = 1000;
  constexpr Nanos MICROS_TO_MILLIS = 1000;
  constexpr Nanos MILLIS_TO_SECS = 1000;
  constexpr Nanos NANOS_TO_MILLIS = NANOS_TO_MICROS * MICROS_TO_MILLIS;
  constexpr Nanos NANOS_TO_SECS = NANOS_TO_MILLIS * MILLIS_TO_SECS;

  /// Get current nanosecond timestamp.
  [[nodiscard]] inline Nanos getCurrentNanos() noexcept {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
               std::chrono::system_clock::now().time_since_epoch())
        .count();
  }

  /// Format current timestamp to a human readable string.
  /// String formatting is inefficient.
  inline std::string& getCurrentTimeStr(std::string *time_str) {
    const auto now = std::chrono::system_clock::now();
    const auto seconds = std::chrono::floor<std::chrono::seconds>(now);
    const auto time = std::chrono::system_clock::to_time_t(seconds);
    const auto fractional_nanos =
        std::chrono::duration_cast<std::chrono::nanoseconds>(now - seconds).count();

    std::tm local_time{};
    if (localtime_r(&time, &local_time) == nullptr) {
      time_str->clear();
      return *time_str;
    }

    char timestamp[32]{};
    const auto time_length = std::strftime(timestamp, sizeof(timestamp), "%H:%M:%S", &local_time);
    if (time_length == 0) {
      time_str->clear();
      return *time_str;
    }
    std::snprintf(timestamp + time_length, sizeof(timestamp) - time_length, ".%09lld",
                  static_cast<long long>(fractional_nanos));
    time_str->assign(timestamp);

    return *time_str;
  }
}
