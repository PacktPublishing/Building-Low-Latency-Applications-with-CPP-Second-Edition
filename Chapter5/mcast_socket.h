#pragma once

#include <cstddef>
#include <functional>
#include <span>
#include <vector>

#include "socket_utils.h"

#include "logging.h"

namespace Common {
  /// Size of send and receive buffers in bytes.
  constexpr std::size_t McastBufferSize = 64 * 1024 * 1024;

  struct McastSocket {
    McastSocket(Logger &logger)
        : logger_(logger) {
      outbound_data_.resize(McastBufferSize);
      inbound_data_.resize(McastBufferSize);
    }

    ~McastSocket() {
      if (socket_fd_ >= 0) {
        close(socket_fd_);
      }
    }

    McastSocket(const McastSocket &) = delete;
    McastSocket(McastSocket &&) = delete;
    McastSocket &operator=(const McastSocket &) = delete;
    McastSocket &operator=(McastSocket &&) = delete;

    /// Initialize multicast socket to read from or publish to a stream.
    /// Does not join the multicast stream yet.
    auto init(const std::string &ip, const std::string &iface, int port, bool is_listening) -> int;

    /// Add / Join membership / subscription to a multicast stream.
    auto join(const std::string &ip) -> bool;

    /// Remove / Leave membership / subscription to a multicast stream.
    auto leave(const std::string &ip, int port) -> void;

    /// Publish outgoing data and read incoming data.
    auto sendAndRecv() noexcept -> bool;

    /// Copy data to send buffers - does not send them out yet.
    void send(std::span<const char> data) noexcept;
    void send(const void *data, std::size_t len) noexcept {
      send(std::span<const char>(static_cast<const char *>(data), len));
    }

    int socket_fd_ = -1;

    /// Send and receive buffers, typically only one or the other is needed, not both.
    std::vector<char> outbound_data_;
    std::size_t next_send_valid_index_ = 0;
    std::vector<char> inbound_data_;
    std::size_t next_rcv_valid_index_ = 0;

    /// Function wrapper for the method to call when data is read.
    std::function<void(McastSocket *s)> recv_callback_ = nullptr;

    std::string time_str_;
    Logger &logger_;
  };
}
