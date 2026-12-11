#include "otl/otl_c_api.h"

#include <algorithm>
#include <cstring>
#include <memory>
#include <new>
#include <string>
#include <vector>

#include "otl/bp.hpp"
#include "otl/client.hpp"
#include "otl/crc.hpp"
#include "otl/discovery.hpp"
#include "otl/huafei.hpp"
#include "otl/huafei_mock.hpp"
#include "otl/link.hpp"
#include "otl/mock_device.hpp"
#include "otl/protocol.hpp"
static_assert(sizeof(otl_identity_t) == 20, "unexpected otl_identity_t layout");
static_assert(sizeof(otl_identity_v2_t) == 120, "unexpected otl_identity_v2_t layout");
static_assert(sizeof(otl_frame_t) == 72, "unexpected otl_frame_t layout");
static_assert(sizeof(otl_event_t) == 266, "unexpected otl_event_t layout");
static_assert(sizeof(otl_telemetry_t) == 262, "unexpected otl_telemetry_t layout");
static_assert(sizeof(otl_discovery_t) == 72, "unexpected otl_discovery_t layout");
static_assert(sizeof(otl_huafei_heartbeat_t) == 12, "unexpected otl_huafei_heartbeat_t layout");
static_assert(sizeof(otl_roi_t) == 8, "unexpected otl_roi_t layout");
static_assert(sizeof(otl_auto_exposure_t) == 28, "unexpected otl_auto_exposure_t layout");
static_assert(sizeof(otl_auto_exposure_state_t) == 16,
              "unexpected otl_auto_exposure_state_t layout");
static_assert(sizeof(otl_focus_result_t) == 16, "unexpected otl_focus_result_t layout");
static_assert(sizeof(otl_capture_profile_t) == 16, "unexpected otl_capture_profile_t layout");
static_assert(sizeof(otl_position_t) == 40, "unexpected otl_position_t layout");
static_assert(sizeof(otl_attitude_t) == 32, "unexpected otl_attitude_t layout");
static_assert(sizeof(otl_flight_status_t) == 24, "unexpected otl_flight_status_t layout");
static_assert(sizeof(otl_time_sync_status_t) == 24,
              "unexpected otl_time_sync_status_t layout");
static_assert(sizeof(otl_gimbal_state_t) == 28, "unexpected otl_gimbal_state_t layout");
static_assert(sizeof(otl_gimbal_limits_t) == 28, "unexpected otl_gimbal_limits_t layout");
static_assert(sizeof(otl_gimbal_control_t) == 20, "unexpected otl_gimbal_control_t layout");
static_assert(sizeof(otl_gimbal_sweep_start_t) == 12,
              "unexpected otl_gimbal_sweep_start_t layout");
static_assert(sizeof(otl_gimbal_sweep_status_t) == 20,
              "unexpected otl_gimbal_sweep_status_t layout");
static_assert(sizeof(otl_copy_progress_t) == 28, "unexpected otl_copy_progress_t layout");
static_assert(sizeof(otl_power_status_t) == 12, "unexpected otl_power_status_t layout");
static_assert(sizeof(otl_cpu_status_t) == 4, "unexpected otl_cpu_status_t layout");
static_assert(sizeof(otl_device_descriptor_t) == 56,
              "unexpected otl_device_descriptor_t layout");
static_assert(sizeof(otl_channel_descriptor_t) == 56,
              "unexpected otl_channel_descriptor_t layout");
static_assert(sizeof(otl_motor_status_t) == 36, "unexpected otl_motor_status_t layout");
static_assert(sizeof(otl_encoder_t) == 32, "unexpected otl_encoder_t layout");
static_assert(sizeof(otl_device_status_t) == 16, "unexpected otl_device_status_t layout");
static_assert(sizeof(otl_periodic_status_t) == 24, "unexpected otl_periodic_status_t layout");
static_assert(sizeof(otl_periodic_start_t) == 25, "unexpected otl_periodic_start_t layout");
static_assert(sizeof(otl_start_result_t) == 12, "unexpected otl_start_result_t layout");
static_assert(sizeof(otl_active_task_t) == 21, "unexpected otl_active_task_t layout");
static_assert(sizeof(otl_format_progress_t) == 6, "unexpected otl_format_progress_t layout");
static_assert(sizeof(otl_time_info_t) == 21, "unexpected otl_time_info_t layout");
static_assert(sizeof(otl_limits_t) == 16, "unexpected otl_limits_t layout");
static_assert(sizeof(otl_license_t) == 72, "unexpected otl_license_t layout");

struct otl_client_t {
  std::unique_ptr<otl::Client> client;
  std::unique_ptr<otl::MockDevice> device;  // loopback only
  std::uint8_t node = 1;
  otl_raw_frame_cb raw_cb = nullptr;
  void* raw_user = nullptr;
};

struct otl_huafei_t {
  std::shared_ptr<otl::HuafeiClient> client;
  otl_raw_frame_cb raw_cb = nullptr;
  void* raw_user = nullptr;
};

struct otl_huafei_mock_t {
  std::shared_ptr<otl::HuafeiMockDevice> device;
  std::uint16_t port = 0;
};

struct otl_device_t {
  std::shared_ptr<otl::TcpMockServer> server;
};

namespace {

thread_local std::string g_last_error;

int fail(const std::string& message, int code = -4) {
  g_last_error = message;
  return code;
}

bool copy_out(const std::vector<std::uint8_t>& data, std::uint8_t* out, std::uint32_t cap,
              int* copied) {
  if (data.size() > cap) {
    return false;
  }
  if (!data.empty()) {
    if (out == nullptr) {
      return false;
    }
    std::memcpy(out, data.data(), data.size());
  }
  *copied = static_cast<int>(data.size());
  return true;
}

bool copy_string(const std::string& value, char* out, std::uint32_t cap,
                 std::uint32_t* out_len) {
  if (out_len != nullptr) *out_len = static_cast<std::uint32_t>(value.size());
  if (out == nullptr || value.size() >= cap) return false;
  if (!value.empty()) std::memcpy(out, value.data(), value.size());
  out[value.size()] = '\0';
  return true;
}

otl::objects::AutoExposure auto_exposure_from_c(const otl_auto_exposure_t& value) {
  otl::objects::AutoExposure out;
  out.enable = value.enable;
  out.mode = value.mode;
  out.metering = value.metering;
  out.flags = value.flags;
  out.target_luma = value.target_luma;
  out.roi.x0 = value.roi.x0;
  out.roi.y0 = value.roi.y0;
  out.roi.width = value.roi.width;
  out.roi.height = value.roi.height;
  out.min_exposure_us = value.min_exposure_us;
  out.max_exposure_us = value.max_exposure_us;
  out.max_gain_x100 = value.max_gain_x100;
  out.speed = value.speed;
  for (std::size_t i = 0; i < 3; ++i) out.reserved[i] = value.reserved[i];
  return out;
}

void auto_exposure_to_c(const otl::objects::AutoExposure& value, otl_auto_exposure_t* out) {
  out->enable = value.enable;
  out->mode = value.mode;
  out->metering = value.metering;
  out->flags = value.flags;
  out->target_luma = value.target_luma;
  out->roi.x0 = value.roi.x0;
  out->roi.y0 = value.roi.y0;
  out->roi.width = value.roi.width;
  out->roi.height = value.roi.height;
  out->min_exposure_us = value.min_exposure_us;
  out->max_exposure_us = value.max_exposure_us;
  out->max_gain_x100 = value.max_gain_x100;
  out->speed = value.speed;
  for (std::size_t i = 0; i < 3; ++i) out->reserved[i] = value.reserved[i];
}

void auto_exposure_state_to_c(const otl::objects::AutoExposureState& value,
                              otl_auto_exposure_state_t* out) {
  out->state = value.state;
  out->flags = value.flags;
  for (std::size_t i = 0; i < 2; ++i) out->reserved[i] = value.reserved[i];
  out->applied_exposure_us = value.applied_exposure_us;
  out->applied_gain_x100 = value.applied_gain_x100;
  out->current_luma = value.current_luma;
  out->target_luma = value.target_luma;
  for (std::size_t i = 0; i < 2; ++i) out->reserved2[i] = value.reserved2[i];
}

otl::objects::CaptureProfile capture_profile_from_c(const otl_capture_profile_t& value) {
  otl::objects::CaptureProfile out;
  out.scan_mode = value.scan_mode;
  out.scan_axis = value.scan_axis;
  out.flags = value.flags;
  out.reserved = value.reserved;
  out.scan_half_angle_deg = value.scan_half_angle_deg;
  out.duration_s = value.duration_s;
  out.flight_speed_dm_s = value.flight_speed_dm_s;
  out.lens_focal_mm = value.lens_focal_mm;
  out.reserved2 = value.reserved2;
  return out;
}

void capture_profile_to_c(const otl::objects::CaptureProfile& value, otl_capture_profile_t* out) {
  out->scan_mode = value.scan_mode;
  out->scan_axis = value.scan_axis;
  out->flags = value.flags;
  out->reserved = value.reserved;
  out->scan_half_angle_deg = value.scan_half_angle_deg;
  out->duration_s = value.duration_s;
  out->flight_speed_dm_s = value.flight_speed_dm_s;
  out->lens_focal_mm = value.lens_focal_mm;
  out->reserved2 = value.reserved2;
}

otl::objects::GimbalControl gimbal_control_from_c(const otl_gimbal_control_t& value) {
  otl::objects::GimbalControl out;
  out.mode = value.mode;
  out.axis_mask = value.axis_mask;
  for (std::size_t i = 0; i < 2; ++i) out.reserved[i] = value.reserved[i];
  out.pitch_deg = value.pitch_deg;
  out.roll_deg = value.roll_deg;
  out.yaw_deg = value.yaw_deg;
  out.duration_ms = value.duration_ms;
  out.reserved2 = value.reserved2;
  return out;
}

otl::objects::GimbalSweepStart gimbal_sweep_from_c(const otl_gimbal_sweep_start_t& value) {
  otl::objects::GimbalSweepStart out;
  out.axis = value.axis;
  out.reserved = value.reserved;
  out.half_angle_deg = value.half_angle_deg;
  out.period_ms = value.period_ms;
  out.speed_dps = value.speed_dps;
  out.count = value.count;
  return out;
}

void gimbal_state_to_c(const otl::objects::GimbalState& value, otl_gimbal_state_t* out) {
  out->mode = value.mode;
  out->mounted_upward = value.mounted_upward;
  out->reset_state = value.reset_state;
  out->fault = value.fault;
  out->pitch_deg = value.pitch_deg;
  out->roll_deg = value.roll_deg;
  out->yaw_deg = value.yaw_deg;
  out->utc_ns = value.utc_ns;
  out->flags = value.flags;
}

void gimbal_limits_to_c(const otl::objects::GimbalLimits& value, otl_gimbal_limits_t* out) {
  out->pitch_min_deg = value.pitch_min_deg;
  out->pitch_max_deg = value.pitch_max_deg;
  out->roll_min_deg = value.roll_min_deg;
  out->roll_max_deg = value.roll_max_deg;
  out->yaw_min_deg = value.yaw_min_deg;
  out->yaw_max_deg = value.yaw_max_deg;
  out->flags = value.flags;
}

void gimbal_sweep_status_to_c(const otl::objects::GimbalSweepStatus& value,
                              otl_gimbal_sweep_status_t* out) {
  out->job_id = value.job_id;
  out->period_ms = value.period_ms;
  out->count_total = value.count_total;
  out->count_done = value.count_done;
  out->current_angle_deg = value.current_angle_deg;
  out->state = value.state;
  for (std::size_t i = 0; i < 3; ++i) out->reserved[i] = value.reserved[i];
}

void copy_progress_to_c(const otl::objects::CopyProgress& value, otl_copy_progress_t* out) {
  out->job_id = value.job_id;
  out->state = value.state;
  out->percent = value.percent;
  for (std::size_t i = 0; i < 2; ++i) out->reserved[i] = value.reserved[i];
  out->eta_s = value.eta_s;
  out->bytes_done = value.bytes_done;
  out->bytes_total = value.bytes_total;
}

otl::device::PeriodicStart periodic_from_c(const otl_periodic_start_t& value) {
  otl::device::PeriodicStart out;
  out.profile = value.profile;
  out.period_ms = value.period_ms;
  out.count = value.count;
  out.duty_permille = value.duty_permille;
  out.p1 = value.p1;
  out.p2 = value.p2;
  out.speed = value.speed;
  out.accel = value.accel;
  return out;
}

void device_descriptor_to_c(const otl::device::DeviceDescriptor& value,
                            otl_device_descriptor_t* out) {
  std::memset(out, 0, sizeof(*out));
  out->device_id = value.device_id;
  out->device_class = value.device_class;
  out->device_type = value.device_type;
  out->capabilities = value.capabilities;
  out->control_modes = value.control_modes;
  out->min_period_ms = value.min_period_ms;
  out->max_period_ms = value.max_period_ms;
  out->max_period_count = value.max_period_count;
  out->periodic_profiles = value.periodic_profiles;
  out->channel_count = value.channel_count;
  out->name_len = static_cast<std::uint8_t>(
      std::min<std::size_t>(value.name.size(), sizeof(out->name)));
  std::memcpy(out->name, value.name.data(), out->name_len);
}

void channel_descriptor_to_c(const otl::device::ChannelDescriptor& value,
                             otl_channel_descriptor_t* out) {
  std::memset(out, 0, sizeof(*out));
  out->channel_id = value.channel_id;
  out->kind = value.kind;
  out->access = value.access;
  out->data_type = value.data_type;
  out->unit = value.unit;
  out->flags = value.flags;
  out->min = value.min;
  out->max = value.max;
  out->step = value.step;
  out->default_value = value.default_value;
  out->name_len = static_cast<std::uint8_t>(
      std::min<std::size_t>(value.name.size(), sizeof(out->name)));
  std::memcpy(out->name, value.name.data(), out->name_len);
}

void motor_status_to_c(const otl::device::MotorStatus& value, otl_motor_status_t* out) {
  out->position = value.position;
  out->target = value.target;
  out->velocity = value.velocity;
  out->state = value.state;
  out->limit_flags = value.limit_flags;
  out->encoder_count = value.encoder_count;
  out->encoder_valid = value.encoder_valid;
  out->utc_ns = value.utc_ns;
}

void encoder_to_c(const otl::device::Encoder& value, otl_encoder_t* out) {
  out->count = value.count;
  out->angle_deg = value.angle_deg;
  out->velocity_dps = value.velocity_dps;
  out->utc_ns = value.utc_ns;
  out->index_valid = value.index_valid;
}

void device_status_to_c(const otl::device::DeviceStatus& value, otl_device_status_t* out) {
  out->state = value.state;
  out->fault = value.fault;
  out->error_code = value.error_code;
  out->utc_ns = value.utc_ns;
}

void periodic_status_to_c(const otl::device::PeriodicStatus& value,
                          otl_periodic_status_t* out) {
  out->job_id = value.job_id;
  out->period_ms = value.period_ms;
  out->next_in_ms = value.next_in_ms;
  out->count_total = value.count_total;
  out->count_done = value.count_done;
  out->current = value.current;
  out->profile = value.profile;
  out->state = value.state;
}

}  // namespace

