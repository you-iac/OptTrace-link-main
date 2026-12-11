#pragma once

#include "otl/crc.hpp"
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace otl {
namespace objects {

// v0.7 camera timing and exposure objects. All wire layouts are little-endian
// and packed without alignment padding.

struct Roi {
  std::uint16_t x0 = 0;
  std::uint16_t y0 = 0;
  std::uint16_t width = 0;
  std::uint16_t height = 0;
};

struct AutoExposure {
  std::uint8_t enable = 0;
  std::uint8_t mode = 0;        // 0 off, 1 continuous, 2 once
  std::uint8_t metering = 0;    // 0 average, 1 center, 2 spot, 3 roi
  std::uint8_t flags = 0;       // bit0 freeze, bit1 highlight, bit2 roi valid
  std::uint16_t target_luma = 500;
  Roi roi{};
  std::uint32_t min_exposure_us = 100;
  std::uint32_t max_exposure_us = 100000;
  std::uint16_t max_gain_x100 = 2400;
  std::uint8_t speed = 1;
  std::uint8_t reserved[3] = {0, 0, 0};
};

struct AutoExposureState {
  std::uint8_t state = 0;  // 0 idle, 1 converging, 2 locked, 3 failed
  std::uint8_t flags = 0;  // bit0 converged, bit1 exposure limit, bit2 gain limit
  std::uint8_t reserved[2] = {0, 0};
  std::uint32_t applied_exposure_us = 0;
  std::uint16_t applied_gain_x100 = 0;
  std::uint16_t current_luma = 0;
  std::uint16_t target_luma = 0;
  std::uint8_t reserved2[2] = {0, 0};
};

struct FocusResult {
  std::uint32_t job_id = 0;
  std::int32_t position = 0;
  float score = 0.0f;
  std::uint8_t result = 0;
  std::uint8_t reserved[3] = {0, 0, 0};
};

struct CaptureProfile {
  std::uint8_t scan_mode = 0;  // 0 push, 1 whisk pitch, 2 whisk roll, 3 free, 4 hover
  std::uint8_t scan_axis = 0;  // 0 pitch, 1 roll
  std::uint8_t flags = 0;      // bit0 save rgb, bit1 auto speed, bit2 auto duration
  std::uint8_t reserved = 0;
  std::uint16_t scan_half_angle_deg = 0;
  std::uint32_t duration_s = 0;
  std::uint16_t flight_speed_dm_s = 0;
  std::uint16_t lens_focal_mm = 0;
  std::uint16_t reserved2 = 0;
};

/* 光学/相机参数（0x2:0x20，12 B） */
struct OpticsConfig {
  std::uint32_t exposure_us = 0;
  std::uint32_t fps_x100 = 0;
  std::uint16_t gain_x100 = 0;
  std::uint8_t binw = 1;
  std::uint8_t binh = 1;
};

/* 最近错误（0x4:0x03，20 B） */
struct ErrorRecord {
  std::uint16_t code = 0;
  std::uint8_t error_class = 0;
  std::uint16_t seq = 0;
  std::uint64_t utc_ns = 0;
  std::uint8_t src_grp = 0;
  std::uint8_t src_obj = 0;
  std::uint8_t sub = 0;
  std::uint32_t detail = 0;
};

/* 像素合并（0x2:0x04，2 B） */
struct Binning {
  std::uint8_t x = 1;
  std::uint8_t y = 1;
};
struct Position {
  std::uint8_t fix_type = 0;
  std::uint8_t flags = 0;
  std::uint8_t satellites = 0;
  std::uint8_t reserved = 0;
  double latitude_deg = 0.0;
  double longitude_deg = 0.0;
  float altitude_m = 0.0f;
  float hdop = 0.0f;
  std::uint64_t utc_ns = 0;
  std::uint16_t age_ms = 0;
  std::uint16_t reserved2 = 0;
};

struct Attitude {
  float q0 = 1.0f;
  float q1 = 0.0f;
  float q2 = 0.0f;
  float q3 = 0.0f;
  float roll_deg = 0.0f;
  float pitch_deg = 0.0f;
  float yaw_deg = 0.0f;
  std::uint8_t flags = 0;
  std::uint8_t reserved[3] = {0, 0, 0};
};

struct FlightStatus {
  std::uint8_t flight_status = 0;
  std::uint8_t display_mode = 0;
  std::uint8_t reserved[2] = {0, 0};
  float height_m = 0.0f;
  float speed_mps = 0.0f;
  float vertical_speed_mps = 0.0f;
  std::uint64_t utc_ns = 0;
};

struct TimeSyncStatus {
  std::uint8_t source = 0;
  std::uint8_t pps_state = 0;
  std::uint16_t flags = 0;
  std::uint32_t last_pps_age_ms = 0;
  std::uint32_t uncertainty_ns = 0;
  std::uint64_t utc_ns = 0;
  std::uint32_t reserved = 0;
};

struct GimbalState {
  std::uint8_t mode = 0;          // 0 off, 1 follow, 2 lock, 3 free, 4 sweep
  std::uint8_t mounted_upward = 0;
  std::uint8_t reset_state = 0;   // 0 idle, 1 resetting, 2 done, 3 failed
  std::uint8_t fault = 0;
  float pitch_deg = 0.0f;
  float roll_deg = 0.0f;
  float yaw_deg = 0.0f;
  std::uint64_t utc_ns = 0;
  std::uint32_t flags = 0;
};

struct GimbalLimits {
  float pitch_min_deg = -90.0f;
  float pitch_max_deg = 90.0f;
  float roll_min_deg = -90.0f;
  float roll_max_deg = 90.0f;
  float yaw_min_deg = -180.0f;
  float yaw_max_deg = 180.0f;
  std::uint32_t flags = 0;
};

struct GimbalControl {
  std::uint8_t mode = 0;       // 0 absolute, 1 relative, 2 speed
  std::uint8_t axis_mask = 0x07;  // bit0 pitch, bit1 roll, bit2 yaw
  std::uint8_t reserved[2] = {0, 0};
  float pitch_deg = 0.0f;
  float roll_deg = 0.0f;
  float yaw_deg = 0.0f;
  std::uint16_t duration_ms = 0;
  std::uint16_t reserved2 = 0;
};

struct GimbalSweepStart {
  std::uint8_t axis = 0;  // 0 pitch, 1 roll
  std::uint8_t reserved = 0;
  std::uint16_t half_angle_deg = 0;
  std::uint32_t period_ms = 0;
  std::uint16_t speed_dps = 0;
  std::uint16_t count = 0;
};

struct GimbalSweepStatus {
  std::uint32_t job_id = 0;
  std::uint32_t period_ms = 0;
  std::uint16_t count_total = 0;
  std::uint16_t count_done = 0;
  float current_angle_deg = 0.0f;
  std::uint8_t state = 0;
  std::uint8_t reserved[3] = {0, 0, 0};
};

struct CopyProgress {
  std::uint32_t job_id = 0;
  std::uint8_t state = 0;  // 0 idle, 1 copying, 2 done, 3 failed
  std::uint8_t percent = 0;
  std::uint8_t reserved[2] = {0, 0};
  std::uint32_t eta_s = 0;
  std::uint64_t bytes_done = 0;
  std::uint64_t bytes_total = 0;
};

struct PowerStatus {
  std::uint32_t input_voltage_mv = 0;
  std::uint32_t input_current_ma = 0;
  std::int16_t board_temp_c_x10 = 0;
  std::uint16_t reserved = 0;
};

struct CpuStatus {
  std::int16_t cpu_temp_c_x10 = 0;
  std::uint16_t cpu_freq_mhz = 0;
};

namespace detail {

inline void put_u16(std::vector<std::uint8_t>& out, std::uint16_t value) {
  out.push_back(static_cast<std::uint8_t>(value & 0xFF));
  out.push_back(static_cast<std::uint8_t>((value >> 8) & 0xFF));
}

inline void put_u32(std::vector<std::uint8_t>& out, std::uint32_t value) {
  for (int i = 0; i < 4; ++i) {
    out.push_back(static_cast<std::uint8_t>((value >> (8 * i)) & 0xFF));
  }
}

inline void put_u64(std::vector<std::uint8_t>& out, std::uint64_t value) {
  for (int i = 0; i < 8; ++i) {
    out.push_back(static_cast<std::uint8_t>((value >> (8 * i)) & 0xFF));
  }
}

inline void put_f32(std::vector<std::uint8_t>& out, float value) {
  std::uint32_t bits = 0;
  std::memcpy(&bits, &value, sizeof(bits));
  put_u32(out, bits);
}

inline void put_f64(std::vector<std::uint8_t>& out, double value) {
  std::uint64_t bits = 0;
  std::memcpy(&bits, &value, sizeof(bits));
  put_u64(out, bits);
}

inline bool get_u16(const std::vector<std::uint8_t>& in, std::size_t& offset,
                    std::uint16_t& value) {
  if (offset + 2 > in.size()) return false;
  value = static_cast<std::uint16_t>(in[offset]) |
          static_cast<std::uint16_t>(in[offset + 1] << 8);
  offset += 2;
  return true;
}

inline bool get_u32(const std::vector<std::uint8_t>& in, std::size_t& offset,
                    std::uint32_t& value) {
  if (offset + 4 > in.size()) return false;
  value = static_cast<std::uint32_t>(in[offset]) |
          (static_cast<std::uint32_t>(in[offset + 1]) << 8) |
          (static_cast<std::uint32_t>(in[offset + 2]) << 16) |
          (static_cast<std::uint32_t>(in[offset + 3]) << 24);
  offset += 4;
  return true;
}

inline bool get_u64(const std::vector<std::uint8_t>& in, std::size_t& offset,
                    std::uint64_t& value) {
  if (offset + 8 > in.size()) return false;
  value = 0;
  for (int i = 0; i < 8; ++i) {
    value |= static_cast<std::uint64_t>(in[offset + i]) << (8 * i);
  }
  offset += 8;
  return true;
}

inline bool get_f32(const std::vector<std::uint8_t>& in, std::size_t& offset, float& value) {
  std::uint32_t bits = 0;
  if (!get_u32(in, offset, bits)) return false;
  std::memcpy(&value, &bits, sizeof(value));
  return true;
}

inline bool get_f64(const std::vector<std::uint8_t>& in, std::size_t& offset, double& value) {
  std::uint64_t bits = 0;
  if (!get_u64(in, offset, bits)) return false;
  std::memcpy(&value, &bits, sizeof(value));
  return true;
}

inline bool get_u8(const std::vector<std::uint8_t>& in, std::size_t& offset,
                   std::uint8_t& value) {
  if (offset + 1 > in.size()) return false;
  value = in[offset++];
  return true;
}

inline std::uint16_t peek_u16(const std::vector<std::uint8_t>& in, std::size_t off) {
  return static_cast<std::uint16_t>(in[off] | (in[off + 1] << 8));
}
inline std::uint32_t peek_u32(const std::vector<std::uint8_t>& in, std::size_t off) {
  return static_cast<std::uint32_t>(in[off]) | (static_cast<std::uint32_t>(in[off + 1]) << 8) |
         (static_cast<std::uint32_t>(in[off + 2]) << 16) |
         (static_cast<std::uint32_t>(in[off + 3]) << 24);
}
inline std::uint64_t peek_u64(const std::vector<std::uint8_t>& in, std::size_t off) {
  return static_cast<std::uint64_t>(peek_u32(in, off)) |
         (static_cast<std::uint64_t>(peek_u32(in, off + 4)) << 32);
}
}  // namespace detail

inline std::vector<std::uint8_t> encode(const AutoExposure& value) {
  std::vector<std::uint8_t> out;
  out.reserve(28);
  out.push_back(value.enable);
  out.push_back(value.mode);
  out.push_back(value.metering);
  out.push_back(value.flags);
  detail::put_u16(out, value.target_luma);
  detail::put_u16(out, value.roi.x0);
  detail::put_u16(out, value.roi.y0);
  detail::put_u16(out, value.roi.width);
  detail::put_u16(out, value.roi.height);
  detail::put_u32(out, value.min_exposure_us);
  detail::put_u32(out, value.max_exposure_us);
  detail::put_u16(out, value.max_gain_x100);
  out.push_back(value.speed);
  out.insert(out.end(), value.reserved, value.reserved + 3);
  return out;
}

inline bool decode(const std::vector<std::uint8_t>& in, AutoExposure& value) {
  if (in.size() < 28) return false;
  std::size_t offset = 0;
  value.enable = in[offset++];
  value.mode = in[offset++];
  value.metering = in[offset++];
  value.flags = in[offset++];
  if (!detail::get_u16(in, offset, value.target_luma)) return false;
  if (!detail::get_u16(in, offset, value.roi.x0)) return false;
  if (!detail::get_u16(in, offset, value.roi.y0)) return false;
  if (!detail::get_u16(in, offset, value.roi.width)) return false;
  if (!detail::get_u16(in, offset, value.roi.height)) return false;
  if (!detail::get_u32(in, offset, value.min_exposure_us)) return false;
  if (!detail::get_u32(in, offset, value.max_exposure_us)) return false;
  if (!detail::get_u16(in, offset, value.max_gain_x100)) return false;
  value.speed = in[offset++];
  for (std::size_t i = 0; i < 3; ++i) value.reserved[i] = in[offset++];
  return true;
}

inline std::vector<std::uint8_t> encode(const AutoExposureState& value) {
  std::vector<std::uint8_t> out;
  out.reserve(16);
  out.push_back(value.state);
  out.push_back(value.flags);
  out.insert(out.end(), value.reserved, value.reserved + 2);
  detail::put_u32(out, value.applied_exposure_us);
  detail::put_u16(out, value.applied_gain_x100);
  detail::put_u16(out, value.current_luma);
  detail::put_u16(out, value.target_luma);
  out.insert(out.end(), value.reserved2, value.reserved2 + 2);
  return out;
}

inline bool decode(const std::vector<std::uint8_t>& in, AutoExposureState& value) {
  if (in.size() < 16) return false;
  std::size_t offset = 0;
  value.state = in[offset++];
  value.flags = in[offset++];
  for (std::size_t i = 0; i < 2; ++i) value.reserved[i] = in[offset++];
  if (!detail::get_u32(in, offset, value.applied_exposure_us)) return false;
  if (!detail::get_u16(in, offset, value.applied_gain_x100)) return false;
  if (!detail::get_u16(in, offset, value.current_luma)) return false;
  if (!detail::get_u16(in, offset, value.target_luma)) return false;
  for (std::size_t i = 0; i < 2; ++i) value.reserved2[i] = in[offset++];
  return true;
}

inline std::vector<std::uint8_t> encode(const FocusResult& value) {
  std::vector<std::uint8_t> out;
  out.reserve(16);
  detail::put_u32(out, value.job_id);
  detail::put_u32(out, static_cast<std::uint32_t>(value.position));
  detail::put_f32(out, value.score);
  out.push_back(value.result);
  out.insert(out.end(), value.reserved, value.reserved + 3);
  return out;
}

inline bool decode(const std::vector<std::uint8_t>& in, FocusResult& value) {
  if (in.size() < 16) return false;
  std::size_t offset = 0;
  std::uint32_t position = 0;
  if (!detail::get_u32(in, offset, value.job_id)) return false;
  if (!detail::get_u32(in, offset, position)) return false;
  value.position = static_cast<std::int32_t>(position);
  if (!detail::get_f32(in, offset, value.score)) return false;
  value.result = in[offset++];
  for (std::size_t i = 0; i < 3; ++i) value.reserved[i] = in[offset++];
  return true;
}

inline std::vector<std::uint8_t> encode(const CaptureProfile& value) {
  std::vector<std::uint8_t> out;
  out.reserve(16);
  out.push_back(value.scan_mode);
  out.push_back(value.scan_axis);
  out.push_back(value.flags);
  out.push_back(value.reserved);
  detail::put_u16(out, value.scan_half_angle_deg);
  detail::put_u32(out, value.duration_s);
  detail::put_u16(out, value.flight_speed_dm_s);
  detail::put_u16(out, value.lens_focal_mm);
  detail::put_u16(out, value.reserved2);
  return out;
}

inline bool decode(const std::vector<std::uint8_t>& in, CaptureProfile& value) {
  if (in.size() < 16) return false;
  std::size_t offset = 0;
  value.scan_mode = in[offset++];
  value.scan_axis = in[offset++];
  value.flags = in[offset++];
  value.reserved = in[offset++];
  if (!detail::get_u16(in, offset, value.scan_half_angle_deg)) return false;
  if (!detail::get_u32(in, offset, value.duration_s)) return false;
  if (!detail::get_u16(in, offset, value.flight_speed_dm_s)) return false;
  if (!detail::get_u16(in, offset, value.lens_focal_mm)) return false;
  if (!detail::get_u16(in, offset, value.reserved2)) return false;
  return true;
}

inline std::vector<std::uint8_t> encode(const OpticsConfig& value) {
  std::vector<std::uint8_t> out;
  out.reserve(12);
  detail::put_u32(out, value.exposure_us);
  detail::put_u32(out, value.fps_x100);
  detail::put_u16(out, value.gain_x100);
  out.push_back(value.binw);
  out.push_back(value.binh);
  return out;
}

inline bool decode(const std::vector<std::uint8_t>& in, OpticsConfig& value) {
  if (in.size() < 12) return false;
  std::size_t offset = 0;
  if (!detail::get_u32(in, offset, value.exposure_us)) return false;
  if (!detail::get_u32(in, offset, value.fps_x100)) return false;
  if (!detail::get_u16(in, offset, value.gain_x100)) return false;
  value.binw = in[offset++];
  value.binh = in[offset++];
  return true;
}

inline std::vector<std::uint8_t> encode(const Binning& value) {
  return {value.x, value.y};
}

inline bool decode(const std::vector<std::uint8_t>& in, Binning& value) {
  if (in.size() < 2) return false;
  value.x = in[0];
  value.y = in[1];
  return true;
}

inline std::vector<std::uint8_t> encode(const ErrorRecord& value) {
  std::vector<std::uint8_t> out;
  out.reserve(20);
  detail::put_u16(out, value.code);
  out.push_back(value.error_class);
  detail::put_u16(out, value.seq);
  detail::put_u64(out, value.utc_ns);
  out.push_back(value.src_grp);
  out.push_back(value.src_obj);
  out.push_back(value.sub);
  detail::put_u32(out, value.detail);
  return out;
}

inline bool decode(const std::vector<std::uint8_t>& in, ErrorRecord& value) {
  if (in.size() < 20) return false;
  std::size_t offset = 0;
  if (!detail::get_u16(in, offset, value.code)) return false;
  value.error_class = in[offset++];
  if (!detail::get_u16(in, offset, value.seq)) return false;
  if (!detail::get_u64(in, offset, value.utc_ns)) return false;
  value.src_grp = in[offset++];
  value.src_obj = in[offset++];
  value.sub = in[offset++];
  if (!detail::get_u32(in, offset, value.detail)) return false;
  return true;
}

inline std::vector<std::uint8_t> encode(const Position& value) {
  std::vector<std::uint8_t> out;
  out.reserve(40);
  out.push_back(value.fix_type);
  out.push_back(value.flags);
  out.push_back(value.satellites);
  out.push_back(value.reserved);
  detail::put_f64(out, value.latitude_deg);
  detail::put_f64(out, value.longitude_deg);
  detail::put_f32(out, value.altitude_m);
  detail::put_f32(out, value.hdop);
  detail::put_u64(out, value.utc_ns);
  detail::put_u16(out, value.age_ms);
  detail::put_u16(out, value.reserved2);
  return out;
}

inline bool decode(const std::vector<std::uint8_t>& in, Position& value) {
  if (in.size() < 40) return false;
  std::size_t offset = 0;
  value.fix_type = in[offset++];
  value.flags = in[offset++];
  value.satellites = in[offset++];
  value.reserved = in[offset++];
  if (!detail::get_f64(in, offset, value.latitude_deg)) return false;
  if (!detail::get_f64(in, offset, value.longitude_deg)) return false;
  if (!detail::get_f32(in, offset, value.altitude_m)) return false;
  if (!detail::get_f32(in, offset, value.hdop)) return false;
  if (!detail::get_u64(in, offset, value.utc_ns)) return false;
  if (!detail::get_u16(in, offset, value.age_ms)) return false;
  if (!detail::get_u16(in, offset, value.reserved2)) return false;
  return true;
}

inline std::vector<std::uint8_t> encode(const Attitude& value) {
  std::vector<std::uint8_t> out;
  out.reserve(32);
  detail::put_f32(out, value.q0);
  detail::put_f32(out, value.q1);
  detail::put_f32(out, value.q2);
  detail::put_f32(out, value.q3);
  detail::put_f32(out, value.roll_deg);
  detail::put_f32(out, value.pitch_deg);
  detail::put_f32(out, value.yaw_deg);
  out.push_back(value.flags);
  out.insert(out.end(), value.reserved, value.reserved + 3);
  return out;
}

inline bool decode(const std::vector<std::uint8_t>& in, Attitude& value) {
  if (in.size() < 32) return false;
  std::size_t offset = 0;
  if (!detail::get_f32(in, offset, value.q0)) return false;
  if (!detail::get_f32(in, offset, value.q1)) return false;
  if (!detail::get_f32(in, offset, value.q2)) return false;
  if (!detail::get_f32(in, offset, value.q3)) return false;
  if (!detail::get_f32(in, offset, value.roll_deg)) return false;
  if (!detail::get_f32(in, offset, value.pitch_deg)) return false;
  if (!detail::get_f32(in, offset, value.yaw_deg)) return false;
  value.flags = in[offset++];
  for (std::size_t i = 0; i < 3; ++i) value.reserved[i] = in[offset++];
  return true;
}

inline std::vector<std::uint8_t> encode(const FlightStatus& value) {
  std::vector<std::uint8_t> out;
  out.reserve(24);
  out.push_back(value.flight_status);
  out.push_back(value.display_mode);
  out.insert(out.end(), value.reserved, value.reserved + 2);
  detail::put_f32(out, value.height_m);
  detail::put_f32(out, value.speed_mps);
  detail::put_f32(out, value.vertical_speed_mps);
  detail::put_u64(out, value.utc_ns);
  return out;
}

inline bool decode(const std::vector<std::uint8_t>& in, FlightStatus& value) {
  if (in.size() < 24) return false;
  std::size_t offset = 0;
  value.flight_status = in[offset++];
  value.display_mode = in[offset++];
  for (std::size_t i = 0; i < 2; ++i) value.reserved[i] = in[offset++];
  if (!detail::get_f32(in, offset, value.height_m)) return false;
  if (!detail::get_f32(in, offset, value.speed_mps)) return false;
  if (!detail::get_f32(in, offset, value.vertical_speed_mps)) return false;
  if (!detail::get_u64(in, offset, value.utc_ns)) return false;
  return true;
}

inline std::vector<std::uint8_t> encode(const TimeSyncStatus& value) {
  std::vector<std::uint8_t> out;
  out.reserve(24);
  out.push_back(value.source);
  out.push_back(value.pps_state);
  detail::put_u16(out, value.flags);
  detail::put_u32(out, value.last_pps_age_ms);
  detail::put_u32(out, value.uncertainty_ns);
  detail::put_u64(out, value.utc_ns);
  detail::put_u32(out, value.reserved);
  return out;
}

inline bool decode(const std::vector<std::uint8_t>& in, TimeSyncStatus& value) {
  if (in.size() < 24) return false;
  std::size_t offset = 0;
  value.source = in[offset++];
  value.pps_state = in[offset++];
  if (!detail::get_u16(in, offset, value.flags)) return false;
  if (!detail::get_u32(in, offset, value.last_pps_age_ms)) return false;
  if (!detail::get_u32(in, offset, value.uncertainty_ns)) return false;
  if (!detail::get_u64(in, offset, value.utc_ns)) return false;
  if (!detail::get_u32(in, offset, value.reserved)) return false;
  return true;
}

inline std::vector<std::uint8_t> encode(const GimbalState& value) {
  std::vector<std::uint8_t> out;
  out.reserve(28);
  out.push_back(value.mode);
  out.push_back(value.mounted_upward);
  out.push_back(value.reset_state);
  out.push_back(value.fault);
  detail::put_f32(out, value.pitch_deg);
  detail::put_f32(out, value.roll_deg);
  detail::put_f32(out, value.yaw_deg);
  detail::put_u64(out, value.utc_ns);
  detail::put_u32(out, value.flags);
  return out;
}

inline bool decode(const std::vector<std::uint8_t>& in, GimbalState& value) {
  if (in.size() < 28) return false;
  std::size_t offset = 0;
  value.mode = in[offset++];
  value.mounted_upward = in[offset++];
  value.reset_state = in[offset++];
  value.fault = in[offset++];
  if (!detail::get_f32(in, offset, value.pitch_deg)) return false;
  if (!detail::get_f32(in, offset, value.roll_deg)) return false;
  if (!detail::get_f32(in, offset, value.yaw_deg)) return false;
  if (!detail::get_u64(in, offset, value.utc_ns)) return false;
  if (!detail::get_u32(in, offset, value.flags)) return false;
  return true;
}

inline std::vector<std::uint8_t> encode(const GimbalLimits& value) {
  std::vector<std::uint8_t> out;
  out.reserve(28);
  detail::put_f32(out, value.pitch_min_deg);
  detail::put_f32(out, value.pitch_max_deg);
  detail::put_f32(out, value.roll_min_deg);
  detail::put_f32(out, value.roll_max_deg);
  detail::put_f32(out, value.yaw_min_deg);
  detail::put_f32(out, value.yaw_max_deg);
  detail::put_u32(out, value.flags);
  return out;
}

inline bool decode(const std::vector<std::uint8_t>& in, GimbalLimits& value) {
  if (in.size() < 28) return false;
  std::size_t offset = 0;
  if (!detail::get_f32(in, offset, value.pitch_min_deg)) return false;
  if (!detail::get_f32(in, offset, value.pitch_max_deg)) return false;
  if (!detail::get_f32(in, offset, value.roll_min_deg)) return false;
  if (!detail::get_f32(in, offset, value.roll_max_deg)) return false;
  if (!detail::get_f32(in, offset, value.yaw_min_deg)) return false;
  if (!detail::get_f32(in, offset, value.yaw_max_deg)) return false;
  if (!detail::get_u32(in, offset, value.flags)) return false;
  return true;
}

inline std::vector<std::uint8_t> encode(const GimbalControl& value) {
  std::vector<std::uint8_t> out;
  out.reserve(20);
  out.push_back(value.mode);
  out.push_back(value.axis_mask);
  out.insert(out.end(), value.reserved, value.reserved + 2);
  detail::put_f32(out, value.pitch_deg);
  detail::put_f32(out, value.roll_deg);
  detail::put_f32(out, value.yaw_deg);
  detail::put_u16(out, value.duration_ms);
  detail::put_u16(out, value.reserved2);
  return out;
}

inline bool decode(const std::vector<std::uint8_t>& in, GimbalControl& value) {
  if (in.size() < 20) return false;
  std::size_t offset = 0;
  value.mode = in[offset++];
  value.axis_mask = in[offset++];
  for (std::size_t i = 0; i < 2; ++i) value.reserved[i] = in[offset++];
  if (!detail::get_f32(in, offset, value.pitch_deg)) return false;
  if (!detail::get_f32(in, offset, value.roll_deg)) return false;
  if (!detail::get_f32(in, offset, value.yaw_deg)) return false;
  if (!detail::get_u16(in, offset, value.duration_ms)) return false;
  if (!detail::get_u16(in, offset, value.reserved2)) return false;
  return true;
}

inline std::vector<std::uint8_t> encode(const GimbalSweepStart& value) {
  std::vector<std::uint8_t> out;
  out.reserve(12);
  out.push_back(value.axis);
  out.push_back(value.reserved);
  detail::put_u16(out, value.half_angle_deg);
  detail::put_u32(out, value.period_ms);
  detail::put_u16(out, value.speed_dps);
  detail::put_u16(out, value.count);
  return out;
}

inline bool decode(const std::vector<std::uint8_t>& in, GimbalSweepStart& value) {
  if (in.size() < 12) return false;
  std::size_t offset = 0;
  value.axis = in[offset++];
  value.reserved = in[offset++];
  if (!detail::get_u16(in, offset, value.half_angle_deg)) return false;
  if (!detail::get_u32(in, offset, value.period_ms)) return false;
  if (!detail::get_u16(in, offset, value.speed_dps)) return false;
  if (!detail::get_u16(in, offset, value.count)) return false;
  return true;
}

inline std::vector<std::uint8_t> encode(const GimbalSweepStatus& value) {
  std::vector<std::uint8_t> out;
  out.reserve(20);
  detail::put_u32(out, value.job_id);
  detail::put_u32(out, value.period_ms);
  detail::put_u16(out, value.count_total);
  detail::put_u16(out, value.count_done);
  detail::put_f32(out, value.current_angle_deg);
  out.push_back(value.state);
  out.insert(out.end(), value.reserved, value.reserved + 3);
  return out;
}

inline bool decode(const std::vector<std::uint8_t>& in, GimbalSweepStatus& value) {
  if (in.size() < 20) return false;
  std::size_t offset = 0;
  if (!detail::get_u32(in, offset, value.job_id)) return false;
  if (!detail::get_u32(in, offset, value.period_ms)) return false;
  if (!detail::get_u16(in, offset, value.count_total)) return false;
  if (!detail::get_u16(in, offset, value.count_done)) return false;
  if (!detail::get_f32(in, offset, value.current_angle_deg)) return false;
  value.state = in[offset++];
  for (std::size_t i = 0; i < 3; ++i) value.reserved[i] = in[offset++];
  return true;
}

inline std::vector<std::uint8_t> encode(const CopyProgress& value) {
  std::vector<std::uint8_t> out;
  out.reserve(28);
  detail::put_u32(out, value.job_id);
  out.push_back(value.state);
  out.push_back(value.percent);
  out.insert(out.end(), value.reserved, value.reserved + 2);
  detail::put_u32(out, value.eta_s);
  detail::put_u64(out, value.bytes_done);
  detail::put_u64(out, value.bytes_total);
  return out;
}

inline bool decode(const std::vector<std::uint8_t>& in, CopyProgress& value) {
  if (in.size() < 28) return false;
  std::size_t offset = 0;
  if (!detail::get_u32(in, offset, value.job_id)) return false;
  value.state = in[offset++];
  value.percent = in[offset++];
  for (std::size_t i = 0; i < 2; ++i) value.reserved[i] = in[offset++];
  if (!detail::get_u32(in, offset, value.eta_s)) return false;
  if (!detail::get_u64(in, offset, value.bytes_done)) return false;
  if (!detail::get_u64(in, offset, value.bytes_total)) return false;
  return true;
}

// ---- 会话/文件/预览（L3 数据访问） ----
struct SessionEntry {
  std::uint32_t session_id = 0;
  std::uint8_t state = 0;      // 设备定义（本设备：2 运行中、4 完成）
  std::uint32_t task_id = 0;
  std::uint64_t created_utc_ns = 0;
};

struct FileEntry {
  std::uint16_t file_id = 0;
  std::uint8_t kind = 0;   // 0 原始 1 元数据 2 预览图 3 标定 4 清单
  std::uint8_t flags = 0;  // bit0 完整、bit1 可读、bit2 受保护
  std::uint64_t size = 0;
  std::uint32_t crc32c = 0;
  std::string name;
};

struct PreviewSource {
  std::uint8_t source = 0;
  std::uint8_t state = 0;  // 0 可用 1 使用中 2 忙 3 不可用
  std::string name;
};

struct PreviewState {
  std::uint32_t stream_id = 0;
  std::uint8_t state = 0;
  std::uint8_t source = 0;
  std::uint16_t fps_x10 = 0;
  std::uint16_t last_frame_age_ms = 0;
};

struct PreviewProfile {
  std::uint8_t profile_id = 0;
  std::uint8_t codec = 0;  // 0 H.264 1 HEVC 2 MJPEG 3 设备
  std::uint16_t width = 0;
  std::uint16_t height = 0;
  std::uint16_t fps_x10 = 0;
  std::uint32_t bitrate_kbps = 0;
};

inline bool decode_sessions(const std::vector<std::uint8_t>& in,
                            std::vector<SessionEntry>* out) {
  if (out == nullptr || in.size() % 17 != 0) return false;
  out->clear();
  for (std::size_t off = 0; off + 17 <= in.size(); off += 17) {
    SessionEntry entry;
    entry.session_id = detail::peek_u32(in, off);
    entry.state = in[off + 4];
    entry.task_id = detail::peek_u32(in, off + 5);
    entry.created_utc_ns = detail::peek_u64(in, off + 9);
    out->push_back(entry);
  }
  return true;
}

inline bool decode(const std::vector<std::uint8_t>& in, SessionEntry& out) {
  if (in.size() < 17) return false;
  out.session_id = detail::peek_u32(in, 0);
  out.state = in[4];
  out.task_id = detail::peek_u32(in, 5);
  out.created_utc_ns = detail::peek_u64(in, 9);
  return true;
}

inline bool decode_files(const std::vector<std::uint8_t>& in, std::vector<FileEntry>* out) {
  if (out == nullptr) return false;
  out->clear();
  std::size_t off = 0;
  while (off + 17 <= in.size()) {
    FileEntry entry;
    entry.file_id = detail::peek_u16(in, off);
    entry.kind = in[off + 2];
    entry.flags = in[off + 3];
    entry.size = detail::peek_u64(in, off + 4);
    entry.crc32c = detail::peek_u32(in, off + 12);
    const std::uint8_t name_len = in[off + 16];
    if (off + 17 + name_len > in.size()) return false;
    entry.name.assign(in.begin() + static_cast<std::ptrdiff_t>(off + 17),
                      in.begin() + static_cast<std::ptrdiff_t>(off + 17 + name_len));
    out->push_back(entry);
    off += 17 + name_len;
  }
  return off == in.size();
}

inline bool decode_preview_sources(const std::vector<std::uint8_t>& in,
                                   std::vector<PreviewSource>* out) {
  if (out == nullptr) return false;
  out->clear();
  std::size_t off = 0;
  while (off + 3 <= in.size()) {
    PreviewSource entry;
    entry.source = in[off];
    entry.state = in[off + 1];
    const std::uint8_t name_len = in[off + 2];
    if (off + 3 + name_len > in.size()) return false;
    entry.name.assign(in.begin() + static_cast<std::ptrdiff_t>(off + 3),
                      in.begin() + static_cast<std::ptrdiff_t>(off + 3 + name_len));
    out->push_back(entry);
    off += 3 + name_len;
  }
  return off == in.size();
}

inline bool decode(const std::vector<std::uint8_t>& in, PreviewState& out) {
  if (in.size() < 10) return false;
  out.stream_id = detail::peek_u32(in, 0);
  out.state = in[4];
  out.source = in[5];
  out.fps_x10 = detail::peek_u16(in, 6);
  out.last_frame_age_ms = detail::peek_u16(in, 8);
  return true;
}

inline bool decode_preview_profiles(const std::vector<std::uint8_t>& in,
                                    std::vector<PreviewProfile>* out) {
  if (out == nullptr || in.size() % 12 != 0) return false;
  out->clear();
  for (std::size_t off = 0; off + 12 <= in.size(); off += 12) {
    PreviewProfile entry;
    entry.profile_id = in[off];
    entry.codec = in[off + 1];
    entry.width = detail::peek_u16(in, off + 2);
    entry.height = detail::peek_u16(in, off + 4);
    entry.fps_x10 = detail::peek_u16(in, off + 6);
    entry.bitrate_kbps = detail::peek_u32(in, off + 8);
    out->push_back(entry);
  }
  return true;
}
// ---- 对象字典 ----
struct Descriptor {
  std::uint16_t addr = 0;
  std::uint8_t sub = 0;
  std::uint8_t type = 0;
  std::uint8_t access = 0;
  std::uint8_t apply = 0;
  std::uint8_t unit = 0;
  std::uint8_t flags = 0;
  double min_value = 0.0;
  double max_value = 0.0;
  double default_value = 0.0;
};

struct Dictionary {
  std::uint16_t count = 0;
  std::uint16_t revision = 0;
  std::uint32_t crc32c = 0;
  bool crc_valid = false;
  std::vector<Descriptor> descriptors;
};

inline bool decode_descriptor(const std::vector<std::uint8_t>& in, std::size_t offset,
                              Descriptor& out) {
  if (offset + 32 > in.size()) return false;
  out.addr = detail::peek_u16(in, offset);
  out.sub = in[offset + 2];
  out.type = in[offset + 3];
  out.access = in[offset + 4];
  out.apply = in[offset + 5];
  out.unit = in[offset + 6];
  out.flags = in[offset + 7];
  std::size_t cursor = offset + 8;
  if (!detail::get_f64(in, cursor, out.min_value)) return false;
  if (!detail::get_f64(in, cursor, out.max_value)) return false;
  if (!detail::get_f64(in, cursor, out.default_value)) return false;
  return true;
}

inline bool decode(const std::vector<std::uint8_t>& in, Descriptor& out) {
  return decode_descriptor(in, 0, out);
}

inline bool decode_dictionary(const std::vector<std::uint8_t>& in, Dictionary* out) {
  if (out == nullptr || in.size() < 8) return false;
  out->count = detail::peek_u16(in, 0);
  out->revision = detail::peek_u16(in, 2);
  out->crc32c = detail::peek_u32(in, 4);
  if (in.size() != 8 + static_cast<std::size_t>(out->count) * 32) return false;
  out->descriptors.clear();
  out->descriptors.reserve(out->count);
  for (std::uint16_t i = 0; i < out->count; ++i) {
    Descriptor descriptor;
    if (!decode_descriptor(in, 8 + static_cast<std::size_t>(i) * 32, descriptor)) return false;
    out->descriptors.push_back(descriptor);
  }
  out->crc_valid = crc32c(in.data() + 8, in.size() - 8) == out->crc32c;
  return true;
}
}  // namespace objects
}  // namespace otl
