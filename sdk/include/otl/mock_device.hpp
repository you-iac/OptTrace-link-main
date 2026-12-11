#pragma once

#include <atomic>
#include <chrono>
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#include "otl/device.hpp"
#include "otl/export.hpp"
#include "otl/endpoint.hpp"
#include "otl/objects.hpp"

namespace otl {

class BpServer;
class UdpDiscoveryServer;
class RtspServer;

// Minimal test device implementing identity, a few objects, acquisition actions and one event.
class OTL_SDK_API MockDevice {
 public:
  MockDevice(std::shared_ptr<ILink> link, std::uint8_t node = 1, std::uint8_t active_link = 0);
  ~MockDevice();

  void start();
  void stop();

  // Test hook: replace the fixed-width identity strings (max 16/16/64).
  void set_identity_strings(const std::string& vendor, const std::string& product,
                            const std::string& serial);
  void set_silent_once(bool silent) { silent_once_ = silent; }

 private:
  void run();
  void handle(const Message& message);
  void reply(const Message& request, std::uint8_t svc, std::uint16_t tid, std::uint8_t sub,
             std::uint8_t result, const std::vector<std::uint8_t>& data, std::uint8_t pri);
  void emit_completed_event();
  void emit_telemetry();
  void send_cached_response(const Message& request, const std::vector<std::uint8_t>& payload);
  std::uint64_t dedup_key(const Message& request, std::uint16_t tid, std::uint8_t sub) const;

  Endpoint endpoint_;
  std::uint8_t node_ = 1;
  std::thread thread_;
  std::atomic<bool> stop_{false};

  std::vector<std::uint8_t> exposure_{0x88, 0x13, 0x00, 0x00};  // 5000 us, little-endian
  std::vector<std::uint8_t> band_mask_;
  std::vector<std::uint8_t> dictionary_;
  struct MockFile {
    std::string name;
    std::vector<std::uint8_t> data;
  };
  std::vector<MockFile> files_;
  std::uint8_t device_state_ = 2;  // IDLE
  std::uint32_t task_id_ = 0;
  std::uint32_t session_id_ = 0x0000A001;
  std::uint32_t frames_ = 0;
  std::uint16_t event_seq_ = 0;
  std::uint16_t telemetry_seq_ = 0;
  std::uint8_t cp_link_select_ = 0x00;
  std::string serial_port_;
  std::uint32_t serial_baud_ = 115200;
  std::uint8_t serial_format_ = 0x03;
  std::uint8_t serial_status_ = 0;
  std::uint8_t cp_link_active_ = 0;
  std::string alias_ = "OptTrace mock";
  std::string mount_path_ = "/media/nvme";
  std::uint32_t line_period_us_ = 10000;
  std::uint32_t frame_rate_x100_ = 1000;
  std::uint8_t timing_mode_ = 0;
  objects::AutoExposure auto_exposure_{};
  objects::AutoExposureState auto_exposure_state_{};
  objects::CaptureProfile capture_profile_{};
  objects::Position position_{};
  objects::Attitude attitude_{};
  objects::FlightStatus flight_status_{};
  objects::TimeSyncStatus time_sync_status_{};
  std::int32_t rgb_focus_ = 50;
  std::int16_t rgb_ev_x10_ = 0;
  float lens_focal_mm_ = 25.0f;
  std::uint8_t storage_target_ = 0;
  objects::GimbalState gimbal_state_{};
  objects::GimbalLimits gimbal_limits_{};
  objects::GimbalSweepStatus gimbal_sweep_status_{};
  objects::CopyProgress copy_progress_{};
  std::uint32_t copy_job_id_ = 0;
  std::uint64_t total_bytes_ = 32ull * 1024 * 1024 * 1024;
  std::uint64_t free_bytes_ = 8ull * 1024 * 1024 * 1024;
  std::uint8_t format_state_ = 0;
  std::uint8_t format_percent_ = 0;
  std::uint32_t format_eta_s_ = 0;
  std::uint8_t preview_source_ = 0;
  std::uint32_t preview_stream_id_ = 1;
  std::uint8_t preview_running_ = 0;
  std::string preview_uri_ = "rtsp://127.0.0.1:8554/OptTrace";
  std::uint64_t time_utc_ns_ = 1794363258000000000ull;
  std::uint64_t time_mono_ns_ = 1000000000ull;
  std::string vendor_name_ = "OPT";
  std::string product_name_ = "2PE";
  std::string serial_string_ = "DEMO000000";
  std::uint8_t license_state_ = 0;
  std::uint8_t license_flags_ = 0;
  std::uint16_t license_detail_ = 0;
  std::uint32_t license_expiry_utc_ = 0;
  std::string license_info_ = "OptTrace mock license";
  std::vector<device::DeviceDescriptor> devices_;
  std::unordered_map<std::uint16_t, std::vector<device::ChannelDescriptor>> channels_;
  bool relay_ = false;
  bool door_closed_ = true;
  float supply_voltage_ = 12.0f;
  float analog_setpoint_ = 0.0f;
  float motor_position_ = 0.0f;
  float motor_target_ = 0.0f;
  std::int64_t encoder_count_ = 0;
  device::PeriodicStatus periodic_status_{};
  std::uint32_t periodic_job_ = 0;
  bool silent_once_ = false;
  bool helloed_ = false;
  std::uint32_t client_epoch_ = 0;
  bool page1_enabled_ = false;
  std::uint16_t page1_period_ms_ = 1000;
  std::chrono::steady_clock::time_point last_telemetry_{};
  std::unordered_map<std::uint64_t, std::vector<std::uint8_t>> dedup_;
  std::deque<std::uint64_t> dedup_order_;
};

// TCP test device server: listens on a port and serves one CP connection at a time.
class OTL_SDK_API TcpMockServer {
 public:
  static std::shared_ptr<TcpMockServer> bind(std::uint16_t port, std::uint8_t node,
                                             std::string* err);
  ~TcpMockServer();

  std::uint16_t local_port() const;
  std::uint16_t bp_port() const;
  std::uint16_t udp_port() const;
  std::uint16_t rtsp_port() const;
  void drop_client();
  void set_silent_once(bool silent);

  // Test hook for the C ABI mock: set the identity strings returned by identify/READ.
  void set_identity_strings(const std::string& vendor, const std::string& product,
                            const std::string& serial);

 private:
  TcpMockServer(std::shared_ptr<TcpListener> listener, std::uint8_t node);
  void run();

  std::shared_ptr<TcpListener> listener_;
  std::uint8_t node_ = 1;
  std::thread thread_;
  std::atomic<bool> stop_{false};
  std::mutex mutex_;
  std::shared_ptr<TcpLink> active_link_;
  std::shared_ptr<BpServer> bp_;
  std::shared_ptr<UdpDiscoveryServer> discovery_;
  std::shared_ptr<RtspServer> rtsp_;
  std::unique_ptr<MockDevice> device_;
  std::string vendor_name_ = "OPT";
  std::string product_name_ = "2PE";
  std::string serial_string_ = "DEMO000000";
  bool silent_pending_ = false;
};

}  // namespace otl