extern "C" {

const char* otl_version(void) { return "0.8.0"; }

const char* otl_arch(void) {
#if defined(__aarch64__) || defined(_M_ARM64)
  return "arm64";
#elif defined(__arm__) || defined(_M_ARM)
  return "armhf";
#elif defined(__x86_64__) || defined(_M_X64)
  return "amd64";
#elif defined(__i386__) || defined(_M_IX86)
  return "x86";
#else
  return "unknown";
#endif
}

std::uint32_t otl_pointer_bits(void) {
  return static_cast<std::uint32_t>(sizeof(void*) * 8);
}

const char* otl_last_error(void) { return g_last_error.c_str(); }

std::uint16_t otl_crc16(const std::uint8_t* data, std::uint32_t len) {
  if (data == nullptr && len != 0) {
    return 0;
  }
  return otl::crc16_ccitt_false(data, len);
}

std::uint32_t otl_crc32c(const std::uint8_t* data, std::uint32_t len) {
  if (data == nullptr && len != 0) {
    return 0;
  }
  return otl::crc32c(data, len);
}

int otl_frame_encode(std::uint32_t id, const std::uint8_t* tp, std::uint32_t tp_len,
                     std::uint8_t* out, std::uint32_t out_cap) {
  if (tp == nullptr || tp_len == 0 || tp_len > 64 || out == nullptr) {
    return fail("invalid frame encode arguments", -1);
  }
  try {
    std::vector<std::uint8_t> segment(tp, tp + tp_len);
    const auto frame = otl::encode_frame(id, segment);
    if (frame.size() > out_cap) {
      return fail("output buffer too small", -1);
    }
    std::memcpy(out, frame.data(), frame.size());
    return static_cast<int>(frame.size());
  } catch (const std::exception& error) {
    return fail(error.what());
  }
}

int otl_frame_decode(const std::uint8_t* data, std::uint32_t len, otl_frame_t* out) {
  if (data == nullptr || out == nullptr) {
    return fail("invalid frame decode arguments", -1);
  }
  const auto frame = otl::decode_frame(data, len);
  if (!frame) {
    return fail("invalid or corrupt frame");
  }
  std::memset(out, 0, sizeof(*out));
  out->id = frame->id;
  out->version = frame->version;
  out->tp_len = static_cast<std::uint8_t>(frame->tp.size());
  std::memcpy(out->tp, frame->tp.data(), frame->tp.size());
  return 0;
}

int otl_tp_segment_count(std::uint32_t message_len) {
  if (message_len > otl::kMaxMessageSize) {
    return fail("message too large", -1);
  }
  if (message_len <= 62) {
    return 1;
  }
  const std::uint32_t remaining = message_len - 59;
  return 1 + static_cast<int>((remaining + 62) / 63);
}

int otl_tp_segment(const std::uint8_t* message, std::uint32_t message_len, std::uint32_t index,
                   std::uint8_t* out, std::uint32_t out_cap) {
  if ((message == nullptr && message_len != 0) || out == nullptr) {
    return fail("invalid TP segment arguments", -1);
  }
  try {
    std::vector<std::uint8_t> payload;
    if (message_len != 0) {
      payload.assign(message, message + message_len);
    }
    const auto segments = otl::segment_message(payload);
    if (index >= segments.size()) {
      return fail("TP segment index out of range", -1);
    }
    const auto& segment = segments[index];
    if (segment.size() > out_cap) {
      return fail("output buffer too small", -1);
    }
    std::memcpy(out, segment.data(), segment.size());
    return static_cast<int>(segment.size());
  } catch (const std::exception& error) {
    return fail(error.what());
  }
}

otl_client_t* otl_client_new_loopback(std::uint8_t node_id) {
  try {
    auto pair = otl::make_loopback_pair();
    auto handle = std::make_unique<otl_client_t>();
    handle->node = node_id;
    handle->client = std::make_unique<otl::Client>(pair.first, node_id);
    handle->device = std::make_unique<otl::MockDevice>(pair.second, node_id);
    handle->device->start();
    return handle.release();
  } catch (const std::exception& error) {
    fail(error.what());
    return nullptr;
  }
}

otl_client_t* otl_client_new_virtual_serial(std::uint8_t node_id) {
  try {
    auto pair = otl::make_virtual_serial_pair();
    auto handle = std::make_unique<otl_client_t>();
    handle->node = node_id;
    handle->client = std::make_unique<otl::Client>(pair.first, node_id);
    handle->device = std::make_unique<otl::MockDevice>(pair.second, node_id, 2);
    handle->device->start();
    return handle.release();
  } catch (const std::exception& error) {
    fail(error.what());
    return nullptr;
  }
}

otl_client_t* otl_client_new_serial(const char* port, std::uint32_t baud, std::uint8_t data_bits,
                                    std::uint8_t parity, std::uint8_t stop_bits, std::uint8_t flow,
                                    std::uint8_t node_id) {
  if (port == nullptr) {
    fail("serial port is null", -1);
    return nullptr;
  }
  if (baud < 9600 || baud > 4000000 || data_bits < 5 || data_bits > 8 || parity > 2 ||
      (stop_bits != 1 && stop_bits != 2) || flow > 1) {
    fail("invalid serial format", -1);
    return nullptr;
  }
  otl::SerialConfig config;
  config.baud = baud;
  config.data_bits = data_bits;
  config.parity = parity;
  config.stop_bits = stop_bits;
  config.flow = flow;
  std::string error;
  auto link = otl::SerialLink::open(port, config, &error);
  if (!link) {
    fail("serial open failed: " + error);
    return nullptr;
  }
  try {
    auto handle = std::make_unique<otl_client_t>();
    handle->node = node_id;
    handle->client = std::make_unique<otl::Client>(std::move(link), node_id);
    return handle.release();
  } catch (const std::exception& e) {
    fail(e.what());
    return nullptr;
  }
}

otl_client_t* otl_client_new_tcp(const char* host, std::uint16_t port, std::uint8_t node_id) {
  if (host == nullptr) {
    fail("host is null", -1);
    return nullptr;
  }
  std::string error;
  auto link = otl::TcpLink::connect(host, port, &error);
  if (!link) {
    fail("TCP connect failed: " + error);
    return nullptr;
  }
  try {
    auto handle = std::make_unique<otl_client_t>();
    handle->node = node_id;
    handle->client = std::make_unique<otl::Client>(std::move(link), node_id);
    return handle.release();
  } catch (const std::exception& e) {
    fail(e.what());
    return nullptr;
  }
}

void otl_client_free(otl_client_t* client) {
  if (client == nullptr) {
    return;
  }
  if (client->device) {
    client->device->stop();
  }
  delete client;
}

int otl_client_identify(otl_client_t* client, otl_identity_t* out) {
  if (client == nullptr || !client->client || out == nullptr) {
    return fail("invalid client", -1);
  }
  try {
    const auto identity = client->client->identify();
    std::memset(out, 0, sizeof(*out));
    out->node_id = identity.node_id;
    out->vendor_id = identity.vendor_id;
    out->product_id = identity.product_id;
    out->serial_number = identity.serial_number;
    out->fw_version = identity.fw_version;
    out->protocol_version = identity.protocol_version;
    out->dictionary_revision = identity.dictionary_revision;
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what());
  }
}

