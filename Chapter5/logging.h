#pragma once

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <utility>

#include "macros.h"
#include "lf_queue.h"
#include "thread_utils.h"
#include "time_utils.h"

namespace Common {
  /// Maximum size of the lock free queue of data to be logged.
  constexpr std::size_t LOG_QUEUE_SIZE = 8 * 1024 * 1024;

  /// Type of LogElement message.
  enum class LogType : std::int8_t {
    CHAR = 0,
    INTEGER = 1,
    LONG_INTEGER = 2,
    LONG_LONG_INTEGER = 3,
    UNSIGNED_INTEGER = 4,
    UNSIGNED_LONG_INTEGER = 5,
    UNSIGNED_LONG_LONG_INTEGER = 6,
    FLOAT = 7,
    DOUBLE = 8
  };

  /// Represents a single and primitive log entry.
  struct LogElement {
    LogType type_ = LogType::CHAR;
    union {
      char c;
      int i;
      long l;
      long long ll;
      unsigned u;
      unsigned long ul;
      unsigned long long ull;
      float f;
      double d;
    } u_;
  };

  class Logger final {
  public:
    /// Consumes queued entries and writes them to the output log file.
    auto flushQueue() noexcept {
      constexpr std::size_t batch_size = 64 * 1024;
      std::ostringstream batch;
      do {
        std::size_t entries_in_batch = 0;
        for (auto next = queue_.getNextToRead(); next; next = queue_.getNextToRead()) {
          switch (next->type_) {
            case LogType::CHAR:
              batch << next->u_.c;
              break;
            case LogType::INTEGER:
              batch << next->u_.i;
              break;
            case LogType::LONG_INTEGER:
              batch << next->u_.l;
              break;
            case LogType::LONG_LONG_INTEGER:
              batch << next->u_.ll;
              break;
            case LogType::UNSIGNED_INTEGER:
              batch << next->u_.u;
              break;
            case LogType::UNSIGNED_LONG_INTEGER:
              batch << next->u_.ul;
              break;
            case LogType::UNSIGNED_LONG_LONG_INTEGER:
              batch << next->u_.ull;
              break;
            case LogType::FLOAT:
              batch << next->u_.f;
              break;
            case LogType::DOUBLE:
              batch << next->u_.d;
              break;
          }
          queue_.updateReadIndex();
          if (++entries_in_batch == batch_size) {
            writeBatch(batch);
            entries_in_batch = 0;
          }
        }
        writeBatch(batch);
        file_.flush();

        if (running_) {
          using namespace std::literals::chrono_literals;
          std::this_thread::sleep_for(10ms);
        }
      } while (running_ || queue_.getNextToRead());
    }

    explicit Logger(const std::string &file_name)
        : file_name_(file_name), queue_(LOG_QUEUE_SIZE) {
      file_.open(file_name);
      ASSERT(file_.is_open(), "Could not open log file:" + file_name);
      logger_thread_ = std::jthread([this] { flushQueue(); });
    }

    ~Logger() {
      std::string time_str;
      std::cerr << Common::getCurrentTimeStr(&time_str) << " Flushing and closing Logger for " << file_name_ << std::endl;

      running_ = false;
      if (logger_thread_.joinable()) {
        logger_thread_.join();
      }

      file_.close();
      std::cerr << Common::getCurrentTimeStr(&time_str) << " Logger for " << file_name_ << " exiting." << std::endl;
    }

    /// Overloaded methods to write different log entry types to the lock free queue.
    /// Creates a LogElement of the correct type and writes it to the lock free queue.
    void pushValue(const LogElement &log_element) noexcept {
      const std::lock_guard lock(producer_mutex_);
      *(queue_.getNextToWriteTo()) = log_element;
      queue_.updateWriteIndex();
    }

    auto pushValue(const char value) noexcept {
      pushValue(LogElement{LogType::CHAR, {.c = value}});
    }

    auto pushValue(const int value) noexcept {
      pushValue(LogElement{LogType::INTEGER, {.i = value}});
    }

    auto pushValue(const long value) noexcept {
      pushValue(LogElement{LogType::LONG_INTEGER, {.l = value}});
    }

    auto pushValue(const long long value) noexcept {
      pushValue(LogElement{LogType::LONG_LONG_INTEGER, {.ll = value}});
    }

    auto pushValue(const unsigned value) noexcept {
      pushValue(LogElement{LogType::UNSIGNED_INTEGER, {.u = value}});
    }

    auto pushValue(const unsigned long value) noexcept {
      pushValue(LogElement{LogType::UNSIGNED_LONG_INTEGER, {.ul = value}});
    }

    auto pushValue(const unsigned long long value) noexcept {
      pushValue(LogElement{LogType::UNSIGNED_LONG_LONG_INTEGER, {.ull = value}});
    }

