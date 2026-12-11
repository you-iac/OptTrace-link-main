#pragma once

#include <atomic>
#include <cstdint>
#include <memory>
#include <thread>

#include "otl/link.hpp"

namespace otl {

// Minimal RTSP/TCP server (OPTIONS/DESCRIBE/SETUP/PLAY/TEARDOWN).
// It exposes a test SDP and a session; it does not encode real video frames.
class RtspServer {
 public:
  static std::shared_ptr<RtspServer> bind(std::uint16_t port, std::string* err);
  ~RtspServer();

  std::uint16_t local_port() const;

 private:
  RtspServer(std::shared_ptr<TcpListener> listener);
  void run();
  void serve(const std::shared_ptr<TcpLink>& link);

  std::shared_ptr<TcpListener> listener_;
  std::thread thread_;
  std::atomic<bool> stop_{false};
};

}  // namespace otl