int otl_client_set_raw_frame_cb(otl_client_t* client, otl_raw_frame_cb cb, void* user) {
  if (client == nullptr || !client->client) return fail("invalid client", -1);
  client->raw_cb = cb;
  client->raw_user = user;
  otl_client_t* handle = client;
  client->client->set_raw_frame_hook([handle](bool tx, const std::uint8_t* data, std::size_t len) {
    if (handle->raw_cb != nullptr) {
      handle->raw_cb(handle->raw_user, tx ? 1 : 0, data, static_cast<std::uint32_t>(len));
    }
  });
  return 0;
}

int otl_client_identify_v2(otl_client_t* client, otl_identity_v2_t* out) {
  if (client == nullptr || !client->client || out == nullptr) {
    return fail("invalid client", -1);
  }
  try {
    const auto identity = client->client->identify();
    std::memset(out, 0, sizeof(*out));
    out->node_id = identity.node_id;
    out->vendor_id = identity.vendor_id;
    out->product_id = identity.product_id;
    out->serial_number = identity.serial_number;
    out->fw_version = identity.fw_version;
    out->protocol_version = identity.protocol_version;
    out->dictionary_revision = identity.dictionary_revision;
    std::memcpy(out->vendor, identity.vendor.data(),
                std::min(identity.vendor.size(), sizeof(out->vendor) - 1));
    std::memcpy(out->product, identity.product.data(),
                std::min(identity.product.size(), sizeof(out->product) - 1));
    std::memcpy(out->serial, identity.serial.data(),
                std::min(identity.serial.size(), sizeof(out->serial) - 1));
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what());
  }
}

int otl_client_hello(otl_client_t* client, std::uint32_t client_epoch) {
  if (client == nullptr || !client->client) {
    return fail("invalid client", -1);
  }
  try {
    client->client->hello(client_epoch);
    return 0;
  } catch (const std::exception& e) {
    return fail(e.what(), -1);
  }
}

int otl_client_reconnect(otl_client_t* client) {
  if (client == nullptr || !client->client) {
    return fail("invalid client", -1);
  }
  return client->client->reconnect() ? 0 : fail("TCP reconnect failed", -1);
}

int otl_client_subscribe(otl_client_t* client, std::uint8_t page, std::uint16_t period_ms,
                         std::uint16_t ttl_s, std::uint16_t* granted_period_ms) {
  if (client == nullptr || !client->client) {
    return fail("invalid client", -1);
  }
  try {
    const std::uint16_t granted = client->client->subscribe(page, period_ms, ttl_s);
    if (granted_period_ms != nullptr) *granted_period_ms = granted;
    return 0;
  } catch (const std::exception& e) {
    return fail(e.what(), -1);
  }
}

int otl_client_poll_telemetry(otl_client_t* client, otl_telemetry_t* out,
                              std::uint32_t timeout_ms) {
  if (client == nullptr || !client->client || out == nullptr) {
    return fail("invalid client", -1);
  }
  try {
    auto telemetry = client->client->poll_telemetry(static_cast<int>(timeout_ms));
    if (!telemetry) return 0;
    std::memset(out, 0, sizeof(*out));
    out->seq = telemetry->seq;
    out->flags = telemetry->flags;
    const std::size_t copy = std::min<std::size_t>(telemetry->data.size(), sizeof(out->data));
    out->data_len = static_cast<std::uint16_t>(copy);
    std::memcpy(out->data, telemetry->data.data(), copy);
    return 1;
  } catch (const std::exception& e) {
    return fail(e.what(), -1);
  }
}

int otl_client_request_tid(otl_client_t* client, std::uint8_t svc, std::uint8_t grp,
                           std::uint8_t obj, std::uint8_t sub, std::uint16_t tid,
                           const std::uint8_t* args, std::uint32_t args_len,
                           std::uint32_t timeout_ms, std::uint8_t* out, std::uint32_t out_cap,
                           std::uint8_t* result) {
  if (client == nullptr || !client->client || result == nullptr ||
      (args == nullptr && args_len != 0)) {
    return fail("invalid request arguments", -1);
  }
  try {
    std::vector<std::uint8_t> input;
    if (args_len != 0) input.assign(args, args + args_len);
    const otl::Response response = client->client->request(
        svc, grp, obj, sub, input, 3, static_cast<int>(timeout_ms), tid);
    *result = response.result;
    const std::uint32_t copy = std::min<std::uint32_t>(
        static_cast<std::uint32_t>(response.data.size()), out_cap);
    if (copy != 0) {
      if (out == nullptr) return fail("output buffer is null", -1);
      std::memcpy(out, response.data.data(), copy);
    }
    return static_cast<int>(copy);
  } catch (const std::exception& e) {
    return fail(e.what(), -1);
  }
}

