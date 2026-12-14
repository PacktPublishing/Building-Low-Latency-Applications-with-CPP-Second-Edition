#pragma once

#include <cstddef>
#include <functional>
#include <span>
#include <vector>

#include "socket_utils.h"
#include "logging.h"

namespace Common {
  /// Size of our send and receive buffers in bytes.
  constexpr std::size_t TCPBufferSize = 64 * 1024 * 1024;

  struct TCPSocket {
    explicit TCPSocket(Logger &logger)
        : logger_(logger) {
      outbound_data_.resize(TCPBufferSize);
      inbound_data_.resize(TCPBufferSize);
    }

    ~TCPSocket() {
      if (socket_fd_ >= 0) {
        close(socket_fd_);
      }
    }

    /// Create TCPSocket with provided attributes to either listen-on / connect-to.
    auto connect(const std::string &ip, const std::string &iface, int port, bool is_listening) -> int;

    /// Called to publish outgoing data from the buffers as well as check for and callback if data is available in the read buffers.
    auto sendAndRecv() noexcept -> bool;

    /// Write outgoing data to the send buffers.
    void send(std::span<const char> data) noexcept;
    void send(const void *data, std::size_t len) noexcept {
      send(std::span<const char>(static_cast<const char *>(data), len));
    }

    /// Deleted default, copy & move constructors and assignment-operators.
    TCPSocket() = delete;

    TCPSocket(const TCPSocket &) = delete;

    TCPSocket(TCPSocket &&) = delete;

    TCPSocket &operator=(const TCPSocket &) = delete;

    TCPSocket &operator=(TCPSocket &&) = delete;

    /// File descriptor for the socket.
    int socket_fd_ = -1;

    /// Send and receive buffers and trackers for read/write indices.
    std::vector<char> outbound_data_;
    std::size_t next_send_valid_index_ = 0;
    std::vector<char> inbound_data_;
    std::size_t next_rcv_valid_index_ = 0;

    /// Socket attributes.
    struct sockaddr_in socket_attrib_{};

    /// Function wrapper to callback when there is data to be processed.
    std::function<void(TCPSocket *s, Nanos rx_time)> recv_callback_ = nullptr;

    std::string time_str_;
    Logger &logger_;
  };
}
