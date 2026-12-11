#pragma once

#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "otl/link.hpp"

namespace otl {

// Minimal Huafei TCP device for dual-stack smoke tests. It only implements
// the command subset used by HuafeiClient; it is not a production camera.
class OTL_SDK_API HuafeiMockDevice {
 public:
  static std::shared_ptr<HuafeiMockDevice> bind(std::uint16_t port, std::string* err);
  ~HuafeiMockDevice();

  std::uint16_t local_port() const;

 private:
  HuafeiMockDevice(std::shared_ptr<TcpListener> listener);
  void run();
  void serve(const std::shared_ptr<TcpLink>& link);
  void send_frame(const std::shared_ptr<TcpLink>& link, std::uint8_t func,
                  const std::vector<std::uint8_t>& data);
  void send_heartbeat(const std::shared_ptr<TcpLink>& link);
  void send_status(const std::shared_ptr<TcpLink>& link, std::uint8_t func, std::uint8_t status);
  void send_u32(const std::shared_ptr<TcpLink>& link, std::uint8_t func, std::uint32_t value);
  void process(const std::shared_ptr<TcpLink>& link, std::uint8_t func,
               const std::vector<std::uint8_t>& data);

  std::shared_ptr<TcpListener> listener_;
  std::thread thread_;
  std::atomic<bool> stop_{false};
  std::mutex mutex_;
  bool project_active_ = false;
  std::uint32_t video_type_ = 0;
  std::uint32_t flight_height_ = 100;
  std::uint32_t total_mb_ = 100000;
  std::uint32_t free_mb_ = 50000;
};

}  // namespace otl
