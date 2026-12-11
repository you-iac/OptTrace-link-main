#pragma once

#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "otl/export.hpp"
#include "otl/link.hpp"

namespace otl {

// 设备在 identify 应答里广播的身份信息（默认值与 mock 设备一致）。
struct DiscoveryIdentity {
  std::uint8_t node = 1;
  std::uint16_t vendor = 0x0001;
  std::uint16_t product = 0x0100;
  std::uint32_t serial = 0x0000A1B2;
  std::uint32_t fw = 0x00000102;  // 2.1.0
  std::uint16_t protocol = 0x0100;
  std::uint16_t dictionary_revision = 1;
};

// One device found by the UDP discovery client.
struct DiscoveryResult {
  DiscoveryIdentity identity;
  std::string address;
  std::uint16_t port = 0;
};

// Send MGMT identify to host:port and collect replies until timeout.
// host defaults to 255.255.255.255 for production; use 127.0.0.1 for local tests.
OTL_SDK_API std::vector<DiscoveryResult> discover(const std::string& host, std::uint16_t port,
                                      int timeout_ms, std::string* err = nullptr);
OTL_SDK_API std::vector<DiscoveryResult> discover(std::uint16_t port, int timeout_ms,
                                      std::string* err = nullptr);

// UDP identify responder. One datagram carries one CP identify frame.
class OTL_SDK_API UdpDiscoveryServer {
 public:
  static std::shared_ptr<UdpDiscoveryServer> bind(std::uint16_t port, std::uint8_t node,
                                                  std::string* err);
  static std::shared_ptr<UdpDiscoveryServer> bind(std::uint16_t port,
                                                  const DiscoveryIdentity& identity,
                                                  std::string* err);
  ~UdpDiscoveryServer();

  std::uint16_t local_port() const;

  // 设备可以在运行中更新广播的身份（节点号/固件等）。
  void set_identity(const DiscoveryIdentity& identity);

 private:
  UdpDiscoveryServer(std::shared_ptr<UdpLink> link, const DiscoveryIdentity& identity);
  void run();

  std::shared_ptr<UdpLink> link_;
  DiscoveryIdentity identity_;
  std::mutex mutex_;
  std::thread thread_;
  std::atomic<bool> stop_{false};
};

}  // namespace otl
