#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "otl/export.hpp"
#include "otl/optional.hpp"
#include "otl/link.hpp"

namespace otl {

// Huafei wire frame:
//   FF 5A 5B 5C | LEN(2 LE) | FUNC(1) + DATA | CHECKSUM(1)
// LEN = data length + 1 (function code + payload).
struct HuafeiFrame {
  std::uint8_t func = 0;
  std::vector<std::uint8_t> data;  // payload after FUNC
};

struct HuafeiHeartbeat {
  std::uint32_t total_mb = 0;
  std::uint32_t free_mb = 0;
  std::uint8_t project_status = 0;
};

struct HuafeiResponse {
  std::uint8_t func = 0;
  std::uint8_t status = 0;  // 0 = success, 1 = failed
  std::vector<std::uint8_t> data;
};

OTL_SDK_API std::vector<std::uint8_t> encode_huafei_frame(std::uint8_t func,
                                              const std::vector<std::uint8_t>& data);
// Decodes one frame from a byte stream. On success removes consumed bytes from buffer.
OTL_SDK_API bool decode_huafei_frame(std::vector<std::uint8_t>& buffer, HuafeiFrame& frame);
bool decode_huafei_frame(std::vector<std::uint8_t>& buffer, HuafeiFrame& frame,
                         std::vector<std::uint8_t>* raw);

// Huafei TCP client (legacy/current camera control protocol, TCP 9001).
class OTL_SDK_API HuafeiClient {
 public:
  static std::shared_ptr<HuafeiClient> connect(const std::string& host, std::uint16_t port,
                                               std::string* err);

  ~HuafeiClient();

  bool start(std::string* err = nullptr);
  bool stop(std::string* err = nullptr);
  bool abort(std::string* err = nullptr);
  bool auto_calibration(std::string* err = nullptr);
  bool format_ssd(std::string* err = nullptr);
  bool set_flight_height(std::uint32_t height, std::string* err = nullptr);
  bool set_video_type(std::uint32_t type, std::string* err = nullptr);
  bool get_video_type(std::uint32_t* type, std::string* err = nullptr);
  bool get_need_space(std::uint32_t runtime_s, std::uint32_t* need_mb,
                      std::string* err = nullptr);
  bool send_gps(std::uint64_t utc_seconds, double longitude, double latitude, float altitude,
                float yaw, float roll, float pitch, std::string* err = nullptr);
  // Returns 1 when a heartbeat was read, 0 on timeout, -1 on error.
  int poll_heartbeat(HuafeiHeartbeat* heartbeat, int timeout_ms, std::string* err = nullptr);
  bool reconnect(std::string* err = nullptr);
  void close();

  // 原始帧钩子（调试抓包）：tx=true 发送、false 接收；data 为完整华飞帧。
  using RawFrameHook = std::function<void(bool tx, const std::uint8_t* data, std::size_t len)>;
  void set_raw_frame_hook(RawFrameHook hook) { raw_frame_hook_ = std::move(hook); }

  // 原始报文：直接发送 func + data 组帧，并等待同 func 的应答帧（可为空）。
  // 用于调试/设备扩展命令；out 收到应答帧的 data（含 status 字节）。
  bool send_raw(std::uint8_t func, const std::vector<std::uint8_t>& data, HuafeiFrame* out,
                int timeout_ms, std::string* err = nullptr);

  // Long operations (start/format) may need more than the default 5 s.
  void set_timeout_ms(int timeout_ms);
  int timeout_ms() const;

 private:
  HuafeiClient() = default;

  bool request_frame(std::uint8_t func, const std::vector<std::uint8_t>& data, HuafeiFrame& frame,
                     int timeout_ms, std::string* err);
  bool request(std::uint8_t func, const std::vector<std::uint8_t>& data, HuafeiResponse& response,
               int timeout_ms, std::string* err);
  bool send_only(std::uint8_t func, const std::vector<std::uint8_t>& data, std::string* err);
  bool receive(HuafeiFrame& frame, int timeout_ms, std::string* err);

  std::shared_ptr<TcpLink> link_;
  std::mutex mutex_;
  std::vector<std::uint8_t> rx_buffer_;
  otl::optional<HuafeiHeartbeat> queued_heartbeat_;
  RawFrameHook raw_frame_hook_;
  int timeout_ms_ = 5000;
};

}  // namespace otl
