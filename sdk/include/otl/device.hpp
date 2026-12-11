#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace otl {
namespace device {

constexpr std::uint8_t kGrp = 0x0B;
constexpr std::size_t kNameMax = 32;

constexpr std::uint8_t kClassMotor = 1;
constexpr std::uint8_t kClassElectrical = 2;

constexpr std::uint16_t kTypeRotaryMotor = 0x0101;
constexpr std::uint16_t kTypeLinearMotor = 0x0102;
constexpr std::uint16_t kTypeElectricalControl = 0x0201;
constexpr std::uint16_t kTypeElectricalSensor = 0x0202;
constexpr std::uint16_t kTypeElectricalIo = 0x0203;

constexpr std::uint8_t kKindMotorAxis = 1;
constexpr std::uint8_t kKindControlBool = 2;
constexpr std::uint8_t kKindControlNumeric = 3;
constexpr std::uint8_t kKindSensorBool = 4;
constexpr std::uint8_t kKindSensorNumeric = 5;
constexpr std::uint8_t kKindEncoder = 6;

constexpr std::uint8_t kAccessRead = 0;
constexpr std::uint8_t kAccessWrite = 1;
constexpr std::uint8_t kAccessReadWrite = 2;
constexpr std::uint8_t kAccessCommand = 3;

constexpr std::uint8_t kDataTypeBool = 0;
constexpr std::uint8_t kDataTypeU8 = 1;
constexpr std::uint8_t kDataTypeI16 = 2;
constexpr std::uint8_t kDataTypeI32 = 3;
constexpr std::uint8_t kDataTypeF32 = 4;
constexpr std::uint8_t kDataTypeI64 = 5;

constexpr std::uint8_t kUnitNone = 0;
constexpr std::uint8_t kUnitDeg = 1;
constexpr std::uint8_t kUnitMm = 2;
constexpr std::uint8_t kUnitDegPerSec = 3;
constexpr std::uint8_t kUnitMmPerSec = 4;
constexpr std::uint8_t kUnitVolt = 5;
constexpr std::uint8_t kUnitAmpere = 6;
constexpr std::uint8_t kUnitPercent = 7;
constexpr std::uint8_t kUnitCelsius = 8;
constexpr std::uint8_t kUnitCount = 9;
constexpr std::uint8_t kUnitHz = 10;
constexpr std::uint8_t kUnitMmPerSec2 = 11;
constexpr std::uint8_t kUnitDegPerSec2 = 12;

constexpr std::uint8_t kPeriodicToggle = 0;
constexpr std::uint8_t kPeriodicSweep = 1;
constexpr std::uint8_t kPeriodicPulse = 2;

constexpr std::uint32_t make_uid(std::uint8_t node, std::uint16_t device_id,
                                 std::uint8_t channel) {
  return (static_cast<std::uint32_t>(node & 0xFF) << 24) |
         (static_cast<std::uint32_t>(device_id & 0xFFFF) << 8) |
         static_cast<std::uint32_t>(channel & 0xFF);
}

constexpr std::uint8_t uid_node(std::uint32_t uid) {
  return static_cast<std::uint8_t>((uid >> 24) & 0xFF);
}

constexpr std::uint16_t uid_device(std::uint32_t uid) {
  return static_cast<std::uint16_t>((uid >> 8) & 0xFFFF);
}

constexpr std::uint8_t uid_channel(std::uint32_t uid) {
  return static_cast<std::uint8_t>(uid & 0xFF);
}

inline std::uint32_t with_channel(std::uint32_t uid, std::uint8_t channel) {
  return (uid & 0xFFFFFF00u) | channel;
}

struct DeviceDescriptor {
  std::uint16_t device_id = 0;
  std::uint8_t device_class = 0;
  std::uint16_t device_type = 0;
  std::uint32_t capabilities = 0;
  std::uint16_t control_modes = 0;
  std::uint32_t min_period_ms = 0;
  std::uint32_t max_period_ms = 0;
  std::uint16_t max_period_count = 0;
  std::uint8_t periodic_profiles = 0;
  std::uint8_t channel_count = 0;
  std::string name;
};

struct ChannelDescriptor {
  std::uint8_t channel_id = 0;
  std::uint8_t kind = 0;
  std::uint8_t access = 0;
  std::uint8_t data_type = 0;
  std::uint8_t unit = 0;
  std::uint16_t flags = 0;
  float min = 0.0f;
  float max = 0.0f;
  float step = 0.0f;
  float default_value = 0.0f;
  std::string name;
};

struct MotorStatus {
  float position = 0.0f;
  float target = 0.0f;
  float velocity = 0.0f;
  std::uint8_t state = 0;
  std::uint8_t limit_flags = 0;
  std::int64_t encoder_count = 0;
  std::uint8_t encoder_valid = 0;
  std::uint64_t utc_ns = 0;
};

struct Encoder {
  std::int64_t count = 0;
  float angle_deg = 0.0f;
  float velocity_dps = 0.0f;
  std::uint64_t utc_ns = 0;
  std::uint8_t index_valid = 0;
};

struct DeviceStatus {
  std::uint8_t state = 0;
  std::uint8_t fault = 0;
  std::uint32_t error_code = 0;
  std::uint64_t utc_ns = 0;
};

struct PeriodicStatus {
  std::uint32_t job_id = 0;
  std::uint32_t period_ms = 0;
  std::uint32_t next_in_ms = 0;
  std::uint16_t count_total = 0;
  std::uint16_t count_done = 0;
  float current = 0.0f;
  std::uint8_t profile = 0;
  std::uint8_t state = 0;
};

struct PeriodicStart {
  std::uint8_t profile = 0;
  std::uint32_t period_ms = 0;
  std::uint16_t count = 0;
  std::uint16_t duty_permille = 0;
  float p1 = 0.0f;
  float p2 = 0.0f;
  float speed = 0.0f;
  float accel = 0.0f;
};

namespace detail {

inline void put_u16(std::vector<std::uint8_t>& out, std::uint16_t value) {
  out.push_back(static_cast<std::uint8_t>(value & 0xFF));
  out.push_back(static_cast<std::uint8_t>((value >> 8) & 0xFF));
}

inline void put_u32(std::vector<std::uint8_t>& out, std::uint32_t value) {
  for (int i = 0; i < 4; ++i) out.push_back(static_cast<std::uint8_t>((value >> (8 * i)) & 0xFF));
}

inline void put_u64(std::vector<std::uint8_t>& out, std::uint64_t value) {
  for (int i = 0; i < 8; ++i) out.push_back(static_cast<std::uint8_t>((value >> (8 * i)) & 0xFF));
}

inline void put_f32(std::vector<std::uint8_t>& out, float value) {
  std::uint32_t bits = 0;
  std::memcpy(&bits, &value, sizeof(bits));
  put_u32(out, bits);
}

inline bool get_u8(const std::vector<std::uint8_t>& in, std::size_t& offset, std::uint8_t& value) {
  if (offset + 1 > in.size()) return false;
  value = in[offset++];
  return true;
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
  for (int i = 0; i < 8; ++i) value |= static_cast<std::uint64_t>(in[offset + i]) << (8 * i);
  offset += 8;
  return true;
}

inline bool get_f32(const std::vector<std::uint8_t>& in, std::size_t& offset, float& value) {
  std::uint32_t bits = 0;
  if (!get_u32(in, offset, bits)) return false;
  std::memcpy(&value, &bits, sizeof(value));
  return true;
}

inline bool get_name(const std::vector<std::uint8_t>& in, std::size_t& offset,
                     std::uint8_t name_len, std::string& name) {
  if (name_len > kNameMax || offset + name_len > in.size()) return false;
  name.assign(in.begin() + static_cast<std::ptrdiff_t>(offset),
              in.begin() + static_cast<std::ptrdiff_t>(offset + name_len));
  offset += name_len;
  return true;
}

}  // namespace detail

inline std::vector<std::uint8_t> encode(const DeviceDescriptor& value) {
  std::vector<std::uint8_t> out;
  out.reserve(24 + value.name.size());
  detail::put_u16(out, value.device_id);
  out.push_back(value.device_class);
  detail::put_u16(out, value.device_type);
  detail::put_u32(out, value.capabilities);
  detail::put_u16(out, value.control_modes);
  detail::put_u32(out, value.min_period_ms);
  detail::put_u32(out, value.max_period_ms);
  detail::put_u16(out, value.max_period_count);
  out.push_back(value.periodic_profiles);
  out.push_back(value.channel_count);
  out.push_back(static_cast<std::uint8_t>(value.name.size()));
  out.insert(out.end(), value.name.begin(), value.name.end());
  return out;
}

inline bool decode(const std::vector<std::uint8_t>& in, DeviceDescriptor& value) {
  if (in.size() < 24) return false;
  std::size_t offset = 0;
  if (!detail::get_u16(in, offset, value.device_id)) return false;
  value.device_class = in[offset++];
  if (!detail::get_u16(in, offset, value.device_type)) return false;
  if (!detail::get_u32(in, offset, value.capabilities)) return false;
  if (!detail::get_u16(in, offset, value.control_modes)) return false;
  if (!detail::get_u32(in, offset, value.min_period_ms)) return false;
  if (!detail::get_u32(in, offset, value.max_period_ms)) return false;
  if (!detail::get_u16(in, offset, value.max_period_count)) return false;
  value.periodic_profiles = in[offset++];
  value.channel_count = in[offset++];
  const std::uint8_t name_len = in[offset++];
  return detail::get_name(in, offset, name_len, value.name);
}

inline std::vector<std::uint8_t> encode(const ChannelDescriptor& value) {
  std::vector<std::uint8_t> out;
  out.reserve(24 + value.name.size());
  out.push_back(value.channel_id);
  out.push_back(value.kind);
  out.push_back(value.access);
  out.push_back(value.data_type);
  out.push_back(value.unit);
  detail::put_u16(out, value.flags);
  detail::put_f32(out, value.min);
  detail::put_f32(out, value.max);
  detail::put_f32(out, value.step);
  detail::put_f32(out, value.default_value);
  out.push_back(static_cast<std::uint8_t>(value.name.size()));
  out.insert(out.end(), value.name.begin(), value.name.end());
  return out;
}

inline bool decode(const std::vector<std::uint8_t>& in, ChannelDescriptor& value) {
  if (in.size() < 21) return false;
  std::size_t offset = 0;
  value.channel_id = in[offset++];
  value.kind = in[offset++];
  value.access = in[offset++];
  value.data_type = in[offset++];
  value.unit = in[offset++];
  if (!detail::get_u16(in, offset, value.flags)) return false;
  if (!detail::get_f32(in, offset, value.min)) return false;
  if (!detail::get_f32(in, offset, value.max)) return false;
  if (!detail::get_f32(in, offset, value.step)) return false;
  if (!detail::get_f32(in, offset, value.default_value)) return false;
  const std::uint8_t name_len = in[offset++];
  return detail::get_name(in, offset, name_len, value.name);
}

inline std::vector<std::uint8_t> encode(const MotorStatus& value) {
  std::vector<std::uint8_t> out;
  out.reserve(36);
  detail::put_f32(out, value.position);
  detail::put_f32(out, value.target);
  detail::put_f32(out, value.velocity);
  out.push_back(value.state);
  out.push_back(value.limit_flags);
  out.push_back(0);
  out.push_back(0);
  detail::put_u64(out, static_cast<std::uint64_t>(value.encoder_count));
  out.push_back(value.encoder_valid);
  out.push_back(0);
  out.push_back(0);
  out.push_back(0);
  detail::put_u64(out, value.utc_ns);
  return out;
}

inline bool decode(const std::vector<std::uint8_t>& in, MotorStatus& value) {
  if (in.size() < 36) return false;
  std::size_t offset = 0;
  if (!detail::get_f32(in, offset, value.position)) return false;
  if (!detail::get_f32(in, offset, value.target)) return false;
  if (!detail::get_f32(in, offset, value.velocity)) return false;
  value.state = in[offset++];
  value.limit_flags = in[offset++];
  offset += 2;
  std::uint64_t count = 0;
  if (!detail::get_u64(in, offset, count)) return false;
  value.encoder_count = static_cast<std::int64_t>(count);
  value.encoder_valid = in[offset++];
  offset += 3;
  return detail::get_u64(in, offset, value.utc_ns);
}

inline std::vector<std::uint8_t> encode(const Encoder& value) {
  std::vector<std::uint8_t> out;
  out.reserve(32);
  detail::put_u64(out, static_cast<std::uint64_t>(value.count));
  detail::put_f32(out, value.angle_deg);
  detail::put_f32(out, value.velocity_dps);
  detail::put_u64(out, value.utc_ns);
  out.push_back(value.index_valid);
  out.insert(out.end(), 7, 0);
  return out;
}

inline bool decode(const std::vector<std::uint8_t>& in, Encoder& value) {
  if (in.size() < 32) return false;
  std::size_t offset = 0;
  std::uint64_t count = 0;
  if (!detail::get_u64(in, offset, count)) return false;
  value.count = static_cast<std::int64_t>(count);
  if (!detail::get_f32(in, offset, value.angle_deg)) return false;
  if (!detail::get_f32(in, offset, value.velocity_dps)) return false;
  if (!detail::get_u64(in, offset, value.utc_ns)) return false;
  value.index_valid = in[offset++];
  return true;
}

inline std::vector<std::uint8_t> encode(const DeviceStatus& value) {
  std::vector<std::uint8_t> out;
  out.reserve(16);
  out.push_back(value.state);
  out.push_back(value.fault);
  out.push_back(0);
  out.push_back(0);
  detail::put_u32(out, value.error_code);
  detail::put_u64(out, value.utc_ns);
  return out;
}

inline bool decode(const std::vector<std::uint8_t>& in, DeviceStatus& value) {
  if (in.size() < 16) return false;
  std::size_t offset = 0;
  value.state = in[offset++];
  value.fault = in[offset++];
  offset += 2;
  if (!detail::get_u32(in, offset, value.error_code)) return false;
  return detail::get_u64(in, offset, value.utc_ns);
}

inline std::vector<std::uint8_t> encode(const PeriodicStatus& value) {
  std::vector<std::uint8_t> out;
  out.reserve(24);
  detail::put_u32(out, value.job_id);
  detail::put_u32(out, value.period_ms);
  detail::put_u32(out, value.next_in_ms);
  detail::put_u16(out, value.count_total);
  detail::put_u16(out, value.count_done);
  detail::put_f32(out, value.current);
  out.push_back(value.profile);
  out.push_back(value.state);
  out.push_back(0);
  out.push_back(0);
  return out;
}

inline bool decode(const std::vector<std::uint8_t>& in, PeriodicStatus& value) {
  if (in.size() < 24) return false;
  std::size_t offset = 0;
  if (!detail::get_u32(in, offset, value.job_id)) return false;
  if (!detail::get_u32(in, offset, value.period_ms)) return false;
  if (!detail::get_u32(in, offset, value.next_in_ms)) return false;
  if (!detail::get_u16(in, offset, value.count_total)) return false;
  if (!detail::get_u16(in, offset, value.count_done)) return false;
  if (!detail::get_f32(in, offset, value.current)) return false;
  value.profile = in[offset++];
  value.state = in[offset++];
  return true;
}

inline std::vector<std::uint8_t> encode(const PeriodicStart& value) {
  std::vector<std::uint8_t> out;
  out.reserve(25);
  out.push_back(value.profile);
  detail::put_u32(out, value.period_ms);
  detail::put_u16(out, value.count);
  detail::put_u16(out, value.duty_permille);
  detail::put_f32(out, value.p1);
  detail::put_f32(out, value.p2);
  detail::put_f32(out, value.speed);
  detail::put_f32(out, value.accel);
  return out;
}

inline bool decode(const std::vector<std::uint8_t>& in, PeriodicStart& value) {
  if (in.size() < 25) return false;
  std::size_t offset = 0;
  value.profile = in[offset++];
  if (!detail::get_u32(in, offset, value.period_ms)) return false;
  if (!detail::get_u16(in, offset, value.count)) return false;
  if (!detail::get_u16(in, offset, value.duty_permille)) return false;
  if (!detail::get_f32(in, offset, value.p1)) return false;
  if (!detail::get_f32(in, offset, value.p2)) return false;
  if (!detail::get_f32(in, offset, value.speed)) return false;
  return detail::get_f32(in, offset, value.accel);
}

}  // namespace device
}  // namespace otl
