#include "otl/mock_device.hpp"

#include "otl/bp.hpp"
#include "otl/crc.hpp"
#include "otl/discovery.hpp"
#include "otl/rtsp.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <limits>
#include <cstring>

namespace otl {
namespace {

std::uint16_t read_u16(const std::vector<std::uint8_t>& data, std::size_t offset) {
  return static_cast<std::uint16_t>(data[offset]) |
         (static_cast<std::uint16_t>(data[offset + 1]) << 8);
}

void append_u16(std::vector<std::uint8_t>& out, std::uint16_t value) {
  out.push_back(static_cast<std::uint8_t>(value & 0xFF));
  out.push_back(static_cast<std::uint8_t>((value >> 8) & 0xFF));
}

void append_u32(std::vector<std::uint8_t>& out, std::uint32_t value);

void append_f32(std::vector<std::uint8_t>& out, float value) {
  std::uint32_t bits = 0;
  std::memcpy(&bits, &value, sizeof(bits));
  append_u32(out, bits);
}

std::uint32_t read_u32(const std::vector<std::uint8_t>& data, std::size_t offset) {
  return static_cast<std::uint32_t>(data[offset]) |
         (static_cast<std::uint32_t>(data[offset + 1]) << 8) |
         (static_cast<std::uint32_t>(data[offset + 2]) << 16) |
         (static_cast<std::uint32_t>(data[offset + 3]) << 24);
}

void append_u32(std::vector<std::uint8_t>& out, std::uint32_t value) {
  out.push_back(static_cast<std::uint8_t>(value & 0xFF));
  out.push_back(static_cast<std::uint8_t>((value >> 8) & 0xFF));
  out.push_back(static_cast<std::uint8_t>((value >> 16) & 0xFF));
  out.push_back(static_cast<std::uint8_t>((value >> 24) & 0xFF));
}

void append_fixed(std::vector<std::uint8_t>& out, const std::string& value, std::size_t width) {
  const std::size_t copied = std::min(value.size(), width);
  out.insert(out.end(), value.begin(), value.begin() + static_cast<std::ptrdiff_t>(copied));
  out.resize(out.size() + (width - copied), 0);
}


void append_u64(std::vector<std::uint8_t>& out, std::uint64_t value) {
  for (int i = 0; i < 8; ++i) {
    out.push_back(static_cast<std::uint8_t>((value >> (8 * i)) & 0xFF));
  }
}

constexpr std::uint64_t kNaNBits = 0x7FF8000000000000ull;

void append_descriptor(std::vector<std::uint8_t>& out, std::uint16_t addr, std::uint8_t sub,
                       std::uint8_t type, std::uint8_t access, std::uint8_t apply,
                       std::uint8_t unit, std::uint8_t flags,
                       double min_value = std::numeric_limits<double>::quiet_NaN(),
                       double max_value = std::numeric_limits<double>::quiet_NaN(),
                       double default_value = std::numeric_limits<double>::quiet_NaN()) {
  append_u16(out, addr);
  out.push_back(sub);
  out.push_back(type);
  out.push_back(access);
  out.push_back(apply);
  out.push_back(unit);
  out.push_back(flags);
  auto append_f64 = [&](double value) {
    std::uint64_t bits = kNaNBits;
    if (!std::isnan(value)) {
      static_assert(sizeof(double) == sizeof(std::uint64_t), "double must be 64-bit");
      std::memcpy(&bits, &value, sizeof(bits));
    }
    append_u64(out, bits);
  };
  append_f64(min_value);
  append_f64(max_value);
  append_f64(default_value);
}

std::vector<std::uint8_t> build_dictionary() {
  std::vector<std::uint8_t> descriptors;
  // type: u8=1,u16=2,u32=4,u64=5,struct=13,bytes=12,array=14,action=15
  // access: R=1,W=2,P=4,optional=8,action=16
  append_descriptor(descriptors, 0x0003, 0, 0x01, 0x01, 3, 0, 0, 0, 7, 2);
  append_descriptor(descriptors, 0x0010, 0, 0x02, 0x01, 3, 0, 0);
  append_descriptor(descriptors, 0x0011, 0, 0x02, 0x01, 3, 0, 0);
  append_descriptor(descriptors, 0x0012, 0, 0x04, 0x01, 3, 0, 0);
  append_descriptor(descriptors, 0x0014, 0, 0x04, 0x01, 3, 0, 0);
  append_descriptor(descriptors, 0x0015, 0, 0x02, 0x01, 3, 0, 0);
  append_descriptor(descriptors, 0x0016, 0, 0x02, 0x01, 3, 0, 0);
  append_descriptor(descriptors, 0x001A, 0, 0x01, 0x07, 3, 0, 0, 0, 3, 0);
  append_descriptor(descriptors, 0x001B, 0, 0x0B, 0x07, 3, 0, 0, 0, 128);
  append_descriptor(descriptors, 0x001C, 0, 0x04, 0x07, 3, 0, 0, 9600, 4000000, 115200);
  append_descriptor(descriptors, 0x001D, 0, 0x01, 0x07, 3, 0, 0, 0, 255, 3);
  append_descriptor(descriptors, 0x001E, 0, 0x01, 0x01, 3, 0, 0, 0, 3, 0);
  append_descriptor(descriptors, 0x001F, 0, 0x01, 0x01, 3, 0, 0, 0, 2, 0);
  append_descriptor(descriptors, 0x0022, 0, 0x0B, 0x01, 3, 0, 0, 0, 16);
  append_descriptor(descriptors, 0x0023, 0, 0x0B, 0x01, 3, 0, 0, 0, 16);
  append_descriptor(descriptors, 0x0024, 0, 0x0B, 0x01, 3, 0, 0, 0, 64);
  append_descriptor(descriptors, 0x0030, 0, 0x0D, 0x01, 3, 0, 0);
  append_descriptor(descriptors, 0x0031, 0, 0x0B, 0x01, 3, 0, 0, 0, 64);
  append_descriptor(descriptors, 0x0101, 0, 0x05, 0x01, 3, 0, 0);
  append_descriptor(descriptors, 0x0104, 0, 0x0C, 0x01, 3, 0, 0x01, 0, 65535);
  append_descriptor(descriptors, 0x0201, 0, 0x04, 0x03, 0, 3, 0, 0, 1000000, 5000);
  append_descriptor(descriptors, 0x0206, 0, 0x0C, 0x03, 0, 0, 0x01, 0, 4096);
  append_descriptor(descriptors, 0x0310, 0, 0x0D, 0x01, 3, 0, 0);
  append_descriptor(descriptors, 0x0403, 0, 0x0D, 0x01, 3, 0, 0);
  append_descriptor(descriptors, 0x0404, 0, 0x0E, 0x01, 3, 0, 0x08);
  append_descriptor(descriptors, 0x0410, 0, 0x0D, 0x01, 3, 0, 0);
  append_descriptor(descriptors, 0x0411, 0, 0x0D, 0x01, 3, 0, 0);
  append_descriptor(descriptors, 0x0412, 0, 0x0D, 0x01, 3, 0, 0);
  append_descriptor(descriptors, 0x0413, 0, 0x0D, 0x01, 3, 0, 0);
  append_descriptor(descriptors, 0x0414, 0, 0x0D, 0x01, 3, 0, 0);
  append_descriptor(descriptors, 0x0415, 0, 0x0D, 0x01, 3, 0, 0);
  append_descriptor(descriptors, 0x0301, 0, 0x0F, 0x12, 3, 0, 0);
  append_descriptor(descriptors, 0x0302, 0, 0x0F, 0x12, 3, 0, 0);
  append_descriptor(descriptors, 0x0303, 0, 0x0F, 0x12, 3, 0, 0);
  append_descriptor(descriptors, 0x0705, 0, 0x0F, 0x12, 3, 0, 0);
  append_descriptor(descriptors, 0x0706, 0, 0x0F, 0x12, 3, 0, 0);

  std::vector<std::uint8_t> result;
  const std::uint16_t count = static_cast<std::uint16_t>(descriptors.size() / 32);
  append_u16(result, count);
  append_u16(result, 1);  // revision
  append_u32(result, 0);  // CRC placeholder
  const std::uint32_t crc = crc32c(descriptors.data(), descriptors.size());
  result[4] = static_cast<std::uint8_t>(crc & 0xFF);
  result[5] = static_cast<std::uint8_t>((crc >> 8) & 0xFF);
  result[6] = static_cast<std::uint8_t>((crc >> 16) & 0xFF);
  result[7] = static_cast<std::uint8_t>((crc >> 24) & 0xFF);
  result.insert(result.end(), descriptors.begin(), descriptors.end());
  return result;
}

}  // namespace

MockDevice::MockDevice(std::shared_ptr<ILink> link, std::uint8_t node, std::uint8_t active_link)
    : endpoint_(std::move(link), node), node_(node), cp_link_active_(active_link) {
  if (active_link == 2) {
    cp_link_select_ = 0x03;  // serial + virtual
    serial_port_ = "virtual";
    serial_status_ = 1;      // open
  } else if (active_link == 1) {
    cp_link_select_ = 0x01;  // serial + hardware
    serial_port_ = "hardware";
    serial_status_ = 1;
  }
  TpSettings settings;
  settings.rx_block_size = 4;
  settings.rx_stmin_ms = 1;
  endpoint_.set_tp_settings(settings);
  band_mask_.resize(300);
  for (std::size_t i = 0; i < band_mask_.size(); ++i) {
    band_mask_[i] = static_cast<std::uint8_t>((i * 7 + 3) & 0xFF);
  }
  auto_exposure_.target_luma = 500;
  auto_exposure_.min_exposure_us = 100;
  auto_exposure_.max_exposure_us = 100000;
  auto_exposure_.max_gain_x100 = 2400;
  auto_exposure_state_.state = 0;
  auto_exposure_state_.target_luma = 500;
  capture_profile_.scan_mode = 0;
  capture_profile_.duration_s = 1800;
  capture_profile_.lens_focal_mm = 25;
  position_.fix_type = 4;
  position_.flags = 0x03;
  position_.satellites = 24;
  position_.latitude_deg = 39.9;
  position_.longitude_deg = 116.4;
  position_.altitude_m = 100.0f;
  position_.hdop = 0.8f;
  position_.utc_ns = 1794363258000000000ull;
  attitude_.roll_deg = 1.0f;
  attitude_.pitch_deg = 2.0f;
  attitude_.yaw_deg = 90.0f;
  attitude_.flags = 0x03;
  flight_status_.flight_status = 2;
  flight_status_.height_m = 120.0f;
  flight_status_.speed_mps = 5.0f;
  flight_status_.vertical_speed_mps = 0.0f;
  flight_status_.utc_ns = position_.utc_ns;
  time_sync_status_.source = 2;
  time_sync_status_.pps_state = 1;
  time_sync_status_.flags = 0x03;
  time_sync_status_.last_pps_age_ms = 12;
  time_sync_status_.uncertainty_ns = 500;
  time_sync_status_.utc_ns = position_.utc_ns;
  gimbal_state_.mode = 1;
  gimbal_state_.pitch_deg = 0.0f;
  gimbal_state_.roll_deg = 0.0f;
  gimbal_state_.yaw_deg = 0.0f;
  gimbal_state_.flags = 0x01;
  gimbal_limits_.pitch_min_deg = -90.0f;
  gimbal_limits_.pitch_max_deg = 90.0f;
  gimbal_limits_.roll_min_deg = -90.0f;
  gimbal_limits_.roll_max_deg = 90.0f;
  gimbal_limits_.yaw_min_deg = -180.0f;
  gimbal_limits_.yaw_max_deg = 180.0f;
  gimbal_limits_.flags = 0x01;
  gimbal_sweep_status_.period_ms = 2000;
  gimbal_sweep_status_.count_total = 0;
  gimbal_sweep_status_.current_angle_deg = 0.0f;
  gimbal_sweep_status_.state = 0;

  device::DeviceDescriptor rotary;
  rotary.device_id = 1;
  rotary.device_class = device::kClassMotor;
  rotary.device_type = device::kTypeRotaryMotor;
  rotary.capabilities = (1u << 0) | (1u << 1) | (1u << 2) | (1u << 3) |
                        (1u << 7) | (1u << 12) | (1u << 13) | (1u << 14);
  rotary.control_modes = (1u << 0) | (1u << 1) | (1u << 4) | (1u << 5) |
                         (1u << 6) | (1u << 7) | (1u << 8) | (1u << 12);
  rotary.min_period_ms = 100;
  rotary.max_period_ms = 60000;
  rotary.max_period_count = 1000;
  rotary.periodic_profiles = 0x07;
  rotary.channel_count = 3;
  rotary.name = "pan_motor";
  devices_.push_back(rotary);

  device::ChannelDescriptor axis;
  axis.channel_id = 1;
  axis.kind = device::kKindMotorAxis;
  axis.access = device::kAccessReadWrite;
  axis.data_type = device::kDataTypeF32;
  axis.unit = device::kUnitDeg;
  axis.flags = 0x01;
  axis.min = -180.0f;
  axis.max = 180.0f;
  axis.step = 0.01f;
  axis.name = "angle";
  channels_[1].push_back(axis);

  device::ChannelDescriptor encoder;
  encoder.channel_id = 2;
  encoder.kind = device::kKindEncoder;
  encoder.access = device::kAccessRead;
  encoder.data_type = device::kDataTypeI64;
  encoder.unit = device::kUnitCount;
  encoder.name = "encoder";
  channels_[1].push_back(encoder);

  device::ChannelDescriptor enable;
  enable.channel_id = 3;
  enable.kind = device::kKindControlBool;
  enable.access = device::kAccessReadWrite;
  enable.data_type = device::kDataTypeBool;
  enable.flags = 0x01;
  enable.name = "enable";
  channels_[1].push_back(enable);

  device::DeviceDescriptor electrical;
  electrical.device_id = 2;
  electrical.device_class = device::kClassElectrical;
  electrical.device_type = device::kTypeElectricalIo;
  electrical.capabilities = (1u << 12) | (1u << 13) | (1u << 14);
  electrical.control_modes = (1u << 10) | (1u << 11) | (1u << 12);
  electrical.min_period_ms = 50;
  electrical.max_period_ms = 60000;
  electrical.max_period_count = 1000;
  electrical.periodic_profiles = 0x05;
  electrical.channel_count = 4;
  electrical.name = "electrical_io";
  devices_.push_back(electrical);

  device::ChannelDescriptor relay;
  relay.channel_id = 1;
  relay.kind = device::kKindControlBool;
  relay.access = device::kAccessReadWrite;
  relay.data_type = device::kDataTypeBool;
  relay.name = "relay";
  channels_[2].push_back(relay);

  device::ChannelDescriptor analog;
  analog.channel_id = 2;
  analog.kind = device::kKindControlNumeric;
  analog.access = device::kAccessReadWrite;
  analog.data_type = device::kDataTypeF32;
  analog.unit = device::kUnitVolt;
  analog.min = 0.0f;
  analog.max = 24.0f;
  analog.step = 0.1f;
  analog.name = "analog_out";
  channels_[2].push_back(analog);

  device::ChannelDescriptor door;
  door.channel_id = 3;
  door.kind = device::kKindSensorBool;
  door.access = device::kAccessRead;
  door.data_type = device::kDataTypeBool;
  door.name = "door_closed";
  channels_[2].push_back(door);

  device::ChannelDescriptor supply;
  supply.channel_id = 4;
  supply.kind = device::kKindSensorNumeric;
  supply.access = device::kAccessRead;
  supply.data_type = device::kDataTypeF32;
  supply.unit = device::kUnitVolt;
  supply.min = 0.0f;
  supply.max = 30.0f;
  supply.name = "supply_voltage";
  channels_[2].push_back(supply);

  device::DeviceDescriptor linear;
  linear.device_id = 3;
  linear.device_class = device::kClassMotor;
  linear.device_type = device::kTypeLinearMotor;
  linear.capabilities = (1u << 0) | (1u << 1) | (1u << 2) | (1u << 3) |
                        (1u << 7) | (1u << 10) | (1u << 12) | (1u << 13);
  linear.control_modes = (1u << 2) | (1u << 3) | (1u << 4) | (1u << 5) |
                         (1u << 6) | (1u << 7) | (1u << 12);
  linear.min_period_ms = 100;
  linear.max_period_ms = 60000;
  linear.max_period_count = 1000;
  linear.periodic_profiles = 0x07;
  linear.channel_count = 2;
  linear.name = "linear_axis";
  devices_.push_back(linear);

  device::ChannelDescriptor travel;
  travel.channel_id = 1;
  travel.kind = device::kKindMotorAxis;
  travel.access = device::kAccessReadWrite;
  travel.data_type = device::kDataTypeF32;
  travel.unit = device::kUnitMm;
  travel.min = 0.0f;
  travel.max = 200.0f;
  travel.step = 0.01f;
  travel.name = "travel";
  channels_[3].push_back(travel);

  device::ChannelDescriptor linear_encoder;
  linear_encoder.channel_id = 2;
  linear_encoder.kind = device::kKindEncoder;
  linear_encoder.access = device::kAccessRead;
  linear_encoder.data_type = device::kDataTypeI64;
  linear_encoder.unit = device::kUnitCount;
  linear_encoder.name = "encoder";
  channels_[3].push_back(linear_encoder);

  dictionary_ = build_dictionary();
  files_.push_back({"Log/gps_info.csv", {'1', ',', '2', '\n'}});
  files_.push_back({"raw.bin", {0x00, 0x01, 0x02, 0x03, 0x04, 0x05}});
}

MockDevice::~MockDevice() { stop(); }

void MockDevice::start() {
  if (thread_.joinable()) {
    return;
  }
  stop_ = false;
  thread_ = std::thread([this] { run(); });
}

void MockDevice::set_identity_strings(const std::string& vendor, const std::string& product,
                                       const std::string& serial) {
  if (vendor.size() > 16 || product.size() > 16 || serial.size() > 64) {
    throw std::invalid_argument("identity string exceeds fixed field width");
  }
  vendor_name_ = vendor;
  product_name_ = product;
  serial_string_ = serial;
}

void MockDevice::stop() {
  stop_ = true;
  if (thread_.joinable()) {
    thread_.join();
  }
}

void MockDevice::run() {
  while (!stop_) {
    std::string error;
    auto message = endpoint_.receive_message(50, &error);
    if (message) {
      handle(*message);
    }
    emit_telemetry();
  }
}

std::uint64_t MockDevice::dedup_key(const Message& request, std::uint16_t tid,
                                    std::uint8_t sub) const {
  return static_cast<std::uint64_t>(tid) |
         (static_cast<std::uint64_t>(id_svc(request.id)) << 16) |
         (static_cast<std::uint64_t>(id_grp(request.id)) << 24) |
         (static_cast<std::uint64_t>(id_obj(request.id)) << 32) |
         (static_cast<std::uint64_t>(sub) << 40);
}

void MockDevice::send_cached_response(const Message& request,
                                      const std::vector<std::uint8_t>& payload) {
  const std::uint32_t response_id = make_id(id_pri(request.id), 1, id_svc(request.id),
                                            id_grp(request.id), id_obj(request.id), node_);
  std::string error;
  endpoint_.send_message(response_id, payload, 2000, &error);
}

void MockDevice::reply(const Message& request, std::uint8_t svc, std::uint16_t tid,
                       std::uint8_t sub, std::uint8_t result,
                       const std::vector<std::uint8_t>& data, std::uint8_t pri) {
  (void)svc;
  (void)pri;
  std::vector<std::uint8_t> payload;
  payload.reserve(4 + data.size());
  append_u16(payload, tid);
  payload.push_back(sub);
  payload.push_back(result);
  payload.insert(payload.end(), data.begin(), data.end());

  const std::uint64_t key = dedup_key(request, tid, sub);
  if (dedup_.find(key) == dedup_.end()) {
    dedup_[key] = payload;
    dedup_order_.push_back(key);
    while (dedup_order_.size() > 8) {
      dedup_.erase(dedup_order_.front());
      dedup_order_.pop_front();
    }
  }
  send_cached_response(request, payload);
}

void MockDevice::emit_telemetry() {
  if (!helloed_ || !page1_enabled_) return;
  const auto now = std::chrono::steady_clock::now();
  if (last_telemetry_.time_since_epoch().count() != 0 &&
      now - last_telemetry_ < std::chrono::milliseconds(page1_period_ms_)) {
    return;
  }
  last_telemetry_ = now;

  std::vector<std::uint8_t> payload;
  append_u16(payload, telemetry_seq_++);
  std::uint8_t flags = 0;
  if (device_state_ == 3) flags |= 0x01;
  if (device_state_ == 5) flags |= 0x02;
  payload.push_back(flags);
  payload.push_back(device_state_);
  payload.push_back(device_state_ == 3 ? 2 : 0);  // task_state RUNNING/IDLE
  append_u32(payload, task_id_);
  append_u64(payload, 64ull * 1024 * 1024 * 1024);
  append_u64(payload, 32ull * 1024 * 1024 * 1024);
  append_u16(payload, 420);  // 42.0 C
  append_u16(payload, 0);    // error_count
  append_u32(payload, 1234); // uptime_ms

  const std::uint32_t telemetry_id = make_id(5, 1, kSvcTelemetry, 4, 0x10, node_);
  std::string error;
  endpoint_.send_message(telemetry_id, payload, 1000, &error);
}

void MockDevice::handle(const Message& message) {
  if (id_dir(message.id) != 0) {
    return;
  }
  const std::uint8_t target = id_node(message.id);
  if (target != 0 && target != node_) {
    return;
  }
  if (message.payload.size() < 3) {
    return;
  }
  const std::uint16_t tid = read_u16(message.payload, 0);
  const std::uint8_t sub = message.payload[2];
  const std::vector<std::uint8_t> args(message.payload.begin() + 3, message.payload.end());
  const std::uint8_t svc = id_svc(message.id);
  const std::uint8_t grp = id_grp(message.id);
  const std::uint8_t obj = id_obj(message.id);
  const std::uint8_t pri = id_pri(message.id);

  if (silent_once_) {
    silent_once_ = false;
    return;
  }

  const std::uint64_t key = dedup_key(message, tid, sub);
  const auto cached = dedup_.find(key);
  if (cached != dedup_.end()) {
    send_cached_response(message, cached->second);
    return;
  }

  if (svc == kSvcMgmt) {
    if (obj == 0x01) {
      std::vector<std::uint8_t> data;
      data.push_back(node_);
      append_u16(data, 0x0001);       // vendor_id
      append_u16(data, 0x0100);       // product_id
      append_u32(data, 0x0000A1B2);   // serial
      append_u32(data, 0x00000102);   // fw 2.1.0
      append_u16(data, 0x0100);       // protocol 1.0
      append_u16(data, 0x0001);       // dictionary revision
      append_fixed(data, vendor_name_, 16);
      append_fixed(data, product_name_, 16);
      append_fixed(data, serial_string_, 64);
      reply(message, svc, tid, sub, kResultOk, data, pri);
      return;
    }
    if (obj == 0x05) {
      const std::uint32_t epoch = args.size() >= 4 ? static_cast<std::uint32_t>(args[0]) |
                                                        (static_cast<std::uint32_t>(args[1]) << 8) |
                                                        (static_cast<std::uint32_t>(args[2]) << 16) |
                                                        (static_cast<std::uint32_t>(args[3]) << 24)
                                                  : 0;
      helloed_ = true;
      client_epoch_ = epoch;
      page1_enabled_ = true;
      page1_period_ms_ = 1000;
      last_telemetry_ = std::chrono::steady_clock::now();
      dedup_.clear();
      dedup_order_.clear();
      std::vector<std::uint8_t> data;
      data.push_back(node_);
      append_u32(data, epoch);
      reply(message, svc, tid, sub, kResultOk, data, pri);
      return;
    }
    if (obj == 0x02 && args.size() >= 12) {
      std::uint64_t utc = 0;
      for (int i = 0; i < 8; ++i) utc |= static_cast<std::uint64_t>(args[i]) << (8 * i);
      time_utc_ns_ = utc;
      std::vector<std::uint8_t> data;
      append_u64(data, time_utc_ns_);
      reply(message, svc, tid, sub, kResultOk, data, pri);
      return;
    }
    if (obj == 0x04 && args.size() >= 5) {
      const std::uint8_t page = args[0];
      const std::uint16_t period = static_cast<std::uint16_t>(args[1]) |
                                   (static_cast<std::uint16_t>(args[2]) << 8);
      if (page == 0) {
        page1_enabled_ = false;
      } else if (page == 1) {
        page1_enabled_ = period != 0;
        if (period != 0) page1_period_ms_ = period;
      }
      std::vector<std::uint8_t> data;
      append_u16(data, page1_period_ms_);
      reply(message, svc, tid, sub, kResultOk, data, pri);
      return;
    }
    reply(message, svc, tid, sub, kResultUnsupported, {}, pri);
    return;
  }

  if (svc == kSvcRead) {
    const std::uint16_t address = static_cast<std::uint16_t>((grp << 8) | obj);
    std::vector<std::uint8_t> data;
    switch (address) {
      case 0x0003:
        data.push_back(device_state_);
        break;
      case 0x001A:
        data.push_back(cp_link_select_);
        break;
      case 0x001B:
        data.assign(serial_port_.begin(), serial_port_.end());
        break;
      case 0x001C:
        append_u32(data, serial_baud_);
        break;
      case 0x001D:
        data.push_back(serial_format_);
        break;
      case 0x001E:
        data.push_back(serial_status_);
        break;
      case 0x001F:
        data.push_back(cp_link_active_);
        break;
      case 0x0010:
        append_u16(data, 0x0001);
        break;
      case 0x0022:
        data.assign(vendor_name_.begin(), vendor_name_.end());
        break;
      case 0x0023:
        data.assign(product_name_.begin(), product_name_.end());
        break;
      case 0x0024:
        data.assign(serial_string_.begin(), serial_string_.end());
        break;
      case 0x0030:
        data.push_back(license_state_);
        data.push_back(license_flags_);
        append_u16(data, license_detail_);
        append_u32(data, license_expiry_utc_);
        break;
      case 0x0031:
        data.assign(license_info_.begin(), license_info_.end());
        break;
      case 0x0011:
        append_u16(data, 0x0100);
        break;
      case 0x0012:
        append_u32(data, 0x0000A1B2);
        break;
      case 0x0104:
        data = dictionary_;
        break;
      case 0x0201:
        data = exposure_;
        break;
      case 0x0206:
        data = band_mask_;
        break;
      case 0x0310:
        append_u32(data, task_id_);
        append_u32(data, session_id_);
        data.push_back(device_state_ == 3 ? 2 : 0);
        append_u64(data, 0);
        append_u32(data, 0x9E3779B9);
        break;
      case 0x0020:
        data.assign(alias_.begin(), alias_.end());
        break;
      case 0x0021:
        data.assign(mount_path_.begin(), mount_path_.end());
        break;
      case 0x0202:
        append_u32(data, line_period_us_);
        break;
      case 0x020F:
        append_u32(data, frame_rate_x100_);
        break;
      case 0x0210:
        data = objects::encode(auto_exposure_);
        break;
      case 0x0211:
        data = objects::encode(auto_exposure_state_);
        break;
      case 0x0213:
        data.push_back(timing_mode_);
        break;
      case 0x0312:
        data = objects::encode(capture_profile_);
        break;
      case 0x0607:
        data = objects::encode(position_);
        break;
      case 0x0608:
        data = objects::encode(attitude_);
        break;
      case 0x0609:
        data = objects::encode(flight_status_);
        break;
      case 0x060A:
        data = objects::encode(time_sync_status_);
        break;
      case 0x020C:
        append_u32(data, static_cast<std::uint32_t>(rgb_focus_));
        break;
      case 0x020D:
        append_u16(data, static_cast<std::uint16_t>(rgb_ev_x10_));
        break;
      case 0x020E: {
        std::uint32_t bits = 0;
        std::memcpy(&bits, &lens_focal_mm_, sizeof(bits));
        append_u32(data, bits);
        break;
      }
      case 0x0508:
        data.push_back(storage_target_);
        break;
      case 0x0901:
        data = objects::encode(gimbal_state_);
        break;
      case 0x0902:
        data = objects::encode(gimbal_limits_);
        break;
      case 0x0914:
        data = objects::encode(gimbal_sweep_status_);
        break;
      case 0x0811: {
        const std::uint32_t job = args.size() >= 4
                                      ? static_cast<std::uint32_t>(args[0]) |
                                            (static_cast<std::uint32_t>(args[1]) << 8) |
                                            (static_cast<std::uint32_t>(args[2]) << 16) |
                                            (static_cast<std::uint32_t>(args[3]) << 24)
                                      : 0;
        if (job != copy_job_id_) {
          reply(message, svc, tid, sub, kResultInvalid, {}, pri);
          return;
        }
        data = objects::encode(copy_progress_);
        break;
      }
      case 0x0A04:
        append_u32(data, 24000);
        break;
      case 0x0A05:
        append_u32(data, 1500);
        break;
      case 0x0A06:
        append_u16(data, static_cast<std::uint16_t>(420));
        break;
      case 0x0A07:
        append_u16(data, static_cast<std::uint16_t>(380));
        break;
      case 0x0A08:
        append_u16(data, 1800);
        break;
      case 0x0B01:
        append_u16(data, static_cast<std::uint16_t>(devices_.size()));
        break;
      case 0x0B02:
        for (const auto& d : devices_) append_u16(data, d.device_id);
        break;
      case 0x0B03: {
        if (args.size() < 2) {
          reply(message, svc, tid, sub, kResultInvalid, {}, pri);
          return;
        }
        const std::uint16_t id = static_cast<std::uint16_t>(args[0] | (args[1] << 8));
        bool found = false;
        for (const auto& d : devices_) {
          if (d.device_id == id) {
            data = device::encode(d);
            found = true;
            break;
          }
        }
        if (!found) {
          reply(message, svc, tid, sub, kResultInvalid, {}, pri);
          return;
        }
        break;
      }
      case 0x0B04: {
        if (args.size() < 2) {
          reply(message, svc, tid, sub, kResultInvalid, {}, pri);
          return;
        }
        const std::uint16_t id = static_cast<std::uint16_t>(args[0] | (args[1] << 8));
        const auto it = channels_.find(id);
        if (it == channels_.end()) {
          reply(message, svc, tid, sub, kResultInvalid, {}, pri);
          return;
        }
        for (const auto& ch : it->second) data.push_back(ch.channel_id);
        break;
      }
      case 0x0B05: {
        if (args.size() < 4) {
          reply(message, svc, tid, sub, kResultInvalid, {}, pri);
          return;
        }
        const std::uint32_t uid = read_u32(args, 0);
        const std::uint16_t id = device::uid_device(uid);
        const std::uint8_t channel = device::uid_channel(uid);
        bool found = false;
        const auto it = channels_.find(id);
        if (it != channels_.end()) {
          for (const auto& ch : it->second) {
            if (ch.channel_id == channel) {
              data = device::encode(ch);
              found = true;
              break;
            }
          }
        }
        if (!found) {
          reply(message, svc, tid, sub, kResultInvalid, {}, pri);
          return;
        }
        break;
      }
      case 0x0B16: {
        if (args.size() < 4) {
          reply(message, svc, tid, sub, kResultInvalid, {}, pri);
          return;
        }
        const std::uint32_t uid = read_u32(args, 0);
        const std::uint16_t id = device::uid_device(uid);
        if (device::uid_channel(uid) != 1 || (id != 1 && id != 3)) {
          reply(message, svc, tid, sub, kResultUnsupported, {}, pri);
          return;
        }
        device::MotorStatus motor;
        motor.position = motor_position_;
        motor.target = motor_target_;
        motor.velocity = 0.0f;
        motor.state = (motor_position_ == motor_target_) ? 0 : 1;
        motor.encoder_count = encoder_count_;
        motor.encoder_valid = 1;
        motor.utc_ns = 1794363258000000000ull;
        data = device::encode(motor);
        break;
      }
      case 0x0B20: {
        if (args.size() < 4) {
          reply(message, svc, tid, sub, kResultInvalid, {}, pri);
          return;
        }
        const std::uint32_t uid = read_u32(args, 0);
        if (device::uid_device(uid) == 2 && device::uid_channel(uid) == 3) {
          data.push_back(door_closed_ ? 1 : 0);
        } else {
          reply(message, svc, tid, sub, kResultUnsupported, {}, pri);
          return;
        }
        break;
      }
      case 0x0B21: {
        if (args.size() < 4) {
          reply(message, svc, tid, sub, kResultInvalid, {}, pri);
          return;
        }
        const std::uint32_t uid = read_u32(args, 0);
        if (device::uid_device(uid) == 2 && device::uid_channel(uid) == 4) {
          append_f32(data, supply_voltage_);
        } else {
          reply(message, svc, tid, sub, kResultUnsupported, {}, pri);
          return;
        }
        break;
      }
      case 0x0B22: {
        if (args.size() < 4) {
          reply(message, svc, tid, sub, kResultInvalid, {}, pri);
          return;
        }
        const std::uint32_t uid = read_u32(args, 0);
        const std::uint16_t id = device::uid_device(uid);
        if (device::uid_channel(uid) != 2 || (id != 1 && id != 3)) {
          reply(message, svc, tid, sub, kResultUnsupported, {}, pri);
          return;
        }
        device::Encoder encoder;
        encoder.count = encoder_count_;
        encoder.angle_deg = static_cast<float>(encoder_count_) * 0.01f;
        encoder.velocity_dps = 0.0f;
        encoder.utc_ns = 1794363258000000000ull;
        encoder.index_valid = 1;
        data = device::encode(encoder);
        break;
      }
      case 0x0B23: {
        if (args.size() < 4) {
          reply(message, svc, tid, sub, kResultInvalid, {}, pri);
          return;
        }
        device::DeviceStatus status;
        status.state = 0;
        status.fault = 0;
        status.error_code = 0;
        status.utc_ns = 1794363258000000000ull;
        data = device::encode(status);
        break;
      }
      case 0x0B32:
        if (args.size() < 4) {
          reply(message, svc, tid, sub, kResultInvalid, {}, pri);
          return;
        }
        data = device::encode(periodic_status_);
        break;
      case 0x0101:
        append_u64(data, 0x0000000000030707Full);
        break;
      case 0x0103:
        append_u32(data, 1024 * 1024);
        append_u32(data, 1024 * 1024);
        append_u16(data, 4096);
        data.push_back(4);
        data.push_back(6);
        append_u16(data, 2000);
        data.push_back(64);
        data.push_back(0);
        break;
      case 0x0501:
        append_u64(data, total_bytes_);
        break;
      case 0x0502:
        append_u64(data, free_bytes_);
        break;
      case 0x0504: {
        const std::uint32_t runtime =
            args.size() >= 4 ? static_cast<std::uint32_t>(args[0]) |
                                   (static_cast<std::uint32_t>(args[1]) << 8) |
                                   (static_cast<std::uint32_t>(args[2]) << 16) |
                                   (static_cast<std::uint32_t>(args[3]) << 24)
                             : 0;
        append_u64(data, static_cast<std::uint64_t>(runtime) * 1024ull * 1024ull);
        break;
      }
      case 0x0506:
        data.push_back(format_state_);
        data.push_back(format_percent_);
        append_u32(data, format_eta_s_);
        break;
      case 0x0601:
        append_u64(data, time_utc_ns_);
        append_u64(data, time_mono_ns_);
        data.push_back(0x03);
        append_u32(data, 500);
        break;
      case 0x0702:
        data.push_back(preview_source_);
        break;
      case 0x0707:
        data.assign(preview_uri_.begin(), preview_uri_.end());
        break;
      case 0x0403:
        data.assign(20, 0);
        break;
      case 0x0105: {
        if (args.size() < 3) {
          reply(message, svc, tid, sub, kResultInvalid, {}, pri);
          return;
        }
        const std::uint16_t addr = static_cast<std::uint16_t>(args[0]) |
                                   (static_cast<std::uint16_t>(args[1]) << 8);
        const std::uint8_t want_sub = args[2];
        bool found = false;
        for (std::size_t off = 8; off + 32 <= dictionary_.size(); off += 32) {
          if (read_u16(dictionary_, off) == addr && dictionary_[off + 2] == want_sub) {
            data.assign(dictionary_.begin() + static_cast<std::ptrdiff_t>(off),
                        dictionary_.begin() + static_cast<std::ptrdiff_t>(off + 32));
            found = true;
            break;
          }
        }
        if (!found) {
          reply(message, svc, tid, sub, kResultUnsupported, {}, pri);
          return;
        }
        break;
      }
      case 0x0701: {
        static const char* names[] = {"hyperspectral", "rgb", "waterfall"};
        for (std::uint8_t i = 0; i < 3; ++i) {
          data.push_back(i);
          data.push_back(preview_source_ == i ? 1 : 0);
          const std::size_t n = std::strlen(names[i]);
          data.push_back(static_cast<std::uint8_t>(n));
          data.insert(data.end(), names[i], names[i] + n);
        }
        break;
      }
      case 0x0703:
        append_u32(data, preview_stream_id_);
        data.push_back(preview_running_);
        data.push_back(preview_source_);
        append_u16(data, static_cast<std::uint16_t>(frame_rate_x100_ / 10));
        append_u16(data, 0);
        break;
      case 0x0704:
        data.push_back(0);  // profile_id
        data.push_back(0);  // codec H.264
        append_u16(data, 1280);
        append_u16(data, 720);
        append_u16(data, 300);
        append_u32(data, 2000);
        break;
      case 0x0801:
        append_u32(data, session_id_);
        data.push_back(device_state_ == 3 ? 2 : 4);
        append_u32(data, task_id_);
        append_u64(data, 0);
        break;
      case 0x0802: {
        if (args.size() < 4) {
          reply(message, svc, tid, sub, kResultInvalid, {}, pri);
          return;
        }
        const std::uint32_t sid = read_u32(args, 0);
        if (sid != session_id_) {
          reply(message, svc, tid, sub, kResultUnsupported, {}, pri);
          return;
        }
        append_u32(data, session_id_);
        data.push_back(device_state_ == 3 ? 2 : 4);
        append_u32(data, task_id_);
        append_u64(data, 0);
        break;
      }
      case 0x0803: {
        if (args.size() < 4) {
          reply(message, svc, tid, sub, kResultInvalid, {}, pri);
          return;
        }
        if (read_u32(args, 0) != session_id_) {
          reply(message, svc, tid, sub, kResultUnsupported, {}, pri);
          return;
        }
        for (std::size_t i = 0; i < files_.size(); ++i) {
          const std::string& name = files_[i].name;
          const std::uint8_t kind =
              (name.size() >= 4 && name.compare(name.size() - 4, 4, ".csv") == 0) ? 1 : 0;
          append_u16(data, static_cast<std::uint16_t>(i + 1));
          data.push_back(kind);
          data.push_back(0x03);
          append_u64(data, files_[i].data.size());
          append_u32(data, crc32c(files_[i].data.data(), files_[i].data.size()));
          std::string short_name = name.size() > 64 ? name.substr(0, 64) : name;
          data.push_back(static_cast<std::uint8_t>(short_name.size()));
          data.insert(data.end(), short_name.begin(), short_name.end());
        }
        break;
      }
      case 0x0804: {
        if (args.size() < 18) {
          reply(message, svc, tid, sub, kResultInvalid, {}, pri);
          return;
        }
        if (read_u32(args, 0) != session_id_) {
          reply(message, svc, tid, sub, kResultUnsupported, {}, pri);
          return;
        }
        const std::uint16_t fid = static_cast<std::uint16_t>(args[4]) |
                                  (static_cast<std::uint16_t>(args[5]) << 8);
        std::uint64_t offset = 0;
        for (int i = 0; i < 8; ++i) {
          offset |= static_cast<std::uint64_t>(args[6 + i]) << (8 * i);
        }
        const std::uint32_t length = read_u32(args, 14);
        if (fid == 0 || fid > files_.size()) {
          reply(message, svc, tid, sub, kResultUnsupported, {}, pri);
          return;
        }
        const std::vector<std::uint8_t>& file = files_[fid - 1].data;
        if (offset > file.size()) {
          reply(message, svc, tid, sub, kResultInvalid, {}, pri);
          return;
        }
        const std::size_t available = file.size() - static_cast<std::size_t>(offset);
        const std::size_t take = std::min<std::size_t>(length, available);
        data.assign(file.begin() + static_cast<std::ptrdiff_t>(offset),
                    file.begin() + static_cast<std::ptrdiff_t>(offset + take));
        break;
      }
      default:
        reply(message, svc, tid, sub, kResultUnsupported, {}, pri);
        return;
    }
    reply(message, svc, tid, sub, kResultOk, data, pri);
    return;
  }

  if (svc == kSvcWrite) {
    const std::uint16_t address = static_cast<std::uint16_t>((grp << 8) | obj);
    if (address == 0x0201 && args.size() == 4) {
      exposure_ = args;
      reply(message, svc, tid, sub, kResultOk, {}, pri);
      return;
    }
    if (address == 0x001A && args.size() == 1) {
      cp_link_select_ = args[0];
      serial_status_ = (args[0] & 0x01) ? (serial_port_.empty() ? 3 : 1) : 0;
      reply(message, svc, tid, sub, kResultOk, {}, pri);
      return;
    }
    if (address == 0x001B && args.size() <= 128) {
      serial_port_.assign(args.begin(), args.end());
      serial_status_ = (cp_link_select_ & 0x01) ? (serial_port_.empty() ? 3 : 1) : 0;
      reply(message, svc, tid, sub, kResultOk, {}, pri);
      return;
    }
    if (address == 0x001C && args.size() == 4) {
      serial_baud_ = static_cast<std::uint32_t>(args[0]) |
                     (static_cast<std::uint32_t>(args[1]) << 8) |
                     (static_cast<std::uint32_t>(args[2]) << 16) |
                     (static_cast<std::uint32_t>(args[3]) << 24);
      reply(message, svc, tid, sub, kResultOk, {}, pri);
      return;
    }
    if (address == 0x001D && args.size() == 1) {
      serial_format_ = args[0];
      reply(message, svc, tid, sub, kResultOk, {}, pri);
      return;
    }
    if (address == 0x0020 && args.size() <= 64) {
      alias_.assign(args.begin(), args.end());
      reply(message, svc, tid, sub, kResultOk, {}, pri);
      return;
    }
    if (address == 0x0202 && args.size() == 4) {
      line_period_us_ = static_cast<std::uint32_t>(args[0]) |
                        (static_cast<std::uint32_t>(args[1]) << 8) |
                        (static_cast<std::uint32_t>(args[2]) << 16) |
                        (static_cast<std::uint32_t>(args[3]) << 24);
      reply(message, svc, tid, sub, kResultOk, {}, pri);
      return;
    }
    if (address == 0x020F && args.size() == 4) {
      frame_rate_x100_ = static_cast<std::uint32_t>(args[0]) |
                         (static_cast<std::uint32_t>(args[1]) << 8) |
                         (static_cast<std::uint32_t>(args[2]) << 16) |
                         (static_cast<std::uint32_t>(args[3]) << 24);
      reply(message, svc, tid, sub, kResultOk, {}, pri);
      return;
    }
    if (address == 0x0210 && objects::decode(args, auto_exposure_)) {
      reply(message, svc, tid, sub, kResultOk, {}, pri);
      return;
    }
    if (address == 0x0213 && args.size() == 1) {
      timing_mode_ = args[0];
      reply(message, svc, tid, sub, kResultOk, {}, pri);
      return;
    }
    if (address == 0x0312 && objects::decode(args, capture_profile_)) {
      reply(message, svc, tid, sub, kResultOk, {}, pri);
      return;
    }
    if (address == 0x020C && args.size() == 4) {
      rgb_focus_ = static_cast<std::int32_t>(static_cast<std::uint32_t>(args[0]) |
                                             (static_cast<std::uint32_t>(args[1]) << 8) |
                                             (static_cast<std::uint32_t>(args[2]) << 16) |
                                             (static_cast<std::uint32_t>(args[3]) << 24));
      reply(message, svc, tid, sub, kResultOk, {}, pri);
      return;
    }
    if (address == 0x020D && args.size() == 2) {
      rgb_ev_x10_ = static_cast<std::int16_t>(args[0] | (args[1] << 8));
      reply(message, svc, tid, sub, kResultOk, {}, pri);
      return;
    }
    if (address == 0x020E && args.size() == 4) {
      const std::uint32_t bits = static_cast<std::uint32_t>(args[0]) |
                                 (static_cast<std::uint32_t>(args[1]) << 8) |
                                 (static_cast<std::uint32_t>(args[2]) << 16) |
                                 (static_cast<std::uint32_t>(args[3]) << 24);
      std::memcpy(&lens_focal_mm_, &bits, sizeof(bits));
      reply(message, svc, tid, sub, kResultOk, {}, pri);
      return;
    }
    if (address == 0x0508 && args.size() == 1) {
      storage_target_ = args[0];
      reply(message, svc, tid, sub, kResultOk, {}, pri);
      return;
    }
    if (address == 0x0B10 && args.size() >= 5) {
      const std::uint32_t uid = read_u32(args, 0);
      const bool value = args[4] != 0;
      if (device::uid_device(uid) == 2 && device::uid_channel(uid) == 1) {
        relay_ = value;
      } else if (device::uid_device(uid) == 1 && device::uid_channel(uid) == 3) {
        /* motor enable is accepted but not simulated */
      } else {
        reply(message, svc, tid, sub, kResultUnsupported, {}, pri);
        return;
      }
      reply(message, svc, tid, sub, kResultOk, {}, pri);
      return;
    }
    if (address == 0x0B11 && args.size() >= 8) {
      const std::uint32_t uid = read_u32(args, 0);
      float value = 0.0f;
      const std::uint32_t bits = read_u32(args, 4);
      std::memcpy(&value, &bits, sizeof(bits));
      if (device::uid_device(uid) == 2 && device::uid_channel(uid) == 2) {
        analog_setpoint_ = value;
      } else {
        reply(message, svc, tid, sub, kResultUnsupported, {}, pri);
        return;
      }
      reply(message, svc, tid, sub, kResultOk, {}, pri);
      return;
    }
    if (address == 0x0702 && args.size() == 1) {
      preview_source_ = args[0];
      reply(message, svc, tid, sub, kResultOk, {}, pri);
      return;
    }
    if (address == 0x0206 && args.size() <= 4096) {
      band_mask_ = args;
      reply(message, svc, tid, sub, kResultOk, {}, pri);
      return;
    }
    reply(message, svc, tid, sub, kResultUnsupported, {}, pri);
    return;
  }

  if (svc == kSvcAction) {
    const std::uint16_t address = static_cast<std::uint16_t>((grp << 8) | obj);
    if (address == 0x0910) {
      objects::GimbalControl control;
      if (!objects::decode(args, control)) {
        reply(message, svc, tid, sub, kResultInvalid, {}, pri);
        return;
      }
      if (control.axis_mask & 0x01) gimbal_state_.pitch_deg = control.pitch_deg;
      if (control.axis_mask & 0x02) gimbal_state_.roll_deg = control.roll_deg;
      if (control.axis_mask & 0x04) gimbal_state_.yaw_deg = control.yaw_deg;
      reply(message, svc, tid, sub, kResultAccepted, {}, pri);
      return;
    }
    if (address == 0x0911) {
      gimbal_state_.reset_state = 2;
      gimbal_state_.pitch_deg = 0.0f;
      gimbal_state_.roll_deg = 0.0f;
      gimbal_state_.yaw_deg = 0.0f;
      reply(message, svc, tid, sub, kResultOk, {}, pri);
      return;
    }
    if (address == 0x0912) {
      objects::GimbalSweepStart sweep;
      if (!objects::decode(args, sweep)) {
        reply(message, svc, tid, sub, kResultInvalid, {}, pri);
        return;
      }
      gimbal_sweep_status_.job_id = 1;
      gimbal_sweep_status_.period_ms = sweep.period_ms;
      gimbal_sweep_status_.count_total = sweep.count;
      gimbal_sweep_status_.state = 1;
      reply(message, svc, tid, sub, kResultAccepted, {}, pri);
      return;
    }
    if (address == 0x0913) {
      gimbal_sweep_status_.state = 2;
      reply(message, svc, tid, sub, kResultOk, {}, pri);
      return;
    }
    if (address == 0x0810) {
      copy_job_id_ = 1;
      copy_progress_.job_id = copy_job_id_;
      copy_progress_.state = 1;
      copy_progress_.percent = 0;
      copy_progress_.eta_s = 1;
      copy_progress_.bytes_done = 0;
      copy_progress_.bytes_total = 1024;
      std::vector<std::uint8_t> data;
      append_u32(data, copy_job_id_);
      reply(message, svc, tid, sub, kResultAccepted, data, pri);
      return;
    }
    if (address == 0x0A09) {
      reply(message, svc, tid, sub, kResultOk, {}, pri);
      return;
    }
    if (address == 0x0B12 && args.size() >= 17) {
      const std::uint32_t uid = read_u32(args, 0);
      if (device::uid_device(uid) != 1 || device::uid_channel(uid) != 1) {
        reply(message, svc, tid, sub, kResultUnsupported, {}, pri);
        return;
      }
      std::uint32_t bits = read_u32(args, 4);
      std::memcpy(&motor_target_, &bits, sizeof(bits));
      motor_position_ = motor_target_;
      encoder_count_ = static_cast<std::int64_t>(motor_target_ * 100.0f);
      reply(message, svc, tid, sub, kResultAccepted, {}, pri);
      return;
    }
    if (address == 0x0B13 && args.size() >= 17) {
      const std::uint32_t uid = read_u32(args, 0);
      if (device::uid_device(uid) != 3 || device::uid_channel(uid) != 1) {
        reply(message, svc, tid, sub, kResultUnsupported, {}, pri);
        return;
      }
      std::uint32_t bits = read_u32(args, 4);
      std::memcpy(&motor_target_, &bits, sizeof(bits));
      motor_position_ = motor_target_;
      encoder_count_ = static_cast<std::int64_t>(motor_target_ * 100.0f);
      reply(message, svc, tid, sub, kResultAccepted, {}, pri);
      return;
    }
    if (address == 0x0B14 && args.size() >= 5) {
      const std::uint32_t uid = read_u32(args, 0);
      const std::uint16_t id = device::uid_device(uid);
      if (device::uid_channel(uid) != 1 || (id != 1 && id != 3)) {
        reply(message, svc, tid, sub, kResultUnsupported, {}, pri);
        return;
      }
      motor_target_ = 0.0f;
      motor_position_ = 0.0f;
      encoder_count_ = 0;
      reply(message, svc, tid, sub, kResultAccepted, {}, pri);
      return;
    }
    if (address == 0x0B15 && args.size() >= 5) {
      motor_target_ = motor_position_;
      reply(message, svc, tid, sub, kResultAccepted, {}, pri);
      return;
    }
    if (address == 0x0B30 && args.size() >= 29) {
      const std::uint32_t uid = read_u32(args, 0);
      device::PeriodicStart periodic;
      const std::vector<std::uint8_t> body(args.begin() + 4, args.end());
      if (!device::decode(body, periodic)) {
        reply(message, svc, tid, sub, kResultInvalid, {}, pri);
        return;
      }
      if (device::uid_device(uid) != 1 && device::uid_device(uid) != 2 &&
          device::uid_device(uid) != 3) {
        reply(message, svc, tid, sub, kResultUnsupported, {}, pri);
        return;
      }
      periodic_job_++;
      periodic_status_.job_id = periodic_job_;
      periodic_status_.period_ms = periodic.period_ms;
      periodic_status_.next_in_ms = periodic.period_ms;
      periodic_status_.count_total = periodic.count;
      periodic_status_.count_done = 0;
      periodic_status_.current = periodic.p1;
      periodic_status_.profile = periodic.profile;
      periodic_status_.state = 1;
      reply(message, svc, tid, sub, kResultAccepted, {}, pri);
      return;
    }
    if (address == 0x0B31) {
      periodic_status_.state = 2;
      reply(message, svc, tid, sub, kResultOk, {}, pri);
      return;
    }
    if (address == 0x020B) {
      objects::FocusResult focus;
      focus.job_id = 1;
      focus.position = 120;
      focus.score = 0.92f;
      focus.result = 0;
      reply(message, svc, tid, sub, kResultOk, objects::encode(focus), pri);
      return;
    }
    if (address == 0x0212) {
      auto_exposure_state_.state = 2;
      auto_exposure_state_.flags = 0x01;
      auto_exposure_state_.applied_exposure_us = 7500;
      auto_exposure_state_.applied_gain_x100 = 100;
      auto_exposure_state_.current_luma = auto_exposure_.target_luma;
      auto_exposure_state_.target_luma = auto_exposure_.target_luma;
      reply(message, svc, tid, sub, kResultOk, {}, pri);
      return;
    }
    if (address == 0x0505) {
      format_state_ = 1;
      format_percent_ = 0;
      format_eta_s_ = 2;
      std::vector<std::uint8_t> data;
      append_u32(data, 1);
      reply(message, svc, tid, sub, kResultAccepted, data, pri);
      return;
    }
    if (address == 0x0305) {
      std::vector<std::uint8_t> data;
      append_u32(data, 1);
      reply(message, svc, tid, sub, kResultAccepted, data, pri);
      return;
    }
    if (address == 0x0705) {
      preview_running_ = 1;
      std::vector<std::uint8_t> data;
      append_u32(data, preview_stream_id_);
      ++preview_stream_id_;
      reply(message, svc, tid, sub, kResultAccepted, data, pri);
      return;
    }
    if (address == 0x0706) {
      preview_running_ = 0;
      reply(message, svc, tid, sub, kResultOk, {}, pri);
      return;
    }
    if (address == 0x0304) {
      std::vector<std::uint8_t> data;
      append_u32(data, 1);
      reply(message, svc, tid, sub, kResultAccepted, data, pri);
      return;
    }
    if (address == 0x0301) {
      if (args.size() < 2) {
        reply(message, svc, tid, sub, kResultInvalid, {}, pri);
        return;
      }
      task_id_ = 1;
      session_id_ = 0x0000A001;
      device_state_ = 3;
      frames_ = 1200;
      std::vector<std::uint8_t> data;
      append_u32(data, task_id_);
      append_u32(data, session_id_);
      append_u32(data, 0x9E3779B9);
      reply(message, svc, tid, sub, kResultAccepted, data, pri);
      return;
    }
    if (address == 0x0302) {
      if (device_state_ != 3) {
        reply(message, svc, tid, sub, kResultState, {}, pri);
        return;
      }
      device_state_ = 2;
      std::vector<std::uint8_t> data;
      append_u32(data, task_id_);
      reply(message, svc, tid, sub, kResultAccepted, data, pri);
      emit_completed_event();
      return;
    }
    if (address == 0x0303) {
      device_state_ = 2;
      std::vector<std::uint8_t> data;
      append_u32(data, task_id_);
      reply(message, svc, tid, sub, kResultAccepted, data, pri);
      return;
    }
    if (address == 0x0306) {
      reply(message, svc, tid, sub, kResultOk, {}, pri);
      return;
    }
    if (address == 0x0705) {
      preview_running_ = 1;
      std::vector<std::uint8_t> data;
      append_u32(data, preview_stream_id_);
      ++preview_stream_id_;
      reply(message, svc, tid, sub, kResultAccepted, data, pri);
      return;
    }
    if (address == 0x0706) {
      preview_running_ = 0;
      reply(message, svc, tid, sub, kResultOk, {}, pri);
      return;
    }
    reply(message, svc, tid, sub, kResultUnsupported, {}, pri);
    return;
  }

  reply(message, svc, tid, sub, kResultUnsupported, {}, pri);
}

void MockDevice::emit_completed_event() {
  if (!helloed_) return;
  std::vector<std::uint8_t> payload;
  append_u16(payload, event_seq_++);
  payload.push_back(0);          // class INFO
  append_u16(payload, 0x0010);   // task completed
  payload.push_back(3);          // src_grp task
  payload.push_back(1);          // src_obj acquire.start
  payload.push_back(1);          // job_kind task
  append_u32(payload, task_id_);        // job_id
  append_u32(payload, task_id_);        // task_id
  append_u32(payload, session_id_);     // session_id
  payload.push_back(0);                 // result success
  append_u32(payload, 0);               // detail
  append_u32(payload, frames_);
  append_u32(payload, 0);  // dropped
  append_u64(payload, static_cast<std::uint64_t>(frames_) * 1024 * 1024);
  append_u32(payload, 60000);

  const std::uint32_t event_id = make_id(4, 1, kSvcEvent, 4, 0, node_);
  std::string error;
  endpoint_.send_message(event_id, payload, 2000, &error);
}

TcpMockServer::TcpMockServer(std::shared_ptr<TcpListener> listener, std::uint8_t node)
    : listener_(std::move(listener)), node_(node) {}

TcpMockServer::~TcpMockServer() {
  stop_.store(true);
  if (thread_.joinable()) thread_.join();
  device_.reset();
  bp_.reset();
  discovery_.reset();
  rtsp_.reset();
  listener_.reset();
}

std::shared_ptr<TcpMockServer> TcpMockServer::bind(std::uint16_t port, std::uint8_t node,
                                                   std::string* err) {
  auto listener = TcpListener::bind(port, err);
  if (!listener) return nullptr;
  auto server = std::shared_ptr<TcpMockServer>(new TcpMockServer(std::move(listener), node));
  TcpMockServer* raw = server.get();
  server->thread_ = std::thread([raw] { raw->run(); });
  std::string bp_error;
  server->bp_ = BpServer::bind(0, node, &bp_error);
  if (server->bp_) {
    std::vector<std::uint8_t> data(4096);
    for (std::size_t i = 0; i < data.size(); ++i) {
      data[i] = static_cast<std::uint8_t>((i * 7 + 1) & 0xFF);
    }
    server->bp_->set_file(0x0000A001, 1, std::move(data));
  }
  std::string udp_error;
  server->discovery_ = UdpDiscoveryServer::bind(0, node, &udp_error);
  std::string rtsp_error;
  server->rtsp_ = RtspServer::bind(0, &rtsp_error);
  return server;
}

std::uint16_t TcpMockServer::local_port() const { return listener_->local_port(); }

std::uint16_t TcpMockServer::bp_port() const {
  return bp_ ? bp_->local_port() : 0;
}

std::uint16_t TcpMockServer::udp_port() const {
  return discovery_ ? discovery_->local_port() : 0;
}

std::uint16_t TcpMockServer::rtsp_port() const {
  return rtsp_ ? rtsp_->local_port() : 0;
}

void TcpMockServer::drop_client() {
  std::lock_guard<std::mutex> lock(mutex_);
  if (active_link_) active_link_->close();
  active_link_.reset();
}

void TcpMockServer::set_silent_once(bool silent) {
  std::lock_guard<std::mutex> lock(mutex_);
  silent_pending_ = silent;
  if (device_) device_->set_silent_once(silent);
}

void TcpMockServer::set_identity_strings(const std::string& vendor,
                                         const std::string& product,
                                         const std::string& serial) {
  std::lock_guard<std::mutex> lock(mutex_);
  if (vendor.size() > 16 || product.size() > 16 || serial.size() > 64) {
    throw std::invalid_argument("identity string exceeds fixed field width");
  }
  vendor_name_ = vendor;
  product_name_ = product;
  serial_string_ = serial;
  if (device_) device_->set_identity_strings(vendor, product, serial);
}

void TcpMockServer::run() {
  while (!stop_.load()) {
    std::string error;
    auto link = listener_->accept(100, &error);
    if (!link) continue;
    auto device = std::make_unique<MockDevice>(link, node_);
    {
      std::lock_guard<std::mutex> lock(mutex_);
      device->set_identity_strings(vendor_name_, product_name_, serial_string_);
    }
    device->start();
    if (silent_pending_) {
      device->set_silent_once(true);
      silent_pending_ = false;
    }
    {
      std::lock_guard<std::mutex> lock(mutex_);
      active_link_ = link;
      device_ = std::move(device);
    }
  }
}

}  // namespace otl
