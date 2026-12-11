#pragma once

#include <cstdint>
#include <deque>
#include <memory>
#include <string>
#include <vector>

#include "otl/endpoint.hpp"
#include "otl/business.hpp"
#include "otl/export.hpp"
#include "otl/optional.hpp"
#include "otl/device.hpp"
#include "otl/objects.hpp"

namespace otl {

constexpr std::uint16_t kEventLicenseUnlicensed = 0x0A01;
constexpr std::uint16_t kEventTaskFinished = 0x0013;
constexpr std::uint64_t kCapabilityLicenseStatus = 1ull << 25;
constexpr std::uint64_t kCapabilityAutofocus = 1ull << 28;

struct Identity {
  std::uint8_t node_id = 0;
  std::uint16_t vendor_id = 0;
  std::uint16_t product_id = 0;
  std::uint32_t serial_number = 0;
  std::uint32_t fw_version = 0;
  std::uint16_t protocol_version = 0;
  std::uint16_t dictionary_revision = 0;
  std::string vendor;   // full vendor_name, v0.7 identify v2 / 0x0:0x22
  std::string product;  // full product_name, v0.7 identify v2 / 0x0:0x23
  std::string serial;   // full serial_string, v0.7 identify v2 / 0x0:0x24
};

struct Event {
  std::uint16_t seq = 0;
  std::uint8_t event_class = 0;
  std::uint16_t code = 0;
  std::uint8_t src_grp = 0;
  std::uint8_t src_obj = 0;
  std::vector<std::uint8_t> data;
};

struct TaskFinished {
  std::uint32_t task_id = 0;
  std::uint32_t session_id = 0;
  std::uint8_t result = 0;
  std::uint32_t detail = 0;
  std::uint32_t frames = 0;
  std::uint32_t dropped = 0;
  std::uint64_t bytes = 0;
  std::uint32_t duration_ms = 0;
  std::uint8_t finish_reason = 0;
};

/* 0x0013 task.finished：公共完成头 + 采集统计 + finish_reason(1) */
inline otl::optional<TaskFinished> decode_task_finished(const Event& event) {
  if (event.code != kEventTaskFinished || event.data.size() < 39) return otl::nullopt;
  const std::uint8_t* p = event.data.data();
  auto u32 = [p](std::size_t off) {
    return static_cast<std::uint32_t>(p[off]) |
           (static_cast<std::uint32_t>(p[off + 1]) << 8) |
           (static_cast<std::uint32_t>(p[off + 2]) << 16) |
           (static_cast<std::uint32_t>(p[off + 3]) << 24);
  };
  std::uint64_t bytes = 0;
  for (int i = 0; i < 8; ++i) bytes |= static_cast<std::uint64_t>(p[26 + i]) << (8 * i);
  TaskFinished out;
  out.task_id = u32(5);
  out.session_id = u32(9);
  out.result = p[13];
  out.detail = u32(14);
  out.frames = u32(18);
  out.dropped = u32(22);
  out.bytes = bytes;
  out.duration_ms = u32(34);
  out.finish_reason = p[38];
  return out;
}

struct Response {
  std::uint16_t tid = 0;
  std::uint8_t sub = 0;
  std::uint8_t result = kResultFailed;
  std::vector<std::uint8_t> data;
};

struct Telemetry {
  std::uint16_t seq = 0;
  std::uint8_t flags = 0;
  std::vector<std::uint8_t> data;
};

class OTL_SDK_API Client {
 public:
  Client(std::shared_ptr<ILink> link, std::uint8_t node);

  Response request(std::uint8_t svc, std::uint8_t grp, std::uint8_t obj, std::uint8_t sub,
                   const std::vector<std::uint8_t>& args, std::uint8_t pri = 3,
                   int timeout_ms = 1500, std::uint16_t tid_override = 0);
  Identity identify();
  Response read(std::uint8_t grp, std::uint8_t obj, std::uint8_t sub = 0, int timeout_ms = 1500);
  /* 对象字典（0x1:0x04 / 0x1:0x05） */
  objects::Dictionary get_dictionary(int timeout_ms = 1500);
  objects::Descriptor get_descriptor(std::uint16_t addr, std::uint8_t sub, int timeout_ms = 1500);  /* 带请求参数（如 0x1:0x05 descriptor 的 addr(u16)+sub(u8)） */
  Response read(std::uint8_t grp, std::uint8_t obj, std::uint8_t sub,
                const std::vector<std::uint8_t>& args, int timeout_ms = 1500);
  Response write(std::uint8_t grp, std::uint8_t obj, std::uint8_t sub,
                 const std::vector<std::uint8_t>& data, int timeout_ms = 1500);
  Response action(std::uint8_t grp, std::uint8_t obj, std::uint8_t sub,
                  const std::vector<std::uint8_t>& args, int timeout_ms = 1500);
  otl::optional<Event> poll_event(int timeout_ms);
  otl::optional<Telemetry> poll_telemetry(int timeout_ms);