int otl_client_get_exposure_us(otl_client_t* client, std::uint32_t* value) {
  if (client == nullptr || !client->client || value == nullptr) return fail("invalid client", -1);
  try {
    *value = client->client->get_exposure_us();
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_set_exposure_us(otl_client_t* client, std::uint32_t value,
                               std::uint8_t* result) {
  if (client == nullptr || !client->client || result == nullptr) return fail("invalid client", -1);
  try {
    *result = client->client->set_exposure_us(value).result;
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_get_device_state(otl_client_t* client, std::uint8_t* value) {
  if (client == nullptr || !client->client || value == nullptr) return fail("invalid client", -1);
  try {
    *value = client->client->get_device_state();
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_start_acquisition(otl_client_t* client, std::uint8_t mode, const char* name,
                                 otl_start_result_t* out, std::uint8_t* result) {
  if (client == nullptr || !client->client || result == nullptr) return fail("invalid client", -1);
  try {
    const otl::StartResult started = client->client->start_acquisition(mode, name == nullptr ? "" : name);
    if (out != nullptr) {
      out->task_id = started.task_id;
      out->session_id = started.session_id;
      out->params_hash = started.params_hash;
    }
    *result = otl::kResultAccepted;
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_stop_acquisition(otl_client_t* client, std::uint8_t mode,
                                std::uint8_t* result) {
  if (client == nullptr || !client->client || result == nullptr) return fail("invalid client", -1);
  try {
    *result = client->client->stop_acquisition(mode).result;
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_abort_acquisition(otl_client_t* client, std::uint8_t reason,
                                 std::uint8_t* result) {
  if (client == nullptr || !client->client || result == nullptr) return fail("invalid client", -1);
  try {
    *result = client->client->abort_acquisition(reason).result;
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_trigger(otl_client_t* client, std::uint8_t count, std::uint8_t* result) {
  if (client == nullptr || !client->client || result == nullptr) return fail("invalid client", -1);
  try {
    *result = client->client->trigger(count).result;
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_get_total_bytes(otl_client_t* client, std::uint64_t* value) {
  if (client == nullptr || !client->client || value == nullptr) return fail("invalid client", -1);
  try {
    *value = client->client->get_total_bytes();
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_get_free_bytes(otl_client_t* client, std::uint64_t* value) {
  if (client == nullptr || !client->client || value == nullptr) return fail("invalid client", -1);
  try {
    *value = client->client->get_free_bytes();
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_estimate_space(otl_client_t* client, std::uint32_t runtime_s, std::uint8_t mode,
                              std::uint64_t* need_bytes) {
  if (client == nullptr || !client->client || need_bytes == nullptr) {
    return fail("invalid client", -1);
  }
  try {
    *need_bytes = client->client->estimate_space(runtime_s, mode);
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_format_storage(otl_client_t* client, std::uint8_t target, std::uint8_t quick,
                              std::uint32_t confirm, std::uint8_t* result) {
  if (client == nullptr || !client->client || result == nullptr) return fail("invalid client", -1);
  try {
    *result = client->client->format_storage(target, quick, confirm).result;
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_get_format_progress(otl_client_t* client, otl_format_progress_t* out) {
  if (client == nullptr || !client->client || out == nullptr) return fail("invalid client", -1);
  try {
    const auto value = client->client->get_format_progress();
    out->state = value.state;
    out->percent = value.percent;
    out->eta_s = value.eta_s;
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_get_time_now(otl_client_t* client, otl_time_info_t* out) {
  if (client == nullptr || !client->client || out == nullptr) return fail("invalid client", -1);
  try {
    const auto value = client->client->get_time_now();
    out->utc_ns = value.utc_ns;
    out->mono_ns = value.mono_ns;
    out->sync_state = value.sync_state;
    out->uncertainty_ns = value.uncertainty_ns;
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_set_time(otl_client_t* client, std::uint64_t utc_ns,
                        std::uint32_t uncertainty_ns, std::uint64_t* applied_utc_ns) {
  if (client == nullptr || !client->client) return fail("invalid client", -1);
  try {
    const std::uint64_t applied = client->client->set_time(utc_ns, uncertainty_ns);
    if (applied_utc_ns != nullptr) *applied_utc_ns = applied;
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_time_set(otl_client_t* client, std::uint64_t utc_ns,
                        std::uint32_t uncertainty_ns, std::uint64_t* applied_utc_ns) {
  return otl_client_set_time(client, utc_ns, uncertainty_ns, applied_utc_ns);
}

int otl_client_get_preview_source(otl_client_t* client, std::uint8_t* value) {
  if (client == nullptr || !client->client || value == nullptr) return fail("invalid client", -1);
  try {
    *value = client->client->get_preview_source();
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_set_preview_source(otl_client_t* client, std::uint8_t source,
                                  std::uint8_t* result) {
  if (client == nullptr || !client->client || result == nullptr) return fail("invalid client", -1);
  try {
    *result = client->client->set_preview_source(source).result;
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_get_preview_uri(otl_client_t* client, char* out, std::uint32_t out_cap,
                               std::uint32_t* out_len) {
  if (client == nullptr || !client->client) return fail("invalid client", -1);
  try {
    const auto value = client->client->get_preview_uri();
    return copy_string(value, out, out_cap, out_len) ? 0
                                                     : fail("output buffer too small", -1);
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_delete_session(otl_client_t* client, std::uint32_t session_id,
                              std::uint32_t confirm, std::uint8_t* result) {
  if (client == nullptr || !client->client || result == nullptr) return fail("invalid client", -1);
  try {
    *result = client->client->delete_session(session_id, confirm).result;
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_calibrate(otl_client_t* client, std::uint8_t type, std::uint8_t mode,
                         std::uint8_t* result) {
  if (client == nullptr || !client->client || result == nullptr) return fail("invalid client", -1);
  try {
    *result = client->client->calibrate(type, mode).result;
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_preview_start(otl_client_t* client, std::uint8_t source, std::uint8_t profile,
                             std::uint8_t transport, std::uint32_t* stream_id) {
  if (client == nullptr || !client->client || stream_id == nullptr) {
    return fail("invalid client", -1);
  }
  try {
    *stream_id = client->client->preview_start(source, profile, transport);
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_preview_stop(otl_client_t* client, std::uint32_t stream_id,
                            std::uint8_t* result) {
  if (client == nullptr || !client->client || result == nullptr) return fail("invalid client", -1);
  try {
    *result = client->client->preview_stop(stream_id).result;
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_get_vendor_name(otl_client_t* client, char* out, std::uint32_t out_cap,
                               std::uint32_t* out_len) {
  if (client == nullptr || !client->client) return fail("invalid client", -1);
  try {
    const auto value = client->client->get_vendor_name();
    return copy_string(value, out, out_cap, out_len) ? 0
                                                     : fail("output buffer too small", -1);
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_get_product_name(otl_client_t* client, char* out, std::uint32_t out_cap,
                                std::uint32_t* out_len) {
  if (client == nullptr || !client->client) return fail("invalid client", -1);
  try {
    const auto value = client->client->get_product_name();
    return copy_string(value, out, out_cap, out_len) ? 0
                                                     : fail("output buffer too small", -1);
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_get_serial_string(otl_client_t* client, char* out, std::uint32_t out_cap,
                                 std::uint32_t* out_len) {
  if (client == nullptr || !client->client) return fail("invalid client", -1);
  try {
    const auto value = client->client->get_serial_string();
    return copy_string(value, out, out_cap, out_len) ? 0
                                                     : fail("output buffer too small", -1);
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_get_license_status(otl_client_t* client, otl_license_t* out) {
  if (client == nullptr || !client->client || out == nullptr) return fail("invalid client", -1);
  try {
    const auto value = client->client->get_license_status();
    std::memset(out, 0, sizeof(*out));
    out->state = value.state;
    out->flags = value.flags;
    out->detail = value.detail;
    out->expiry_utc = value.expiry_utc;
    std::memcpy(out->info, value.info.data(), std::min(value.info.size(), sizeof(out->info) - 1));
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_is_authorized(otl_client_t* client, int* out) {
  if (client == nullptr || !client->client || out == nullptr) return fail("invalid client", -1);
  try {
    *out = client->client->is_authorized() ? 1 : 0;
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_get_capability_bitmap(otl_client_t* client, std::uint64_t* value) {
  if (client == nullptr || !client->client || value == nullptr) return fail("invalid client", -1);
  try {
    *value = client->client->get_capability_bitmap();
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_get_limits(otl_client_t* client, otl_limits_t* out) {
  if (client == nullptr || !client->client || out == nullptr) return fail("invalid client", -1);
  try {
    const auto value = client->client->get_limits();
    out->max_tp_message = value.max_tp_message;
    out->max_read_len = value.max_read_len;
    out->max_chunk = value.max_chunk;
    out->max_transfers = value.max_transfers;
    out->max_subscriptions = value.max_subscriptions;
    out->dedup_window_ms = value.dedup_window_ms;
    out->tp_seg_max = value.tp_seg_max;
    out->reserved = value.reserved;
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_get_cp_link_select(otl_client_t* client, std::uint8_t* value) {
  if (client == nullptr || !client->client || value == nullptr) return fail("invalid client", -1);
  try {
    *value = client->client->get_cp_link_select();
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_set_cp_link_select(otl_client_t* client, std::uint8_t value,
                                  std::uint8_t* result) {
  if (client == nullptr || !client->client || result == nullptr) return fail("invalid client", -1);
  try {
    *result = client->client->set_cp_link_select(value).result;
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_get_serial_port(otl_client_t* client, char* out, std::uint32_t out_cap,
                               std::uint32_t* out_len) {
  if (client == nullptr || !client->client) return fail("invalid client", -1);
  try {
    const auto value = client->client->get_serial_port();
    return copy_string(value, out, out_cap, out_len) ? 0
                                                     : fail("output buffer too small", -1);
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_set_serial_port(otl_client_t* client, const char* port, std::uint8_t* result) {
  if (client == nullptr || !client->client || port == nullptr || result == nullptr) {
    return fail("invalid arguments", -1);
  }
  try {
    *result = client->client->set_serial_port(port).result;
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_get_serial_baud(otl_client_t* client, std::uint32_t* value) {
  if (client == nullptr || !client->client || value == nullptr) return fail("invalid client", -1);
  try {
    *value = client->client->get_serial_baud();
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_set_serial_baud(otl_client_t* client, std::uint32_t baud, std::uint8_t* result) {
  if (client == nullptr || !client->client || result == nullptr) return fail("invalid client", -1);
  try {
    *result = client->client->set_serial_baud(baud).result;
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_get_serial_format(otl_client_t* client, std::uint8_t* value) {
  if (client == nullptr || !client->client || value == nullptr) return fail("invalid client", -1);
  try {
    *value = client->client->get_serial_format();
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_set_serial_format(otl_client_t* client, std::uint8_t format,
                                 std::uint8_t* result) {
  if (client == nullptr || !client->client || result == nullptr) return fail("invalid client", -1);
  try {
    *result = client->client->set_serial_format(format).result;
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_get_serial_status(otl_client_t* client, std::uint8_t* value) {
  if (client == nullptr || !client->client || value == nullptr) return fail("invalid client", -1);
  try {
    *value = client->client->get_serial_status();
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_get_cp_link_active(otl_client_t* client, std::uint8_t* value) {
  if (client == nullptr || !client->client || value == nullptr) return fail("invalid client", -1);
  try {
    *value = client->client->get_cp_link_active();
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_reset(otl_client_t* client, std::uint8_t mode, std::uint8_t* result) {
  if (client == nullptr || !client->client || result == nullptr) return fail("invalid client", -1);
  try {
    *result = client->client->reset(mode).result;
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_get_active_task(otl_client_t* client, otl_active_task_t* out) {
  if (client == nullptr || !client->client || out == nullptr) return fail("invalid client", -1);
  try {
    const auto task = client->client->get_active_task();
    out->task_id = task.task_id;
    out->session_id = task.session_id;
    out->state = task.state;
    out->started_utc_ns = task.started_utc_ns;
    out->params_hash = task.params_hash;
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_read(otl_client_t* client, std::uint8_t grp, std::uint8_t obj, std::uint8_t sub,
                    std::uint8_t* out, std::uint32_t out_cap, std::uint8_t* result) {
  if (client == nullptr || !client->client || result == nullptr) {
    return fail("invalid client", -1);
  }
  try {
    const auto response = client->client->read(grp, obj, sub);
    *result = response.result;
    int copied = 0;
    if (!copy_out(response.data, out, out_cap, &copied)) {
      return fail("output buffer too small", -1);
    }
    return copied;
  } catch (const std::exception& error) {
    return fail(error.what());
  }
}

int otl_client_read_args(otl_client_t* client, std::uint8_t grp, std::uint8_t obj,
                         std::uint8_t sub, const std::uint8_t* args, std::uint32_t args_len,
                         std::uint8_t* out, std::uint32_t out_cap, std::uint8_t* result) {
  if (client == nullptr || !client->client || result == nullptr) {
    return fail("invalid client", -1);
  }
  try {
    std::vector<std::uint8_t> request_args;
    if (args != nullptr && args_len > 0) request_args.assign(args, args + args_len);
    const auto response = client->client->read(grp, obj, sub, request_args);
    *result = response.result;
    int copied = 0;
    if (!copy_out(response.data, out, out_cap, &copied)) {
      return fail("output buffer too small", -1);
    }
    return copied;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}
int otl_client_write(otl_client_t* client, std::uint8_t grp, std::uint8_t obj, std::uint8_t sub,
                     const std::uint8_t* data, std::uint32_t data_len, std::uint8_t* result) {
  if (client == nullptr || !client->client || result == nullptr ||
      (data == nullptr && data_len != 0)) {
    return fail("invalid client or data", -1);
  }
  try {
    std::vector<std::uint8_t> payload;
    if (data_len != 0) {
      payload.assign(data, data + data_len);
    }
    const auto response = client->client->write(grp, obj, sub, payload);
    *result = response.result;
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what());
  }
}

int otl_client_action(otl_client_t* client, std::uint8_t grp, std::uint8_t obj, std::uint8_t sub,
                      const std::uint8_t* args, std::uint32_t args_len, std::uint8_t* out,
                      std::uint32_t out_cap, std::uint8_t* result) {
  if (client == nullptr || !client->client || result == nullptr ||
      (args == nullptr && args_len != 0)) {
    return fail("invalid client or args", -1);
  }
  try {
    std::vector<std::uint8_t> payload;
    if (args_len != 0) {
      payload.assign(args, args + args_len);
    }
    const auto response = client->client->action(grp, obj, sub, payload);
    *result = response.result;
    int copied = 0;
    if (!copy_out(response.data, out, out_cap, &copied)) {
      return fail("output buffer too small", -1);
    }
    return copied;
  } catch (const std::exception& error) {
    return fail(error.what());
  }
}

int otl_client_get_device_alias(otl_client_t* client, char* out, std::uint32_t out_cap,
                                std::uint32_t* out_len) {
  if (client == nullptr || !client->client) return fail("invalid client", -1);
  try {
    const std::string value = client->client->get_device_alias();
    return copy_string(value, out, out_cap, out_len) ? 0
                                                     : fail("output buffer too small", -1);
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_set_device_alias(otl_client_t* client, const char* alias, std::uint8_t* result) {
  if (client == nullptr || !client->client || alias == nullptr || result == nullptr) {
    return fail("invalid arguments", -1);
  }
  try {
    *result = client->client->set_device_alias(alias).result;
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_get_mount_path(otl_client_t* client, char* out, std::uint32_t out_cap,
                              std::uint32_t* out_len) {
  if (client == nullptr || !client->client) return fail("invalid client", -1);
  try {
    const std::string value = client->client->get_mount_path();
    return copy_string(value, out, out_cap, out_len) ? 0
                                                     : fail("output buffer too small", -1);
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_get_line_period_us(otl_client_t* client, std::uint32_t* value) {
  if (client == nullptr || !client->client || value == nullptr) return fail("invalid client", -1);
  try {
    *value = client->client->get_line_period_us();
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_set_line_period_us(otl_client_t* client, std::uint32_t value,
                                  std::uint8_t* result) {
  if (client == nullptr || !client->client || result == nullptr) return fail("invalid client", -1);
  try {
    *result = client->client->set_line_period_us(value).result;
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_get_optics_config(otl_client_t* client, otl_optics_config_t* out) {
  if (client == nullptr || !client->client || out == nullptr) return fail("invalid client", -1);
  try {
    const auto value = client->client->get_optics_config();
    out->exposure_us = value.exposure_us;
    out->fps_x100 = value.fps_x100;
    out->gain_x100 = value.gain_x100;
    out->binw = value.binw;
    out->binh = value.binh;
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_set_optics_config(otl_client_t* client, const otl_optics_config_t* value,
                                 std::uint8_t* result) {
  if (client == nullptr || !client->client || value == nullptr || result == nullptr) {
    return fail("invalid client", -1);
  }
  try {
    otl::objects::OpticsConfig config;
    config.exposure_us = value->exposure_us;
    config.fps_x100 = value->fps_x100;
    config.gain_x100 = value->gain_x100;
    config.binw = value->binw;
    config.binh = value->binh;
    *result = client->client->set_optics_config(config).result;
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_get_binning(otl_client_t* client, otl_binning_t* out) {
  if (client == nullptr || !client->client || out == nullptr) return fail("invalid client", -1);
  try {
    const auto value = client->client->get_binning();
    out->x = value.x;
    out->y = value.y;
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_set_binning(otl_client_t* client, const otl_binning_t* value,
                           std::uint8_t* result) {
  if (client == nullptr || !client->client || value == nullptr || result == nullptr) {
    return fail("invalid client", -1);
  }
  try {
    otl::objects::Binning bin;
    bin.x = value->x;
    bin.y = value->y;
    *result = client->client->set_binning(bin).result;
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

#define OTL_C_U8_GET(name, method) \
  int name(otl_client_t* client, std::uint8_t* value) { \
    if (client == nullptr || !client->client || value == nullptr) return fail("invalid client", -1); \
    try { *value = client->client->method(); return 0; } \
    catch (const std::exception& error) { return fail(error.what(), -1); } \
  }

#define OTL_C_U8_SET(name, method) \
  int name(otl_client_t* client, std::uint8_t value, std::uint8_t* result) { \
    if (client == nullptr || !client->client || result == nullptr) return fail("invalid client", -1); \
    try { *result = client->client->method(value).result; return 0; } \
    catch (const std::exception& error) { return fail(error.what(), -1); } \
  }

OTL_C_U8_GET(otl_client_get_trigger_mode, get_trigger_mode)
OTL_C_U8_SET(otl_client_set_trigger_mode, set_trigger_mode)
OTL_C_U8_GET(otl_client_get_output_mode, get_output_mode)
OTL_C_U8_SET(otl_client_set_output_mode, set_output_mode)
OTL_C_U8_GET(otl_client_get_log_level, get_log_level)
OTL_C_U8_SET(otl_client_set_log_level, set_log_level)
OTL_C_U8_GET(otl_client_get_conformance_level, get_conformance_level)
OTL_C_U8_GET(otl_client_get_storage_health, get_storage_health)

int otl_client_get_altitude_reference(otl_client_t* client, float* value) {
  if (client == nullptr || !client->client || value == nullptr) return fail("invalid client", -1);
  try { *value = client->client->get_altitude_reference(); return 0; }
  catch (const std::exception& error) { return fail(error.what(), -1); }
}

int otl_client_set_altitude_reference(otl_client_t* client, float value, std::uint8_t* result) {
  if (client == nullptr || !client->client || result == nullptr) return fail("invalid client", -1);
  try { *result = client->client->set_altitude_reference(value).result; return 0; }
  catch (const std::exception& error) { return fail(error.what(), -1); }
}

int otl_client_get_sensor_serial(otl_client_t* client, char* out, std::uint32_t capacity,
                                 std::uint32_t* length) {
  if (client == nullptr || !client->client) return fail("invalid client", -1);
  try {
    const auto value = client->client->get_sensor_serial();
    return copy_string(value, out, capacity, length) ? 0 : fail("output buffer too small", -1);
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_get_device_type(otl_client_t* client, std::uint16_t* value) {
  if (client == nullptr || !client->client || value == nullptr) return fail("invalid client", -1);
  try { *value = client->client->get_device_type(); return 0; }
  catch (const std::exception& error) { return fail(error.what(), -1); }
}

int otl_client_get_uptime_ms(otl_client_t* client, std::uint32_t* value) {
  if (client == nullptr || !client->client || value == nullptr) return fail("invalid client", -1);
  try { *value = client->client->get_uptime_ms(); return 0; }
  catch (const std::exception& error) { return fail(error.what(), -1); }
}

int otl_client_get_hardware_version(otl_client_t* client, std::uint16_t* value) {
  if (client == nullptr || !client->client || value == nullptr) return fail("invalid client", -1);
  try { *value = client->client->get_hardware_version(); return 0; }
  catch (const std::exception& error) { return fail(error.what(), -1); }
}

int otl_client_get_capabilities_hash(otl_client_t* client, std::uint32_t* value) {
  if (client == nullptr || !client->client || value == nullptr) return fail("invalid client", -1);
  try { *value = client->client->get_capabilities_hash(); return 0; }
  catch (const std::exception& error) { return fail(error.what(), -1); }
}

int otl_client_get_error_last(otl_client_t* client, otl_error_record_t* out) {
  if (client == nullptr || !client->client || out == nullptr) return fail("invalid client", -1);
  try {
    const auto value = client->client->get_error_last();
    out->code = value.code;
    out->error_class = value.error_class;
    out->seq = value.seq;
    out->utc_ns = value.utc_ns;
    out->src_grp = value.src_grp;
    out->src_obj = value.src_obj;
    out->sub = value.sub;
    out->detail = value.detail;
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_get_frame_rate_x100(otl_client_t* client, std::uint32_t* value) {
  if (client == nullptr || !client->client || value == nullptr) return fail("invalid client", -1);
  try {
    *value = client->client->get_frame_rate_x100();
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_set_frame_rate_x100(otl_client_t* client, std::uint32_t value,
                                   std::uint8_t* result) {
  if (client == nullptr || !client->client || result == nullptr) return fail("invalid client", -1);
  try {
    *result = client->client->set_frame_rate_x100(value).result;
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_get_timing_mode(otl_client_t* client, std::uint8_t* value) {
  if (client == nullptr || !client->client || value == nullptr) return fail("invalid client", -1);
  try {
    *value = client->client->get_timing_mode();
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_set_timing_mode(otl_client_t* client, std::uint8_t value, std::uint8_t* result) {
  if (client == nullptr || !client->client || result == nullptr) return fail("invalid client", -1);
  try {
    *result = client->client->set_timing_mode(value).result;
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_get_auto_exposure(otl_client_t* client, otl_auto_exposure_t* out) {
  if (client == nullptr || !client->client || out == nullptr) return fail("invalid client", -1);
  try {
    auto_exposure_to_c(client->client->get_auto_exposure(), out);
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_set_auto_exposure(otl_client_t* client, const otl_auto_exposure_t* value,
                                 std::uint8_t* result) {
  if (client == nullptr || !client->client || value == nullptr || result == nullptr) {
    return fail("invalid arguments", -1);
  }
  try {
    *result = client->client->set_auto_exposure(auto_exposure_from_c(*value)).result;
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_get_auto_exposure_state(otl_client_t* client, otl_auto_exposure_state_t* out) {
  if (client == nullptr || !client->client || out == nullptr) return fail("invalid client", -1);
  try {
    auto_exposure_state_to_c(client->client->get_auto_exposure_state(), out);
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_auto_exposure_once(otl_client_t* client, std::uint16_t timeout_ms,
                                  std::uint8_t* result) {
  if (client == nullptr || !client->client || result == nullptr) return fail("invalid client", -1);
  try {
    *result = client->client->auto_exposure_once(timeout_ms).result;
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_autofocus(otl_client_t* client, std::uint8_t mode, const otl_roi_t* roi,
                         std::uint16_t timeout_ms, otl_focus_result_t* out,
                         std::uint8_t* result) {
  if (client == nullptr || !client->client || result == nullptr) return fail("invalid client", -1);
  try {
    otl::objects::Roi cpp_roi;
    if (roi != nullptr) {
      cpp_roi.x0 = roi->x0;
      cpp_roi.y0 = roi->y0;
      cpp_roi.width = roi->width;
      cpp_roi.height = roi->height;
    }
    const otl::objects::FocusResult focus = client->client->autofocus(mode, cpp_roi, timeout_ms);
    if (out != nullptr) {
      std::memset(out, 0, sizeof(*out));
      out->job_id = focus.job_id;
      out->position = focus.position;
      out->score = focus.score;
      out->result = focus.result;
      for (std::size_t i = 0; i < 3; ++i) out->reserved[i] = focus.reserved[i];
    }
    *result = focus.result;
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_get_capture_profile(otl_client_t* client, otl_capture_profile_t* out) {
  if (client == nullptr || !client->client || out == nullptr) return fail("invalid client", -1);
  try {
    capture_profile_to_c(client->client->get_capture_profile(), out);
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_set_capture_profile(otl_client_t* client, const otl_capture_profile_t* value,
                                   std::uint8_t* result) {
  if (client == nullptr || !client->client || value == nullptr || result == nullptr) {
    return fail("invalid arguments", -1);
  }
  try {
    *result = client->client->set_capture_profile(capture_profile_from_c(*value)).result;
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_get_position(otl_client_t* client, otl_position_t* out) {
  if (client == nullptr || !client->client || out == nullptr) return fail("invalid client", -1);
  try {
    const auto value = client->client->get_position();
    std::memset(out, 0, sizeof(*out));
    out->fix_type = value.fix_type;
    out->flags = value.flags;
    out->satellites = value.satellites;
    out->reserved = value.reserved;
    out->latitude_deg = value.latitude_deg;
    out->longitude_deg = value.longitude_deg;
    out->altitude_m = value.altitude_m;
    out->hdop = value.hdop;
    out->utc_ns = value.utc_ns;
    out->age_ms = value.age_ms;
    out->reserved2 = value.reserved2;
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_get_attitude(otl_client_t* client, otl_attitude_t* out) {
  if (client == nullptr || !client->client || out == nullptr) return fail("invalid client", -1);
  try {
    const auto value = client->client->get_attitude();
    std::memset(out, 0, sizeof(*out));
    out->q0 = value.q0;
    out->q1 = value.q1;
    out->q2 = value.q2;
    out->q3 = value.q3;
    out->roll_deg = value.roll_deg;
    out->pitch_deg = value.pitch_deg;
    out->yaw_deg = value.yaw_deg;
    out->flags = value.flags;
    for (std::size_t i = 0; i < 3; ++i) out->reserved[i] = value.reserved[i];
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_get_flight_status(otl_client_t* client, otl_flight_status_t* out) {
  if (client == nullptr || !client->client || out == nullptr) return fail("invalid client", -1);
  try {
    const auto value = client->client->get_flight_status();
    std::memset(out, 0, sizeof(*out));
    out->flight_status = value.flight_status;
    out->display_mode = value.display_mode;
    for (std::size_t i = 0; i < 2; ++i) out->reserved[i] = value.reserved[i];
    out->height_m = value.height_m;
    out->speed_mps = value.speed_mps;
    out->vertical_speed_mps = value.vertical_speed_mps;
    out->utc_ns = value.utc_ns;
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_get_time_sync_status(otl_client_t* client, otl_time_sync_status_t* out) {
  if (client == nullptr || !client->client || out == nullptr) return fail("invalid client", -1);
  try {
    const auto value = client->client->get_time_sync_status();
    std::memset(out, 0, sizeof(*out));
    out->source = value.source;
    out->pps_state = value.pps_state;
    out->flags = value.flags;
    out->last_pps_age_ms = value.last_pps_age_ms;
    out->uncertainty_ns = value.uncertainty_ns;
    out->utc_ns = value.utc_ns;
    out->reserved = value.reserved;
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_get_rgb_focus(otl_client_t* client, std::int32_t* value) {
  if (client == nullptr || !client->client || value == nullptr) return fail("invalid client", -1);
  try {
    *value = client->client->get_rgb_focus();
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_set_rgb_focus(otl_client_t* client, std::int32_t value, std::uint8_t* result) {
  if (client == nullptr || !client->client || result == nullptr) return fail("invalid client", -1);
  try {
    *result = client->client->set_rgb_focus(value).result;
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_get_rgb_ev_x10(otl_client_t* client, std::int16_t* value) {
  if (client == nullptr || !client->client || value == nullptr) return fail("invalid client", -1);
  try {
    *value = client->client->get_rgb_ev_x10();
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_set_rgb_ev_x10(otl_client_t* client, std::int16_t value, std::uint8_t* result) {
  if (client == nullptr || !client->client || result == nullptr) return fail("invalid client", -1);
  try {
    *result = client->client->set_rgb_ev_x10(value).result;
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_get_lens_focal_mm(otl_client_t* client, float* value) {
  if (client == nullptr || !client->client || value == nullptr) return fail("invalid client", -1);
  try {
    *value = client->client->get_lens_focal_mm();
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_set_lens_focal_mm(otl_client_t* client, float value, std::uint8_t* result) {
  if (client == nullptr || !client->client || result == nullptr) return fail("invalid client", -1);
  try {
    *result = client->client->set_lens_focal_mm(value).result;
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_get_storage_target(otl_client_t* client, std::uint8_t* value) {
  if (client == nullptr || !client->client || value == nullptr) return fail("invalid client", -1);
  try {
    *value = client->client->get_storage_target();
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_set_storage_target(otl_client_t* client, std::uint8_t value,
                                  std::uint8_t* result) {
  if (client == nullptr || !client->client || result == nullptr) return fail("invalid client", -1);
  try {
    *result = client->client->set_storage_target(value).result;
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_get_gimbal_state(otl_client_t* client, otl_gimbal_state_t* out) {
  if (client == nullptr || !client->client || out == nullptr) return fail("invalid client", -1);
  try {
    gimbal_state_to_c(client->client->get_gimbal_state(), out);
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_get_gimbal_limits(otl_client_t* client, otl_gimbal_limits_t* out) {
  if (client == nullptr || !client->client || out == nullptr) return fail("invalid client", -1);
  try {
    gimbal_limits_to_c(client->client->get_gimbal_limits(), out);
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_gimbal_control(otl_client_t* client, const otl_gimbal_control_t* value,
                              std::uint8_t* result) {
  if (client == nullptr || !client->client || value == nullptr || result == nullptr) {
    return fail("invalid arguments", -1);
  }
  try {
    *result = client->client->gimbal_control(gimbal_control_from_c(*value)).result;
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_gimbal_reset(otl_client_t* client, std::uint8_t mode, std::uint8_t* result) {
  if (client == nullptr || !client->client || result == nullptr) return fail("invalid client", -1);
  try {
    *result = client->client->gimbal_reset(mode).result;
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_gimbal_sweep_start(otl_client_t* client,
                                  const otl_gimbal_sweep_start_t* value,
                                  std::uint8_t* result) {
  if (client == nullptr || !client->client || value == nullptr || result == nullptr) {
    return fail("invalid arguments", -1);
  }
  try {
    *result = client->client->gimbal_sweep_start(gimbal_sweep_from_c(*value)).result;
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_gimbal_sweep_stop(otl_client_t* client, std::uint8_t* result) {
  if (client == nullptr || !client->client || result == nullptr) return fail("invalid client", -1);
  try {
    *result = client->client->gimbal_sweep_stop().result;
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_get_gimbal_sweep_status(otl_client_t* client,
                                       otl_gimbal_sweep_status_t* out) {
  if (client == nullptr || !client->client || out == nullptr) return fail("invalid client", -1);
  try {
    gimbal_sweep_status_to_c(client->client->get_gimbal_sweep_status(), out);
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_copy_session(otl_client_t* client, std::uint32_t source_session,
                            const char* destination_name, std::uint32_t confirm,
                            std::uint32_t* job_id) {
  if (client == nullptr || !client->client || destination_name == nullptr || job_id == nullptr) {
    return fail("invalid arguments", -1);
  }
  try {
    *job_id = client->client->copy_session(source_session, destination_name, confirm);
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_get_copy_progress(otl_client_t* client, std::uint32_t job_id,
                                 otl_copy_progress_t* out) {
  if (client == nullptr || !client->client || out == nullptr) return fail("invalid client", -1);
  try {
    copy_progress_to_c(client->client->get_copy_progress(job_id), out);
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_get_power_status(otl_client_t* client, otl_power_status_t* out) {
  if (client == nullptr || !client->client || out == nullptr) return fail("invalid client", -1);
  try {
    const auto value = client->client->get_power_status();
    out->input_voltage_mv = value.input_voltage_mv;
    out->input_current_ma = value.input_current_ma;
    out->board_temp_c_x10 = value.board_temp_c_x10;
    out->reserved = value.reserved;
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_get_cpu_status(otl_client_t* client, otl_cpu_status_t* out) {
  if (client == nullptr || !client->client || out == nullptr) return fail("invalid client", -1);
  try {
    const auto value = client->client->get_cpu_status();
    out->cpu_temp_c_x10 = value.cpu_temp_c_x10;
    out->cpu_freq_mhz = value.cpu_freq_mhz;
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_shutdown(otl_client_t* client, std::uint8_t mode, std::uint8_t* result) {
  if (client == nullptr || !client->client || result == nullptr) return fail("invalid client", -1);
  try {
    *result = client->client->shutdown(mode).result;
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

uint32_t otl_device_uid(uint8_t node, uint16_t device_id, uint8_t channel) {
  return otl::device::make_uid(node, device_id, channel);
}

int otl_client_get_device_count(otl_client_t* client, std::uint16_t* count) {
  if (client == nullptr || !client->client || count == nullptr) return fail("invalid client", -1);
  try {
    *count = client->client->get_device_count();
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_list_device_ids(otl_client_t* client, std::uint16_t* out, std::uint32_t capacity,
                               std::uint32_t* count) {
  if (client == nullptr || !client->client || count == nullptr) return fail("invalid client", -1);
  try {
    const auto ids = client->client->list_device_ids();
    *count = static_cast<std::uint32_t>(std::min<std::size_t>(ids.size(), capacity));
    if (ids.size() > capacity && out == nullptr && capacity != 0) {
      return fail("output buffer is null", -1);
    }
    if (*count != 0) {
      if (out == nullptr) return fail("output buffer is null", -1);
      std::memcpy(out, ids.data(), sizeof(std::uint16_t) * (*count));
    }
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_get_device_descriptor(otl_client_t* client, std::uint16_t device_id,
                                     otl_device_descriptor_t* out) {
  if (client == nullptr || !client->client || out == nullptr) return fail("invalid client", -1);
  try {
    device_descriptor_to_c(client->client->get_device_descriptor(device_id), out);
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_list_channel_ids(otl_client_t* client, std::uint16_t device_id, std::uint8_t* out,
                                std::uint32_t capacity, std::uint32_t* count) {
  if (client == nullptr || !client->client || count == nullptr) return fail("invalid client", -1);
  try {
    const auto ids = client->client->list_channel_ids(device_id);
    *count = static_cast<std::uint32_t>(std::min<std::size_t>(ids.size(), capacity));
    if (*count != 0) {
      if (out == nullptr) return fail("output buffer is null", -1);
      std::memcpy(out, ids.data(), *count);
    }
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_get_channel_descriptor(otl_client_t* client, std::uint32_t uid,
                                      otl_channel_descriptor_t* out) {
  if (client == nullptr || !client->client || out == nullptr) return fail("invalid client", -1);
  try {
    channel_descriptor_to_c(client->client->get_channel_descriptor(uid), out);
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_control_bool(otl_client_t* client, std::uint32_t uid, std::uint8_t value,
                            std::uint8_t* result) {
  if (client == nullptr || !client->client || result == nullptr) return fail("invalid client", -1);
  try {
    *result = client->client->control_bool(uid, value != 0).result;
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_control_numeric(otl_client_t* client, std::uint32_t uid, float value,
                               std::uint8_t* result) {
  if (client == nullptr || !client->client || result == nullptr) return fail("invalid client", -1);
  try {
    *result = client->client->control_numeric(uid, value).result;
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_move_angle(otl_client_t* client, std::uint32_t uid, float angle_deg,
                          float speed_dps, float accel_dps2, std::uint8_t mode,
                          std::uint8_t* result) {
  if (client == nullptr || !client->client || result == nullptr) return fail("invalid client", -1);
  try {
    *result = client->client->move_angle(uid, angle_deg, speed_dps, accel_dps2, mode).result;
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_move_travel(otl_client_t* client, std::uint32_t uid, float travel_mm,
                           float speed_mm_s, float accel_mm_s2, std::uint8_t mode,
                           std::uint8_t* result) {
  if (client == nullptr || !client->client || result == nullptr) return fail("invalid client", -1);
  try {
    *result = client->client->move_travel(uid, travel_mm, speed_mm_s, accel_mm_s2, mode).result;
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_home_motor(otl_client_t* client, std::uint32_t uid, std::uint8_t direction,
                          std::uint8_t* result) {
  if (client == nullptr || !client->client || result == nullptr) return fail("invalid client", -1);
  try {
    *result = client->client->home_motor(uid, direction).result;
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_stop_motor(otl_client_t* client, std::uint32_t uid, std::uint8_t mode,
                          std::uint8_t* result) {
  if (client == nullptr || !client->client || result == nullptr) return fail("invalid client", -1);
  try {
    *result = client->client->stop_motor(uid, mode).result;
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_get_motor_status(otl_client_t* client, std::uint32_t uid,
                                otl_motor_status_t* out) {
  if (client == nullptr || !client->client || out == nullptr) return fail("invalid client", -1);
  try {
    motor_status_to_c(client->client->get_motor_status(uid), out);
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_read_sensor_bool(otl_client_t* client, std::uint32_t uid, std::uint8_t* value) {
  if (client == nullptr || !client->client || value == nullptr) return fail("invalid client", -1);
  try {
    *value = client->client->read_sensor_bool(uid) ? 1 : 0;
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_read_sensor_numeric(otl_client_t* client, std::uint32_t uid, float* value) {
  if (client == nullptr || !client->client || value == nullptr) return fail("invalid client", -1);
  try {
    *value = client->client->read_sensor_numeric(uid);
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_read_encoder(otl_client_t* client, std::uint32_t uid, otl_encoder_t* out) {
  if (client == nullptr || !client->client || out == nullptr) return fail("invalid client", -1);
  try {
    encoder_to_c(client->client->read_encoder(uid), out);
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_get_device_status(otl_client_t* client, std::uint32_t uid,
                                 otl_device_status_t* out) {
  if (client == nullptr || !client->client || out == nullptr) return fail("invalid client", -1);
  try {
    device_status_to_c(client->client->get_device_status(uid), out);
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_start_periodic(otl_client_t* client, std::uint32_t uid,
                              const otl_periodic_start_t* value, std::uint8_t* result) {
  if (client == nullptr || !client->client || value == nullptr || result == nullptr) {
    return fail("invalid arguments", -1);
  }
  try {
    *result = client->client->start_periodic(uid, periodic_from_c(*value)).result;
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_stop_periodic(otl_client_t* client, std::uint32_t uid, std::uint8_t mode,
                             std::uint8_t* result) {
  if (client == nullptr || !client->client || result == nullptr) return fail("invalid client", -1);
  try {
    *result = client->client->stop_periodic(uid, mode).result;
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_get_periodic_status(otl_client_t* client, std::uint32_t uid,
                                   otl_periodic_status_t* out) {
  if (client == nullptr || !client->client || out == nullptr) return fail("invalid client", -1);
  try {
    periodic_status_to_c(client->client->get_periodic_status(uid), out);
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_poll_event(otl_client_t* client, otl_event_t* out, std::uint32_t timeout_ms) {
  if (client == nullptr || !client->client || out == nullptr) {
    return fail("invalid client", -1);
  }
  try {
    auto event = client->client->poll_event(static_cast<int>(timeout_ms));
    if (!event) {
      return 0;
    }
    if (event->data.size() > 256) {
      return fail("event data too large", -1);
    }
    std::memset(out, 0, sizeof(*out));
    out->seq = event->seq;
    out->code = event->code;
    out->event_class = event->event_class;
    out->src_grp = event->src_grp;
    out->src_obj = event->src_obj;
    out->data_len = static_cast<std::uint16_t>(event->data.size());
    if (!event->data.empty()) {
      std::memcpy(out->data, event->data.data(), event->data.size());
    }
    return 1;
  } catch (const std::exception& error) {
    return fail(error.what());
  }
}

otl_device_t* otl_device_new_tcp(std::uint16_t port, std::uint8_t node_id,
                                 std::uint16_t* out_port) {
  std::string error;
  auto server = otl::TcpMockServer::bind(port, node_id, &error);
  if (!server) {
    fail("TCP bind failed: " + error);
    return nullptr;
  }
  try {
    auto handle = std::make_unique<otl_device_t>();
    handle->server = std::move(server);
    if (out_port != nullptr) {
      *out_port = handle->server->local_port();
    }
    return handle.release();
  } catch (const std::exception& e) {
    fail(e.what());
    return nullptr;
  }
}

void otl_device_drop_client(otl_device_t* device) {
  if (device != nullptr && device->server) {
    device->server->drop_client();
  }
}

uint16_t otl_device_bp_port(otl_device_t* device) {
  return device != nullptr && device->server ? device->server->bp_port() : 0;
}

uint16_t otl_device_udp_port(otl_device_t* device) {
  return device != nullptr && device->server ? device->server->udp_port() : 0;
}

uint16_t otl_device_rtsp_port(otl_device_t* device) {
  return device != nullptr && device->server ? device->server->rtsp_port() : 0;
}

int otl_discover(const char* host, std::uint16_t port, std::uint32_t timeout_ms,
                 otl_discovery_t* out, std::uint32_t capacity, std::uint32_t* count) {
  if (count == nullptr) {
    fail("discovery count is null", -1);
    return -1;
  }
  *count = 0;
  if (capacity > 0 && out == nullptr) {
    fail("discovery output is null", -1);
    return -1;
  }
  std::string error;
  const std::string target = host == nullptr ? "255.255.255.255" : host;
  const auto results = otl::discover(target, port, static_cast<int>(timeout_ms), &error);
  if (!error.empty() && results.empty()) {
    fail(error, -1);
    return -1;
  }
  const std::uint32_t copied =
      capacity < results.size() ? capacity : static_cast<std::uint32_t>(results.size());
  for (std::uint32_t i = 0; i < copied; ++i) {
    const auto& result = results[i];
    out[i] = {};
    out[i].node_id = result.identity.node;
    out[i].vendor_id = result.identity.vendor;
    out[i].product_id = result.identity.product;
    out[i].serial_number = result.identity.serial;
    out[i].fw_version = result.identity.fw;
    out[i].protocol_version = result.identity.protocol;
    out[i].dictionary_revision = result.identity.dictionary_revision;
    std::strncpy(out[i].address, result.address.c_str(), sizeof(out[i].address) - 1);
    out[i].port = result.port;
  }
  *count = copied;
  return 0;
}

otl_huafei_t* otl_huafei_new(const char* host, std::uint16_t port) {
  if (host == nullptr) {
    fail("Huafei host is null", -1);
    return nullptr;
  }
  std::string error;
  auto client = otl::HuafeiClient::connect(host, port, &error);
  if (!client) {
    fail("Huafei connect failed: " + error, -1);
    return nullptr;
  }
  auto handle = std::make_unique<otl_huafei_t>();
  handle->client = std::move(client);
  return handle.release();
}

void otl_huafei_free(otl_huafei_t* client) { delete client; }

int otl_huafei_set_raw_frame_cb(otl_huafei_t* client, otl_raw_frame_cb cb, void* user) {
  if (client == nullptr || !client->client) return -1;
  client->raw_cb = cb;
  client->raw_user = user;
  otl_huafei_t* handle = client;
  client->client->set_raw_frame_hook([handle](bool tx, const std::uint8_t* data, std::size_t len) {
    if (handle->raw_cb != nullptr) {
      handle->raw_cb(handle->raw_user, tx ? 1 : 0, data, static_cast<std::uint32_t>(len));
    }
  });
  return 0;
}

static int huafei_status(bool ok, const std::string& error) {
  if (!ok) {
    fail(error.empty() ? "Huafei command failed" : error, -1);
    return -1;
  }
  return 0;
}

int otl_huafei_start(otl_huafei_t* client) {
  if (client == nullptr) return huafei_status(false, "Huafei client is null");
  std::string error;
  return huafei_status(client->client->start(&error), error);
}

int otl_huafei_stop(otl_huafei_t* client) {
  if (client == nullptr) return huafei_status(false, "Huafei client is null");
  std::string error;
  return huafei_status(client->client->stop(&error), error);
}

int otl_huafei_abort(otl_huafei_t* client) {
  if (client == nullptr) return huafei_status(false, "Huafei client is null");
  std::string error;
  return huafei_status(client->client->abort(&error), error);
}

int otl_huafei_auto_calibration(otl_huafei_t* client) {
  if (client == nullptr) return huafei_status(false, "Huafei client is null");
  std::string error;
  return huafei_status(client->client->auto_calibration(&error), error);
}

int otl_huafei_format_ssd(otl_huafei_t* client) {
  if (client == nullptr) return huafei_status(false, "Huafei client is null");
  std::string error;
  return huafei_status(client->client->format_ssd(&error), error);
}

int otl_huafei_set_flight_height(otl_huafei_t* client, std::uint32_t height) {
  if (client == nullptr) return huafei_status(false, "Huafei client is null");
  std::string error;
  return huafei_status(client->client->set_flight_height(height, &error), error);
}

int otl_huafei_set_video_type(otl_huafei_t* client, std::uint32_t type) {
  if (client == nullptr) return huafei_status(false, "Huafei client is null");
  std::string error;
  return huafei_status(client->client->set_video_type(type, &error), error);
}

int otl_huafei_get_video_type(otl_huafei_t* client, std::uint32_t* type) {
  if (client == nullptr || type == nullptr) return huafei_status(false, "invalid Huafei argument");
  std::string error;
  return huafei_status(client->client->get_video_type(type, &error), error);
}

int otl_huafei_get_need_space(otl_huafei_t* client, std::uint32_t runtime_s,
                              std::uint32_t* need_mb) {
  if (client == nullptr || need_mb == nullptr) {
    return huafei_status(false, "invalid Huafei argument");
  }
  std::string error;
  return huafei_status(client->client->get_need_space(runtime_s, need_mb, &error), error);
}

int otl_huafei_send_gps(otl_huafei_t* client, std::uint64_t utc_seconds, double longitude,
                        double latitude, float altitude, float yaw, float roll, float pitch) {
  if (client == nullptr) return huafei_status(false, "Huafei client is null");
  std::string error;
  return huafei_status(
      client->client->send_gps(utc_seconds, longitude, latitude, altitude, yaw, roll, pitch, &error),
      error);
}

int otl_huafei_send_raw(otl_huafei_t* client, std::uint8_t func, const std::uint8_t* data,
                        std::uint32_t len, std::uint8_t* out, std::uint32_t out_cap,
                        std::uint32_t* out_len) {
  if (client == nullptr) return huafei_status(false, "Huafei client is null");
  std::vector<std::uint8_t> payload;
  if (data != nullptr && len > 0) payload.assign(data, data + len);
  otl::HuafeiFrame frame;
  std::string error;
  if (!client->client->send_raw(func, payload, &frame, client->client->timeout_ms(), &error)) {
    return huafei_status(false, error);
  }
  const std::uint32_t copied =
      std::min<std::uint32_t>(static_cast<std::uint32_t>(frame.data.size()), out_cap);
  if (out != nullptr && copied > 0) std::memcpy(out, frame.data.data(), copied);
  if (out_len != nullptr) *out_len = copied;
  return 0;
}

int otl_huafei_poll_heartbeat(otl_huafei_t* client, otl_huafei_heartbeat_t* out,
                              std::uint32_t timeout_ms) {
  if (client == nullptr || out == nullptr) return huafei_status(false, "invalid Huafei argument");
  otl::HuafeiHeartbeat heartbeat;
  std::string error;
  const int result =
      client->client->poll_heartbeat(&heartbeat, static_cast<int>(timeout_ms), &error);
  if (result < 0) {
    fail(error.empty() ? "Huafei heartbeat failed" : error, -1);
    return -1;
  }
  if (result == 0) return 0;
  out->total_mb = heartbeat.total_mb;
  out->free_mb = heartbeat.free_mb;
  out->project_status = heartbeat.project_status;
  out->reserved[0] = out->reserved[1] = out->reserved[2] = 0;
  return 1;
}

int otl_huafei_reconnect(otl_huafei_t* client) {
  if (client == nullptr) return huafei_status(false, "Huafei client is null");
  std::string error;
  return huafei_status(client->client->reconnect(&error), error);
}

void otl_huafei_set_timeout(otl_huafei_t* client, std::uint32_t timeout_ms) {
  if (client != nullptr) client->client->set_timeout_ms(static_cast<int>(timeout_ms));
}

otl_huafei_mock_t* otl_huafei_mock_new(std::uint16_t port, std::uint16_t* out_port) {
  std::string error;
  auto device = otl::HuafeiMockDevice::bind(port, &error);
  if (!device) {
    fail("Huafei mock bind failed: " + error, -1);
    return nullptr;
  }
  auto handle = std::make_unique<otl_huafei_mock_t>();
  handle->port = device->local_port();
  handle->device = std::move(device);
  if (out_port != nullptr) *out_port = handle->port;
  return handle.release();
}

void otl_huafei_mock_free(otl_huafei_mock_t* device) { delete device; }

int otl_bp_read(const char* host, std::uint16_t port, std::uint32_t session_id,
                std::uint16_t file_id, std::uint64_t offset, std::uint64_t length,
                std::uint8_t* out, std::uint32_t out_cap, std::uint32_t* out_len) {
  if (host == nullptr || out_len == nullptr || (out == nullptr && out_cap != 0)) {
    return fail("invalid BP arguments", -1);
  }
  try {
    otl::BpClient client(host, port, 1);
    std::vector<std::uint8_t> data;
    std::string error;
    if (!client.read(session_id, file_id, offset, length, data, &error)) {
      return fail("BP read failed: " + error, -1);
    }
    const std::uint32_t copy =
        std::min<std::uint32_t>(static_cast<std::uint32_t>(data.size()), out_cap);
    if (copy != 0 && out == nullptr) return fail("BP output buffer is null", -1);
    if (copy != 0) std::memcpy(out, data.data(), copy);
    *out_len = copy;
    return 0;
  } catch (const std::exception& e) {
    return fail(e.what(), -1);
  }
}

void otl_device_set_silent_once(otl_device_t* device, int silent) {
  if (device != nullptr && device->server) {
    device->server->set_silent_once(silent != 0);
  }
}

int otl_device_set_identity_strings(otl_device_t* device, const char* vendor,
                                     const char* product, const char* serial) {
  if (device == nullptr || !device->server) return fail("invalid device", -1);
  try {
    device->server->set_identity_strings(vendor == nullptr ? "" : vendor,
                                         product == nullptr ? "" : product,
                                         serial == nullptr ? "" : serial);
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

void otl_device_free(otl_device_t* device) {
  if (device == nullptr) {
    return;
  }
  device->server.reset();
  delete device;
}

int otl_client_list_sessions(otl_client_t* client, otl_session_entry_t* out,
                             std::uint32_t capacity, std::uint32_t* count) {
  if (client == nullptr || !client->client || count == nullptr) return fail("invalid client", -1);
  try {
    const auto entries = client->client->list_sessions();
    *count = static_cast<std::uint32_t>(std::min<std::size_t>(entries.size(), capacity));
    if (*count != 0) {
      if (out == nullptr) return fail("output buffer is null", -1);
      for (std::uint32_t i = 0; i < *count; ++i) {
        out[i].session_id = entries[i].session_id;
        out[i].state = entries[i].state;
        out[i].task_id = entries[i].task_id;
        out[i].created_utc_ns = entries[i].created_utc_ns;
      }
    }
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_describe_session(otl_client_t* client, std::uint32_t session_id,
                                otl_session_entry_t* out) {
  if (client == nullptr || !client->client || out == nullptr) return fail("invalid client", -1);
  try {
    const auto entry = client->client->describe_session(session_id);
    out->session_id = entry.session_id;
    out->state = entry.state;
    out->task_id = entry.task_id;
    out->created_utc_ns = entry.created_utc_ns;
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_list_files(otl_client_t* client, std::uint32_t session_id,
                          otl_file_entry_t* out, std::uint32_t capacity, std::uint32_t* count) {
  if (client == nullptr || !client->client || count == nullptr) return fail("invalid client", -1);
  try {
    const auto entries = client->client->list_files(session_id);
    *count = static_cast<std::uint32_t>(std::min<std::size_t>(entries.size(), capacity));
    if (*count != 0) {
      if (out == nullptr) return fail("output buffer is null", -1);
      for (std::uint32_t i = 0; i < *count; ++i) {
        out[i].file_id = entries[i].file_id;
        out[i].kind = entries[i].kind;
        out[i].flags = entries[i].flags;
        out[i].size = entries[i].size;
        out[i].crc32c = entries[i].crc32c;
        const std::size_t n = std::min<std::size_t>(entries[i].name.size(), 64);
        out[i].name_len = static_cast<std::uint8_t>(n);
        std::memset(out[i].name, 0, sizeof(out[i].name));
        if (n != 0) std::memcpy(out[i].name, entries[i].name.data(), n);
      }
    }
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_read_file(otl_client_t* client, std::uint32_t session_id, std::uint16_t file_id,
                         std::uint64_t offset, std::uint32_t length, std::uint8_t* out,
                         std::uint32_t out_cap, std::uint32_t* out_len) {
  if (client == nullptr || !client->client || out_len == nullptr) {
    return fail("invalid client", -1);
  }
  try {
    const auto data = client->client->read_file(session_id, file_id, offset, length);
    if (data.size() > out_cap) return fail("output buffer too small", -1);
    if (!data.empty()) {
      if (out == nullptr) return fail("output buffer is null", -1);
      std::memcpy(out, data.data(), data.size());
    }
    *out_len = static_cast<std::uint32_t>(data.size());
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_list_preview_sources(otl_client_t* client, otl_preview_source_t* out,
                                    std::uint32_t capacity, std::uint32_t* count) {
  if (client == nullptr || !client->client || count == nullptr) return fail("invalid client", -1);
  try {
    const auto entries = client->client->get_preview_sources();
    *count = static_cast<std::uint32_t>(std::min<std::size_t>(entries.size(), capacity));
    if (*count != 0) {
      if (out == nullptr) return fail("output buffer is null", -1);
      for (std::uint32_t i = 0; i < *count; ++i) {
        out[i].source = entries[i].source;
        out[i].state = entries[i].state;
        const std::size_t n = std::min<std::size_t>(entries[i].name.size(), 32);
        out[i].name_len = static_cast<std::uint8_t>(n);
        std::memset(out[i].name, 0, sizeof(out[i].name));
        if (n != 0) std::memcpy(out[i].name, entries[i].name.data(), n);
      }
    }
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_get_preview_state(otl_client_t* client, otl_preview_state_t* out) {
  if (client == nullptr || !client->client || out == nullptr) return fail("invalid client", -1);
  try {
    const auto state = client->client->get_preview_state();
    out->stream_id = state.stream_id;
    out->state = state.state;
    out->source = state.source;
    out->fps_x10 = state.fps_x10;
    out->last_frame_age_ms = state.last_frame_age_ms;
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_list_preview_profiles(otl_client_t* client, otl_preview_profile_t* out,
                                     std::uint32_t capacity, std::uint32_t* count) {
  if (client == nullptr || !client->client || count == nullptr) return fail("invalid client", -1);
  try {
    const auto entries = client->client->get_preview_profiles();
    *count = static_cast<std::uint32_t>(std::min<std::size_t>(entries.size(), capacity));
    if (*count != 0) {
      if (out == nullptr) return fail("output buffer is null", -1);
      for (std::uint32_t i = 0; i < *count; ++i) {
        out[i].profile_id = entries[i].profile_id;
        out[i].codec = entries[i].codec;
        out[i].width = entries[i].width;
        out[i].height = entries[i].height;
        out[i].fps_x10 = entries[i].fps_x10;
        out[i].bitrate_kbps = entries[i].bitrate_kbps;
      }
    }
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}
int otl_client_get_dictionary(otl_client_t* client, otl_descriptor_t* out, std::uint32_t capacity,
                              otl_dictionary_info_t* info) {
  if (client == nullptr || !client->client || info == nullptr) return fail("invalid client", -1);
  try {
    const auto dictionary = client->client->get_dictionary();
    info->count = dictionary.count;
    info->revision = dictionary.revision;
    info->crc32c = dictionary.crc32c;
    info->crc_valid = dictionary.crc_valid ? 1 : 0;
    const std::uint32_t copied = static_cast<std::uint32_t>(
        std::min<std::size_t>(dictionary.descriptors.size(), capacity));
    if (copied != 0) {
      if (out == nullptr) return fail("output buffer is null", -1);
      for (std::uint32_t i = 0; i < copied; ++i) {
        const auto& d = dictionary.descriptors[i];
        out[i].addr = d.addr;
        out[i].sub = d.sub;
        out[i].type = d.type;
        out[i].access = d.access;
        out[i].apply = d.apply;
        out[i].unit = d.unit;
        out[i].flags = d.flags;
        out[i].min_value = d.min_value;
        out[i].max_value = d.max_value;
        out[i].default_value = d.default_value;
      }
    }
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}

int otl_client_get_descriptor(otl_client_t* client, std::uint16_t addr, std::uint8_t sub,
                              otl_descriptor_t* out) {
  if (client == nullptr || !client->client || out == nullptr) return fail("invalid client", -1);
  try {
    const auto d = client->client->get_descriptor(addr, sub);
    out->addr = d.addr;
    out->sub = d.sub;
    out->type = d.type;
    out->access = d.access;
    out->apply = d.apply;
    out->unit = d.unit;
    out->flags = d.flags;
    out->min_value = d.min_value;
    out->max_value = d.max_value;
    out->default_value = d.default_value;
    return 0;
  } catch (const std::exception& error) {
    return fail(error.what(), -1);
  }
}
}  // extern "C"
