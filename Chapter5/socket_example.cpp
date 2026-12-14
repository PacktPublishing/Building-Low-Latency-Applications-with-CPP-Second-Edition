#include "time_utils.h"
#include "logging.h"
#include "tcp_server.h"

#include <memory>

// Runs a local TCP server and several clients to demonstrate callback-based I/O.
int main(int, char **) {
  using namespace Common;

  std::string time_str_;
  Logger logger_("socket_example.log");

  auto tcpServerRecvCallback = [&](TCPSocket *socket, Nanos rx_time) noexcept {
    logger_.log("TCPServer::defaultRecvCallback() socket:% len:% rx:%\n",
                socket->socket_fd_, socket->next_rcv_valid_index_, rx_time);

    const std::string reply = "TCPServer received msg:" + std::string(socket->inbound_data_.data(), socket->next_rcv_valid_index_);
    // Reset the receive buffer before replying so the next poll starts with an empty message.
    socket->next_rcv_valid_index_ = 0;

    socket->send(reply.data(), reply.length());
  };

  auto tcpServerRecvFinishedCallback = [&]() noexcept {
    logger_.log("TCPServer::defaultRecvFinishedCallback()\n");
  };

  auto tcpClientRecvCallback = [&](TCPSocket *socket, Nanos rx_time) noexcept {
    const std::string recv_msg = std::string(socket->inbound_data_.data(), socket->next_rcv_valid_index_);
    socket->next_rcv_valid_index_ = 0;

    logger_.log("TCPSocket::defaultRecvCallback() socket:% len:% rx:% msg:%\n",
                socket->socket_fd_, socket->next_rcv_valid_index_, rx_time, recv_msg);
  };

  const std::string iface = "lo";
  const std::string ip = "127.0.0.1";
  const int port = 12345;

  logger_.log("Creating TCPServer on iface:% port:%\n", iface, port);
  TCPServer server(logger_);
  server.recv_callback_ = tcpServerRecvCallback;
  server.recv_finished_callback_ = tcpServerRecvFinishedCallback;
  server.listen(iface, port);

  std::vector<std::unique_ptr<TCPSocket>> clients;
  clients.reserve(5);

  for (std::size_t i = 0; i < 5; ++i) {
    clients.push_back(std::make_unique<TCPSocket>(logger_));
    clients.back()->recv_callback_ = tcpClientRecvCallback;

    logger_.log("Connecting TCPClient-[%] on ip:% iface:% port:%\n", i, ip, iface, port);
    clients.back()->connect(ip, iface, port, false);
    server.poll();
  }

  using namespace std::literals::chrono_literals;

  for (auto itr = 0; itr < 5; ++itr) {
    for (std::size_t i = 0; i < clients.size(); ++i) {
      const std::string client_msg = "CLIENT-[" + std::to_string(i) + "] : Sending " + std::to_string(itr * 100 + i);
      logger_.log("Sending TCPClient-[%] %\n", i, client_msg);
      clients[i]->send(client_msg.data(), client_msg.length());
      clients[i]->sendAndRecv();

      std::this_thread::sleep_for(500ms);
      server.poll();
      server.sendAndRecv();
    }
  }

  return 0;
}