  // 原始帧钩子（调试抓包）：见 Endpoint::RawFrameHook
  void set_raw_frame_hook(Endpoint::RawFrameHook hook) { endpoint_.set_raw_frame_hook(std::move(hook)); }

  // ---- Business wrappers: acquisition, exposure and status ----
  objects::OpticsConfig get_optics_config(int timeout_ms = 1500);
  Response set_optics_config(const objects::OpticsConfig& value, int timeout_ms = 1500);
  objects::Binning get_binning(int timeout_ms = 1500);
  Response set_binning(const objects::Binning& value, int timeout_ms = 1500);
  std::uint8_t get_trigger_mode(int timeout_ms = 1500);
  Response set_trigger_mode(std::uint8_t value, int timeout_ms = 1500);
  std::uint8_t get_output_mode(int timeout_ms = 1500);
  Response set_output_mode(std::uint8_t value, int timeout_ms = 1500);
  float get_altitude_reference(int timeout_ms = 1500);
  Response set_altitude_reference(float value, int timeout_ms = 1500);
  std::uint8_t get_log_level(int timeout_ms = 1500);
  Response set_log_level(std::uint8_t value, int timeout_ms = 1500);
  std::string get_sensor_serial(int timeout_ms = 1500);
  std::uint16_t get_device_type(int timeout_ms = 1500);
  std::uint32_t get_uptime_ms(int timeout_ms = 1500);
  std::uint16_t get_hardware_version(int timeout_ms = 1500);
  std::uint32_t get_capabilities_hash(int timeout_ms = 1500);
  std::uint8_t get_conformance_level(int timeout_ms = 1500);
  std::uint8_t get_storage_health(int timeout_ms = 1500);
  objects::ErrorRecord get_error_last(int timeout_ms = 1500);
  std::uint32_t get_exposure_us(int timeout_ms = 1500);
  Response set_exposure_us(std::uint32_t exposure_us, int timeout_ms = 1500);
  std::uint8_t get_device_state(int timeout_ms = 1500);
  StartResult start_acquisition(std::uint8_t mode, const std::string& name = "",
                                int timeout_ms = 1500);
  Response stop_acquisition(std::uint8_t mode = 0, int timeout_ms = 1500);
  Response abort_acquisition(std::uint8_t reason = 0, int timeout_ms = 1500);
  Response trigger(std::uint8_t count = 1, int timeout_ms = 1500);
  ActiveTask get_active_task(int timeout_ms = 1500);

  std::uint8_t get_cp_link_select(int timeout_ms = 1500);
  Response set_cp_link_select(std::uint8_t value, int timeout_ms = 1500);
  std::string get_serial_port(int timeout_ms = 1500);
  Response set_serial_port(const std::string& port, int timeout_ms = 1500);
  std::uint32_t get_serial_baud(int timeout_ms = 1500);
  Response set_serial_baud(std::uint32_t baud, int timeout_ms = 1500);
  std::uint8_t get_serial_format(int timeout_ms = 1500);
  Response set_serial_format(std::uint8_t format, int timeout_ms = 1500);
  std::uint8_t get_serial_status(int timeout_ms = 1500);
  std::uint8_t get_cp_link_active(int timeout_ms = 1500);
  Response reset(std::uint8_t mode = 0, int timeout_ms = 1500);

  std::uint64_t get_total_bytes(int timeout_ms = 1500);
  std::uint64_t get_free_bytes(int timeout_ms = 1500);
  std::uint64_t estimate_space(std::uint32_t runtime_s, std::uint8_t mode,
                               int timeout_ms = 1500);
  Response format_storage(std::uint8_t target, std::uint8_t quick,
                          std::uint32_t confirm = 0x4F544C46,
                          int timeout_ms = 1500);
  FormatProgress get_format_progress(int timeout_ms = 1500);

