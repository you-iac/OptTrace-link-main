#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "otl/export.hpp"

namespace otl {

class ILink {
 public:
  virtual ~ILink() = default;

  // Send one complete CP/BP frame. On failure returns false and fills *err when non-null.
  virtual bool send(const std::vector<std::uint8_t>& frame, std::string* err) = 0;

  // Receive one frame. Returns false on timeout or error; *timeout is set on timeout.
  virtual bool receive(std::vector<std::uint8_t>& frame, int timeout_ms, bool* timeout,
                       std::string* err) = 0;

  // Re-open the transport after a disconnect. Default: not supported.
  virtual bool reconnect(std::string* err) {
    if (err != nullptr) *err = "transport does not support reconnect";
    return false;
  }

  // Close the transport without destroying the object.
  virtual void close() {}
};

// In-process queue pair. Both endpoints share one bus; the returned links are peer-to-peer.
OTL_SDK_API std::pair<std::shared_ptr<ILink>, std::shared_ptr<ILink>> make_loopback_pair();

struct SerialConfig {
  std::uint32_t baud = 115200;
  std::uint8_t data_bits = 8;  // 5..8
  std::uint8_t parity = 0;     // 0 none, 1 odd, 2 even
  std::uint8_t stop_bits = 1;  // 1 or 2
  std::uint8_t flow = 0;       // 0 none, 1 RTS/CTS
};

// Hardware serial (COMx / /dev/tty*) or OS virtual serial (com0com / PTY).
class OTL_SDK_API SerialLink final : public ILink {
 public:
  static std::shared_ptr<SerialLink> open(const std::string& path, const SerialConfig& config,
                                          std::string* err);
  ~SerialLink() override;

  bool send(const std::vector<std::uint8_t>& frame, std::string* err) override;
  bool receive(std::vector<std::uint8_t>& frame, int timeout_ms, bool* timeout,
               std::string* err) override;
  bool reconnect(std::string* err) override;
  void close() override;

  std::uint32_t baud() const;

 private:
  SerialLink();
  struct Impl;
  static bool open_impl(Impl& impl, std::string* err);
  std::unique_ptr<Impl> impl_;
};

// In-process byte-stream pair used to test the serial framing path without hardware.
OTL_SDK_API std::pair<std::shared_ptr<ILink>, std::shared_ptr<ILink>>
make_virtual_serial_pair();

// UDP transport. Used for discovery only in the OTL/1 TCP profile.
class OTL_SDK_API UdpLink final : public ILink {
 public:
  static std::shared_ptr<UdpLink> bind(std::uint16_t port, std::string* err);
  static std::shared_ptr<UdpLink> connect(const std::string& host, std::uint16_t port,
                                          std::string* err);
  ~UdpLink() override;

  bool send(const std::vector<std::uint8_t>& frame, std::string* err) override;
  bool receive(std::vector<std::uint8_t>& frame, int timeout_ms, bool* timeout,
               std::string* err) override;

  std::uint16_t local_port() const;
  // Last sender address/port (updated by receive). Empty until a datagram arrives.
  std::string peer_address() const;
  std::uint16_t peer_port() const;

 private:
  UdpLink();
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

// TCP frame stream. receive() returns exactly one CP/BP frame, using SOF+LEN framing.
class OTL_SDK_API TcpLink final : public ILink {
 public:
  static std::shared_ptr<TcpLink> connect(const std::string& host, std::uint16_t port,
                                          std::string* err);
  ~TcpLink() override;

  bool send(const std::vector<std::uint8_t>& frame, std::string* err) override;
  bool receive(std::vector<std::uint8_t>& frame, int timeout_ms, bool* timeout,
               std::string* err) override;
  bool reconnect(std::string* err) override;
  void close() override;

  // Raw byte I/O for non-OTL protocols such as RTSP.
  bool send_bytes(const std::vector<std::uint8_t>& bytes, std::string* err);
  bool receive_bytes(std::vector<std::uint8_t>& bytes, int timeout_ms, bool* timeout,
                     std::string* err);

 private:
  TcpLink();
  struct Impl;
  std::unique_ptr<Impl> impl_;
  friend class TcpListener;
};

// Listening TCP socket for the CP port (or a test server).
class OTL_SDK_API TcpListener {
 public:
  static std::shared_ptr<TcpListener> bind(std::uint16_t port, std::string* err);
  ~TcpListener();

  std::shared_ptr<TcpLink> accept(int timeout_ms, std::string* err);
  std::uint16_t local_port() const;

 private:
  TcpListener();
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace otl