    auto pushValue(const float value) noexcept {
      pushValue(LogElement{LogType::FLOAT, {.f = value}});
    }

    auto pushValue(const double value) noexcept {
      pushValue(LogElement{LogType::DOUBLE, {.d = value}});
    }

    auto pushValue(const char *value) noexcept {
      const std::lock_guard lock(producer_mutex_);
      while (*value) {
        enqueue(LogElement{LogType::CHAR, {.c = *value++}});
      }
    }

    auto pushValue(const std::string &value) noexcept {
      pushValue(value.c_str());
    }

    /// Parse the format string, substitute % with the variable number of arguments passed and write the string to the lock free queue.
    template<typename T, typename... A>
    auto log(const char *s, T&& value, A&&... args) noexcept {
      const std::lock_guard lock(producer_mutex_);
      logImpl(s, std::forward<T>(value), std::forward<A>(args)...);
    }

    /// Overload for case where no substitution in the string is necessary.
    /// Note that this is overloading not specialization. gcc does not allow inline specializations.
    auto log(const char *s) noexcept {
      const std::lock_guard lock(producer_mutex_);
      logImpl(s);
    }

    /// Deleted default, copy & move constructors and assignment-operators.
    Logger() = delete;

    Logger(const Logger &) = delete;

    Logger(Logger &&) = delete;

    Logger &operator=(const Logger &) = delete;

    Logger &operator=(Logger &&) = delete;

  private:
    void enqueue(const LogElement &value) noexcept {
      *queue_.getNextToWriteTo() = value;
      queue_.updateWriteIndex();
    }

    void pushValueUnlocked(const LogElement &value) noexcept {
      enqueue(value);
    }

    void pushValueUnlocked(const char value) noexcept {
      enqueue(LogElement{LogType::CHAR, {.c = value}});
    }

    void pushValueUnlocked(const int value) noexcept {
      enqueue(LogElement{LogType::INTEGER, {.i = value}});
    }

    void pushValueUnlocked(const long value) noexcept {
      enqueue(LogElement{LogType::LONG_INTEGER, {.l = value}});
    }

    void pushValueUnlocked(const long long value) noexcept {
      enqueue(LogElement{LogType::LONG_LONG_INTEGER, {.ll = value}});
    }

    void pushValueUnlocked(const unsigned value) noexcept {
      enqueue(LogElement{LogType::UNSIGNED_INTEGER, {.u = value}});
    }

    void pushValueUnlocked(const unsigned long value) noexcept {
      enqueue(LogElement{LogType::UNSIGNED_LONG_INTEGER, {.ul = value}});
    }

    void pushValueUnlocked(const unsigned long long value) noexcept {
      enqueue(LogElement{LogType::UNSIGNED_LONG_LONG_INTEGER, {.ull = value}});
    }

    void pushValueUnlocked(const float value) noexcept {
      enqueue(LogElement{LogType::FLOAT, {.f = value}});
    }

    void pushValueUnlocked(const double value) noexcept {
      enqueue(LogElement{LogType::DOUBLE, {.d = value}});
    }

    void pushValueUnlocked(const char *value) noexcept {
      while (*value) {
        pushValueUnlocked(*value++);
      }
    }

    void pushValueUnlocked(const std::string &value) noexcept {
      pushValueUnlocked(value.c_str());
    }

    template<typename T, typename... A>
    void logImpl(const char *s, T&& value, A&&... args) noexcept {
      while (*s) {
        if (*s == '%') {
          if (*(s + 1) == '%') [[unlikely]] {
            ++s;
          } else {
            pushValueUnlocked(std::forward<T>(value));
            logImpl(s + 1, std::forward<A>(args)...);
            return;
          }
        }
        pushValueUnlocked(*s++);
      }
      FATAL("extra arguments provided to log()");
    }

    void logImpl(const char *s) noexcept {
      while (*s) {
        if (*s == '%') {
          if (*(s + 1) == '%') [[unlikely]] {
            ++s;
          } else {
            FATAL("missing arguments to log()");
          }
        }
        pushValueUnlocked(*s++);
      }
    }

    void writeBatch(std::ostringstream &batch) noexcept {
      const auto contents = batch.str();
      file_.write(contents.data(), static_cast<std::streamsize>(contents.size()));
      batch.str({});
      batch.clear();
    }

    /// File to which the log entries will be written.
    const std::string file_name_;
    std::ofstream file_;

    /// SPSC queue; producer_mutex_ serializes calls from multiple logging threads.
    LFQueue<LogElement> queue_;
    std::atomic<bool> running_ = {true};
    std::mutex producer_mutex_;

    /// Background logging thread.
    std::jthread logger_thread_;
  };
}
