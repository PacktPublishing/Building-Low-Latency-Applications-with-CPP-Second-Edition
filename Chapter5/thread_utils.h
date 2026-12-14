#pragma once

#include <functional>
#include <cstdlib>
#include <iostream>
#include <string>
#include <thread>
#include <tuple>
#include <type_traits>
#include <utility>
#include <unistd.h>
#include <pthread.h>
#include <sched.h>

#include <sys/syscall.h>

namespace Common {
  /// Set affinity for current thread to be pinned to the provided core_id.
  inline auto setThreadCore(int core_id) noexcept {
    cpu_set_t cpuset;

    CPU_ZERO(&cpuset);
    CPU_SET(core_id, &cpuset);

    return (pthread_setaffinity_np(pthread_self(), sizeof(cpu_set_t), &cpuset) == 0);
  }

  /// Creates a thread instance, sets affinity on it, assigns it a name and
  /// passes the function to be run on that thread as well as the arguments to the function.
  template<typename T, typename... A>
  [[nodiscard]] inline std::jthread createAndStartThread(int core_id, std::string name, T&& func, A&&... args) {
    return std::jthread(
        [core_id, name = std::move(name),
         callable = std::decay_t<T>(std::forward<T>(func)),
         arguments = std::make_tuple(std::forward<A>(args)...)]() mutable {
      if (core_id >= 0 && !setThreadCore(core_id)) {
        std::cerr << "Failed to set core affinity for " << name << " " << pthread_self() << " to " << core_id << std::endl;
        std::exit(EXIT_FAILURE);
      }
      if (core_id >= 0) {
        std::cerr << "Set core affinity for " << name << " " << pthread_self() << " to " << core_id << std::endl;
      }

      std::apply(
          [&callable](auto&&... unpacked) {
            std::invoke(std::move(callable), std::forward<decltype(unpacked)>(unpacked)...);
          },
          std::move(arguments));
    });
  }
}