  TimeInfo get_time_now(int timeout_ms = 1500);
  std::uint64_t set_time(std::uint64_t utc_ns, std::uint32_t uncertainty_ns,
                         int timeout_ms = 1500);
  std::uint64_t time_set(std::uint64_t utc_ns, std::uint32_t uncertainty_ns,
                          int timeout_ms = 1500) {
    return set_time(utc_ns, uncertainty_ns, timeout_ms);
  }

  /* 会话/文件（L3 数据访问） */
  std::vector<objects::SessionEntry> list_sessions(int timeout_ms = 1500);
  objects::SessionEntry describe_session(std::uint32_t session_id, int timeout_ms = 1500);
  std::vector<objects::FileEntry> list_files(std::uint32_t session_id, int timeout_ms = 1500);
  std::vector<std::uint8_t> read_file(std::uint32_t session_id, std::uint16_t file_id,
                                      std::uint64_t offset, std::uint32_t length,
                                      int timeout_ms = 1500);
  /* 预览源/状态/档位 */
  std::vector<objects::PreviewSource> get_preview_sources(int timeout_ms = 1500);
  objects::PreviewState get_preview_state(int timeout_ms = 1500);
  std::vector<objects::PreviewProfile> get_preview_profiles(int timeout_ms = 1500);  std::uint8_t get_preview_source(int timeout_ms = 1500);
  Response set_preview_source(std::uint8_t source, int timeout_ms = 1500);
  std::string get_preview_uri(int timeout_ms = 1500);

  Response delete_session(std::uint32_t session_id,
                          std::uint32_t confirm = 0x4F544C21,
                          int timeout_ms = 1500);

  Response calibrate(std::uint8_t type, std::uint8_t mode, int timeout_ms = 1500);
  std::uint32_t preview_start(std::uint8_t source, std::uint8_t profile = 0,
                              std::uint8_t transport = 0, int timeout_ms = 1500);
  Response preview_stop(std::uint32_t stream_id, int timeout_ms = 1500);

  std::string get_vendor_name(int timeout_ms = 1500);
  std::string get_product_name(int timeout_ms = 1500);
  std::string get_serial_string(int timeout_ms = 1500);

  LicenseStatus get_license_status(int timeout_ms = 1500);
  bool is_authorized(int timeout_ms = 1500);

  std::uint64_t get_capability_bitmap(int timeout_ms = 1500);
  Limits get_limits(int timeout_ms = 1500);

  // ---- OTL/1 v0.7 camera timing, auto exposure and telemetry (draft) ----
  std::string get_device_alias(int timeout_ms = 1500);
  Response set_device_alias(const std::string& alias, int timeout_ms = 1500);
  std::string get_mount_path(int timeout_ms = 1500);

  std::uint32_t get_line_period_us(int timeout_ms = 1500);
  Response set_line_period_us(std::uint32_t value, int timeout_ms = 1500);
  std::uint32_t get_frame_rate_x100(int timeout_ms = 1500);
  Response set_frame_rate_x100(std::uint32_t value, int timeout_ms = 1500);
  std::uint8_t get_timing_mode(int timeout_ms = 1500);
  Response set_timing_mode(std::uint8_t value, int timeout_ms = 1500);

  objects::AutoExposure get_auto_exposure(int timeout_ms = 1500);
  Response set_auto_exposure(const objects::AutoExposure& value, int timeout_ms = 1500);
  objects::AutoExposureState get_auto_exposure_state(int timeout_ms = 1500);
  Response auto_exposure_once(std::uint16_t timeout_ms = 0, int rpc_timeout_ms = 1500);
  objects::FocusResult autofocus(std::uint8_t mode, const objects::Roi& roi,
                             std::uint16_t timeout_ms = 0, int rpc_timeout_ms = 1500);

  objects::CaptureProfile get_capture_profile(int timeout_ms = 1500);
  Response set_capture_profile(const objects::CaptureProfile& value, int timeout_ms = 1500);

  objects::Position get_position(int timeout_ms = 1500);
  objects::Attitude get_attitude(int timeout_ms = 1500);
  objects::FlightStatus get_flight_status(int timeout_ms = 1500);
  objects::TimeSyncStatus get_time_sync_status(int timeout_ms = 1500);

  std::int32_t get_rgb_focus(int timeout_ms = 1500);
  Response set_rgb_focus(std::int32_t value, int timeout_ms = 1500);
  std::int16_t get_rgb_ev_x10(int timeout_ms = 1500);
  Response set_rgb_ev_x10(std::int16_t value, int timeout_ms = 1500);
  float get_lens_focal_mm(int timeout_ms = 1500);
  Response set_lens_focal_mm(float value, int timeout_ms = 1500);

