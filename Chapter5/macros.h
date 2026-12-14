#pragma once

#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>
#include <string_view>

/// Macro so that `msg` is only evaluated on failure, inside a cold out-of-line lambda; `cond` is always evaluated.
#define ASSERT(cond, msg)                                               \
  do {                                                                  \
    if (!(cond)) [[unlikely]]                                           \
      [&]() __attribute__((cold, noinline, noreturn)) {                 \
        const auto &assert_msg = (msg);                                 \
        std::cerr << "ASSERT : " << assert_msg << std::endl;            \
        std::exit(EXIT_FAILURE);                                        \
      }();                                                              \
  } while (false)

inline void FATAL(std::string_view msg) noexcept {
  std::cerr << "FATAL : " << msg << '\n';

  std::exit(EXIT_FAILURE);
}
