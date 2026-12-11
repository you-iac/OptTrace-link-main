#include "otl/client.hpp"

#include <cstring>
#include <stdexcept>

namespace otl {
namespace {

Response require_ok(Response response, const char* what) {
  if (response.result != kResultOk) {
    throw std::runtime_error(std::string(what) + " rejected: result=" +
                             std::to_string(response.result));
  }
  return response;
}

std::vector<std::uint8_t> u16_bytes(std::uint16_t value) {
  return {static_cast<std::uint8_t>(value & 0xFF),
          static_cast<std::uint8_t>((value >> 8) & 0xFF)};
}

std::vector<std::uint8_t> u32_bytes(std::uint32_t value) {
  return {static_cast<std::uint8_t>(value & 0xFF),
          static_cast<std::uint8_t>((value >> 8) & 0xFF),
          static_cast<std::uint8_t>((value >> 16) & 0xFF),
          static_cast<std::uint8_t>((value >> 24) & 0xFF)};
}

void append_f32(std::vector<std::uint8_t>& out, float value) {
  std::uint32_t bits = 0;
  std::memcpy(&bits, &value, sizeof(bits));
  const auto bytes = u32_bytes(bits);
  out.insert(out.end(), bytes.begin(), bytes.end());
}

std::uint32_t read_u32(const std::vector<std::uint8_t>& data, std::size_t offset) {
  return static_cast<std::uint32_t>(data[offset]) |
         (static_cast<std::uint32_t>(data[offset + 1]) << 8) |
         (static_cast<std::uint32_t>(data[offset + 2]) << 16) |
         (static_cast<std::uint32_t>(data[offset + 3]) << 24);
}

template <typename T>
T decode_or_throw(const Response& response, const char* what) {
  T value;
  if (!device::decode(response.data, value)) {
    throw std::runtime_error(std::string(what) + " malformed");
  }
  return value;
}

}  // namespace

std::uint16_t Client::get_device_count(int timeout_ms) {
  const Response response = require_ok(read(device::kGrp, 0x01, 0, timeout_ms), "device_count");
  if (response.data.size() < 2) throw std::runtime_error("device_count malformed");
  return static_cast<std::uint16_t>(response.data[0] | (response.data[1] << 8));
}

std::vector<std::uint16_t> Client::list_device_ids(int timeout_ms) {
  const Response response = require_ok(read(device::kGrp, 0x02, 0, timeout_ms), "device_ids");
  if (response.data.size() % 2 != 0) throw std::runtime_error("device_ids malformed");
  std::vector<std::uint16_t> out;
  out.reserve(response.data.size() / 2);
  for (std::size_t i = 0; i + 1 < response.data.size(); i += 2) {
    out.push_back(static_cast<std::uint16_t>(response.data[i] | (response.data[i + 1] << 8)));
  }
  return out;
}

device::DeviceDescriptor Client::get_device_descriptor(std::uint16_t device_id,
                                                       int timeout_ms) {
  const Response response = request(kSvcRead, device::kGrp, 0x03, 0, u16_bytes(device_id), 3,
                                    timeout_ms);
  return decode_or_throw<device::DeviceDescriptor>(require_ok(response, "device_descriptor"),
                                                   "device_descriptor");
}

std::vector<std::uint8_t> Client::list_channel_ids(std::uint16_t device_id, int timeout_ms) {
  const Response response = request(kSvcRead, device::kGrp, 0x04, 0, u16_bytes(device_id), 3,
                                    timeout_ms);
  require_ok(response, "channel_ids");
  return response.data;
}

device::ChannelDescriptor Client::get_channel_descriptor(std::uint32_t uid, int timeout_ms) {
  const Response response = request(kSvcRead, device::kGrp, 0x05, 0, u32_bytes(uid), 3,
                                    timeout_ms);
  return decode_or_throw<device::ChannelDescriptor>(require_ok(response, "channel_descriptor"),
                                                    "channel_descriptor");
}

Response Client::control_bool(std::uint32_t uid, bool value, int timeout_ms) {
  std::vector<std::uint8_t> args = u32_bytes(uid);
  args.push_back(value ? 1 : 0);
  return write(device::kGrp, 0x10, 0, args, timeout_ms);
}

Response Client::control_numeric(std::uint32_t uid, float value, int timeout_ms) {
  std::vector<std::uint8_t> args = u32_bytes(uid);
  append_f32(args, value);
  return write(device::kGrp, 0x11, 0, args, timeout_ms);
}

Response Client::move_angle(std::uint32_t uid, float angle_deg, float speed_dps,
                            float accel_dps2, std::uint8_t mode, int timeout_ms) {
  std::vector<std::uint8_t> args = u32_bytes(uid);
  append_f32(args, angle_deg);
  append_f32(args, speed_dps);
  append_f32(args, accel_dps2);
  args.push_back(mode);
  return action(device::kGrp, 0x12, 0, args, timeout_ms);
}

Response Client::move_travel(std::uint32_t uid, float travel_mm, float speed_mm_s,
                             float accel_mm_s2, std::uint8_t mode, int timeout_ms) {
  std::vector<std::uint8_t> args = u32_bytes(uid);
  append_f32(args, travel_mm);
  append_f32(args, speed_mm_s);
  append_f32(args, accel_mm_s2);
  args.push_back(mode);
  return action(device::kGrp, 0x13, 0, args, timeout_ms);
}

Response Client::home_motor(std::uint32_t uid, std::uint8_t direction, int timeout_ms) {
  std::vector<std::uint8_t> args = u32_bytes(uid);
  args.push_back(direction);
  return action(device::kGrp, 0x14, 0, args, timeout_ms);
}

Response Client::stop_motor(std::uint32_t uid, std::uint8_t mode, int timeout_ms) {
  std::vector<std::uint8_t> args = u32_bytes(uid);
  args.push_back(mode);
  return action(device::kGrp, 0x15, 0, args, timeout_ms);
}

device::MotorStatus Client::get_motor_status(std::uint32_t uid, int timeout_ms) {
  const Response response = request(kSvcRead, device::kGrp, 0x16, 0, u32_bytes(uid), 3,
                                    timeout_ms);
  return decode_or_throw<device::MotorStatus>(require_ok(response, "motor_status"),
                                              "motor_status");
}

bool Client::read_sensor_bool(std::uint32_t uid, int timeout_ms) {
  const Response response = request(kSvcRead, device::kGrp, 0x20, 0, u32_bytes(uid), 3,
                                    timeout_ms);
  require_ok(response, "sensor_bool");
  if (response.data.empty()) throw std::runtime_error("sensor_bool malformed");
  return response.data[0] != 0;
}

float Client::read_sensor_numeric(std::uint32_t uid, int timeout_ms) {
  const Response response = request(kSvcRead, device::kGrp, 0x21, 0, u32_bytes(uid), 3,
                                    timeout_ms);
  require_ok(response, "sensor_numeric");
  if (response.data.size() < 4) throw std::runtime_error("sensor_numeric malformed");
  const std::uint32_t bits = read_u32(response.data, 0);
  float value = 0.0f;
  std::memcpy(&value, &bits, sizeof(value));
  return value;
}

device::Encoder Client::read_encoder(std::uint32_t uid, int timeout_ms) {
  const Response response = request(kSvcRead, device::kGrp, 0x22, 0, u32_bytes(uid), 3,
                                    timeout_ms);
  return decode_or_throw<device::Encoder>(require_ok(response, "encoder"), "encoder");
}

device::DeviceStatus Client::get_device_status(std::uint32_t uid, int timeout_ms) {
  const Response response = request(kSvcRead, device::kGrp, 0x23, 0, u32_bytes(uid), 3,
                                    timeout_ms);
  return decode_or_throw<device::DeviceStatus>(require_ok(response, "device_status"),
                                               "device_status");
}

Response Client::start_periodic(std::uint32_t uid, const device::PeriodicStart& value,
                                int timeout_ms) {
  std::vector<std::uint8_t> args = u32_bytes(uid);
  const auto body = device::encode(value);
  args.insert(args.end(), body.begin(), body.end());
  return action(device::kGrp, 0x30, 0, args, timeout_ms);
}

Response Client::stop_periodic(std::uint32_t uid, std::uint8_t mode, int timeout_ms) {
  std::vector<std::uint8_t> args = u32_bytes(uid);
  args.push_back(mode);
  return action(device::kGrp, 0x31, 0, args, timeout_ms);
}

device::PeriodicStatus Client::get_periodic_status(std::uint32_t uid, int timeout_ms) {
  const Response response = request(kSvcRead, device::kGrp, 0x32, 0, u32_bytes(uid), 3,
                                    timeout_ms);
  return decode_or_throw<device::PeriodicStatus>(require_ok(response, "periodic_status"),
                                                 "periodic_status");
}

}  // namespace otl
