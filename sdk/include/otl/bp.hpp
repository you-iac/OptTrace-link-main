#pragma once

#include <atomic>
#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "otl/link.hpp"
#include "otl/protocol.hpp"

namespace otl {

// Read-only BP client. Each read() opens one TCP connection (9101 by default).
class BpClient {
 public:
  BpClient(std::string host, std::uint16_t port, std::uint8_t node = 1);

  bool read(std::uint32_t session_id, std::uint16_t file_id, std::uint64_t offset,
            std::uint64_t length, std::vector<std::uint8_t>& out, std::string* err);

 private:
  std::string host_;
  std::uint16_t port_ = 9101;
  std::uint8_t node_ = 1;
};

// Minimal BP server used by the mock device. One transfer per TCP connection.
class BpServer {
 public:
  static std::shared_ptr<BpServer> bind(std::uint16_t port, std::uint8_t node, std::string* err);
  ~BpServer();

  std::uint16_t local_port() const;
  void set_file(std::uint32_t session_id, std::uint16_t file_id,
                std::vector<std::uint8_t> data);

 private:
  BpServer(std::shared_ptr<TcpListener> listener, std::uint8_t node);
  void run();
  void serve(const std::shared_ptr<TcpLink>& link);

  std::shared_ptr<TcpListener> listener_;
  std::uint8_t node_ = 1;
  std::thread thread_;
  std::atomic<bool> stop_{false};
  std::mutex mutex_;
  std::map<std::uint64_t, std::vector<std::uint8_t>> files_;
};

}  // namespace otl