  std::uint8_t get_storage_target(int timeout_ms = 1500);
  Response set_storage_target(std::uint8_t value, int timeout_ms = 1500);

  objects::GimbalState get_gimbal_state(int timeout_ms = 1500);
  objects::GimbalLimits get_gimbal_limits(int timeout_ms = 1500);
  Response gimbal_control(const objects::GimbalControl& value, int timeout_ms = 1500);
  Response gimbal_reset(std::uint8_t mode, int timeout_ms = 1500);
  Response gimbal_sweep_start(const objects::GimbalSweepStart& value, int timeout_ms = 1500);
  Response gimbal_sweep_stop(int timeout_ms = 1500);
  objects::GimbalSweepStatus get_gimbal_sweep_status(int timeout_ms = 1500);

  std::uint32_t copy_session(std::uint32_t source_session, const std::string& destination_name,
                             std::uint32_t confirm, int timeout_ms = 1500);
  objects::CopyProgress get_copy_progress(std::uint32_t job_id, int timeout_ms = 1500);

  objects::PowerStatus get_power_status(int timeout_ms = 1500);
  objects::CpuStatus get_cpu_status(int timeout_ms = 1500);
  Response shutdown(std::uint8_t mode, int timeout_ms = 1500);

  // Generic device control (GRP=0xB): motors, electrical I/O, sensors, periodic.
  std::uint16_t get_device_count(int timeout_ms = 1500);
  std::vector<std::uint16_t> list_device_ids(int timeout_ms = 1500);
  device::DeviceDescriptor get_device_descriptor(std::uint16_t device_id,
                                                 int timeout_ms = 1500);
  std::vector<std::uint8_t> list_channel_ids(std::uint16_t device_id,
                                             int timeout_ms = 1500);
  device::ChannelDescriptor get_channel_descriptor(std::uint32_t uid,
                                                   int timeout_ms = 1500);

  Response control_bool(std::uint32_t uid, bool value, int timeout_ms = 1500);
  Response control_numeric(std::uint32_t uid, float value, int timeout_ms = 1500);
  Response move_angle(std::uint32_t uid, float angle_deg, float speed_dps,
                      float accel_dps2, std::uint8_t mode = 0,
                      int timeout_ms = 1500);
  Response move_travel(std::uint32_t uid, float travel_mm, float speed_mm_s,
                       float accel_mm_s2, std::uint8_t mode = 0,
                       int timeout_ms = 1500);
  Response home_motor(std::uint32_t uid, std::uint8_t direction = 2,
                      int timeout_ms = 1500);
  Response stop_motor(std::uint32_t uid, std::uint8_t mode = 0,
                      int timeout_ms = 1500);
  device::MotorStatus get_motor_status(std::uint32_t uid, int timeout_ms = 1500);
  bool read_sensor_bool(std::uint32_t uid, int timeout_ms = 1500);
  float read_sensor_numeric(std::uint32_t uid, int timeout_ms = 1500);
  device::Encoder read_encoder(std::uint32_t uid, int timeout_ms = 1500);
  device::DeviceStatus get_device_status(std::uint32_t uid, int timeout_ms = 1500);

  Response start_periodic(std::uint32_t uid, const device::PeriodicStart& value,
                          int timeout_ms = 1500);
  Response stop_periodic(std::uint32_t uid, std::uint8_t mode = 0,
                         int timeout_ms = 1500);
  device::PeriodicStatus get_periodic_status(std::uint32_t uid, int timeout_ms = 1500);

  // MGMT hello establishes the connection's control epoch and enables page 1.
  void hello(std::uint32_t client_epoch = 0x4F544C01);
  // Re-open a TCP link and re-send hello when one was previously established.
  bool reconnect();
  // MGMT subscribe: page 0 cancels all, period 0 disables the page.
  std::uint16_t subscribe(std::uint8_t page, std::uint16_t period_ms, std::uint16_t ttl_s);

  std::uint8_t node() const { return node_; }
  bool helloed() const { return helloed_; }

 private:
  otl::optional<Event> parse_event(const Message& message) const;
  otl::optional<Telemetry> parse_telemetry(const Message& message) const;
  Endpoint endpoint_;
  std::uint8_t node_ = 1;
  std::uint16_t next_tid_ = 0x1000;
  std::deque<Event> pending_events_;
  std::deque<Telemetry> pending_telemetry_;
  bool helloed_ = false;
  std::uint32_t client_epoch_ = 0;
  bool reconnecting_ = false;
};

}  // namespace otl
