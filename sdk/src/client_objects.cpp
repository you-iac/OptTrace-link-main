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

template <typename T>
T decode_or_throw(const Response& response, const char* what) {
  T value;
  if (!objects::decode(response.data, value)) {
    throw std::runtime_error(std::string(what) + " malformed");
  }
  return value;
}

std::vector<std::uint8_t> u32_bytes(std::uint32_t value) {
  return {static_cast<std::uint8_t>(value & 0xFF),
          static_cast<std::uint8_t>((value >> 8) & 0xFF),
          static_cast<std::uint8_t>((value >> 16) & 0xFF),
          static_cast<std::uint8_t>((value >> 24) & 0xFF)};
}

void append_u16(std::vector<std::uint8_t>& out, std::uint16_t value) {
  out.push_back(static_cast<std::uint8_t>(value & 0xFF));
  out.push_back(static_cast<std::uint8_t>((value >> 8) & 0xFF));
}

std::uint16_t read_u16_data(const std::vector<std::uint8_t>& data, std::size_t offset) {
  return static_cast<std::uint16_t>(data[offset]) |
         static_cast<std::uint16_t>(data[offset + 1] << 8);
}

std::uint32_t read_u32_data(const std::vector<std::uint8_t>& data, std::size_t offset) {
  return static_cast<std::uint32_t>(data[offset]) |
         (static_cast<std::uint32_t>(data[offset + 1]) << 8) |
         (static_cast<std::uint32_t>(data[offset + 2]) << 16) |
         (static_cast<std::uint32_t>(data[offset + 3]) << 24);
}

float read_f32_data(const std::vector<std::uint8_t>& data, std::size_t offset) {
  const std::uint32_t bits = read_u32_data(data, offset);
  float value = 0.0f;
  std::memcpy(&value, &bits, sizeof(value));
  return value;
}

std::vector<std::uint8_t> f32_bytes(float value) {
  std::uint32_t bits = 0;
  std::memcpy(&bits, &value, sizeof(bits));
  return u32_bytes(bits);
}

std::string string_from_response(const Response& response, std::size_t max_len,
                                 const char* what) {
  if (response.data.size() > max_len) {
    throw std::runtime_error(std::string(what) + " too long");
  }
  return std::string(response.data.begin(), response.data.end());
}

}  // namespace

std::string Client::get_device_alias(int timeout_ms) {
  return string_from_response(require_ok(read(0x0, 0x20, 0, timeout_ms), "alias"), 64,
                              "alias");
}

Response Client::set_device_alias(const std::string& alias, int timeout_ms) {
  if (alias.size() > 64) {
    throw std::invalid_argument("alias exceeds 64 bytes");
  }
  const std::vector<std::uint8_t> data(alias.begin(), alias.end());
  return write(0x0, 0x20, 0, data, timeout_ms);
}

std::string Client::get_mount_path(int timeout_ms) {
  return string_from_response(require_ok(read(0x0, 0x21, 0, timeout_ms), "mount_path"), 128,
                              "mount_path");
}

std::uint32_t Client::get_line_period_us(int timeout_ms) {
  const Response response = require_ok(read(0x2, 0x02, 0, timeout_ms), "line_period");
  if (response.data.size() < 4) throw std::runtime_error("line_period malformed");
  return static_cast<std::uint32_t>(response.data[0]) |
         (static_cast<std::uint32_t>(response.data[1]) << 8) |
         (static_cast<std::uint32_t>(response.data[2]) << 16) |
         (static_cast<std::uint32_t>(response.data[3]) << 24);
}

Response Client::set_line_period_us(std::uint32_t value, int timeout_ms) {
  return write(0x2, 0x02, 0, u32_bytes(value), timeout_ms);
}

std::uint32_t Client::get_frame_rate_x100(int timeout_ms) {
  const Response response = require_ok(read(0x2, 0x0F, 0, timeout_ms), "frame_rate");
  if (response.data.size() < 4) throw std::runtime_error("frame_rate malformed");
  return static_cast<std::uint32_t>(response.data[0]) |
         (static_cast<std::uint32_t>(response.data[1]) << 8) |
         (static_cast<std::uint32_t>(response.data[2]) << 16) |
         (static_cast<std::uint32_t>(response.data[3]) << 24);
}

Response Client::set_frame_rate_x100(std::uint32_t value, int timeout_ms) {
  return write(0x2, 0x0F, 0, u32_bytes(value), timeout_ms);
}

std::uint8_t Client::get_timing_mode(int timeout_ms) {
  const Response response = require_ok(read(0x2, 0x13, 0, timeout_ms), "timing_mode");
  if (response.data.empty()) throw std::runtime_error("timing_mode malformed");
  return response.data[0];
}

Response Client::set_timing_mode(std::uint8_t value, int timeout_ms) {
  return write(0x2, 0x13, 0, {value}, timeout_ms);
}

objects::AutoExposure Client::get_auto_exposure(int timeout_ms) {
  return decode_or_throw<objects::AutoExposure>(
      require_ok(read(0x2, 0x10, 0, timeout_ms), "auto_exposure"), "auto_exposure");
}

Response Client::set_auto_exposure(const objects::AutoExposure& value, int timeout_ms) {
  return write(0x2, 0x10, 0, objects::encode(value), timeout_ms);
}

objects::AutoExposureState Client::get_auto_exposure_state(int timeout_ms) {
  return decode_or_throw<objects::AutoExposureState>(
      require_ok(read(0x2, 0x11, 0, timeout_ms), "auto_exposure_state"),
      "auto_exposure_state");
}

Response Client::auto_exposure_once(std::uint16_t timeout_ms, int rpc_timeout_ms) {
  std::vector<std::uint8_t> args;
  append_u16(args, timeout_ms);
  return action(0x2, 0x12, 0, args, rpc_timeout_ms);
}

objects::FocusResult Client::autofocus(std::uint8_t mode, const objects::Roi& roi,
                                   std::uint16_t timeout_ms, int rpc_timeout_ms) {
  std::vector<std::uint8_t> args;
  args.reserve(11);
  args.push_back(mode);
  append_u16(args, roi.x0);
  append_u16(args, roi.y0);
  append_u16(args, roi.width);
  append_u16(args, roi.height);
  append_u16(args, timeout_ms);
  const Response response = action(0x2, 0x0B, 0, args, rpc_timeout_ms);
  if (response.result == kResultAccepted || response.result == kResultOk) {
    objects::FocusResult result;
    if (!response.data.empty()) {
      if (!objects::decode(response.data, result)) {
        throw std::runtime_error("autofocus response malformed");
      }
    } else {
      result.result = response.result;
    }
    return result;
  }
  throw std::runtime_error("autofocus rejected: result=" +
                           std::to_string(response.result));
}

objects::OpticsConfig Client::get_optics_config(int timeout_ms) {
  return decode_or_throw<objects::OpticsConfig>(
      require_ok(read(0x2, 0x20, 0, timeout_ms), "optics_config"), "optics_config");
}

Response Client::set_optics_config(const objects::OpticsConfig& value, int timeout_ms) {
  return write(0x2, 0x20, 0, objects::encode(value), timeout_ms);
}

objects::Binning Client::get_binning(int timeout_ms) {
  return decode_or_throw<objects::Binning>(
      require_ok(read(0x2, 0x04, 0, timeout_ms), "binning"), "binning");
}

Response Client::set_binning(const objects::Binning& value, int timeout_ms) {
  return write(0x2, 0x04, 0, objects::encode(value), timeout_ms);
}

std::uint8_t Client::get_trigger_mode(int timeout_ms) {
  const Response r = require_ok(read(0x2, 0x07, 0, timeout_ms), "trigger_mode");
  if (r.data.empty()) throw std::runtime_error("trigger_mode malformed");
  return r.data[0];
}

Response Client::set_trigger_mode(std::uint8_t value, int timeout_ms) {
  return write(0x2, 0x07, 0, {value}, timeout_ms);
}

std::uint8_t Client::get_output_mode(int timeout_ms) {
  const Response r = require_ok(read(0x2, 0x08, 0, timeout_ms), "output_mode");
  if (r.data.empty()) throw std::runtime_error("output_mode malformed");
  return r.data[0];
}

Response Client::set_output_mode(std::uint8_t value, int timeout_ms) {
  return write(0x2, 0x08, 0, {value}, timeout_ms);
}

float Client::get_altitude_reference(int timeout_ms) {
  const Response r = require_ok(read(0x6, 0x04, 0, timeout_ms), "altitude_reference");
  if (r.data.size() < 4) throw std::runtime_error("altitude_reference malformed");
  std::uint32_t bits = static_cast<std::uint32_t>(r.data[0]) |
                       (static_cast<std::uint32_t>(r.data[1]) << 8) |
                       (static_cast<std::uint32_t>(r.data[2]) << 16) |
                       (static_cast<std::uint32_t>(r.data[3]) << 24);
  float value = 0.0f;
  std::memcpy(&value, &bits, sizeof(value));
  return value;
}

Response Client::set_altitude_reference(float value, int timeout_ms) {
  std::uint32_t bits = 0;
  std::memcpy(&bits, &value, sizeof(bits));
  return write(0x6, 0x04, 0, u32_bytes(bits), timeout_ms);
}

std::uint8_t Client::get_log_level(int timeout_ms) {
  const Response r = require_ok(read(0x0A, 0x01, 0, timeout_ms), "log_level");
  if (r.data.empty()) throw std::runtime_error("log_level malformed");
  return r.data[0];
}

Response Client::set_log_level(std::uint8_t value, int timeout_ms) {
  return write(0x0A, 0x01, 0, {value}, timeout_ms);
}

std::string Client::get_sensor_serial(int timeout_ms) {
  const Response r = require_ok(read(0x0, 0x32, 0, timeout_ms), "sensor_serial");
  return std::string(r.data.begin(), r.data.end());
}

std::uint16_t Client::get_device_type(int timeout_ms) {
  const Response r = require_ok(read(0x0, 0x02, 0, timeout_ms), "device_type");
  if (r.data.size() < 2) throw std::runtime_error("device_type malformed");
  return read_u16_data(r.data, 0);
}

std::uint32_t Client::get_uptime_ms(int timeout_ms) {
  const Response r = require_ok(read(0x0, 0x04, 0, timeout_ms), "uptime");
  if (r.data.size() < 4) throw std::runtime_error("uptime malformed");
  return static_cast<std::uint32_t>(r.data[0]) |
         (static_cast<std::uint32_t>(r.data[1]) << 8) |
         (static_cast<std::uint32_t>(r.data[2]) << 16) |
         (static_cast<std::uint32_t>(r.data[3]) << 24);
}

std::uint16_t Client::get_hardware_version(int timeout_ms) {
  const Response r = require_ok(read(0x0, 0x13, 0, timeout_ms), "hardware_version");
  if (r.data.size() < 2) throw std::runtime_error("hardware_version malformed");
  return read_u16_data(r.data, 0);
}

std::uint32_t Client::get_capabilities_hash(int timeout_ms) {
  const Response r = require_ok(read(0x0, 0x19, 0, timeout_ms), "capabilities_hash");
  if (r.data.size() < 4) throw std::runtime_error("capabilities_hash malformed");
  return static_cast<std::uint32_t>(r.data[0]) |
         (static_cast<std::uint32_t>(r.data[1]) << 8) |
         (static_cast<std::uint32_t>(r.data[2]) << 16) |
         (static_cast<std::uint32_t>(r.data[3]) << 24);
}

std::uint8_t Client::get_conformance_level(int timeout_ms) {
  const Response r = require_ok(read(0x1, 0x02, 0, timeout_ms), "conformance_level");
  if (r.data.empty()) throw std::runtime_error("conformance_level malformed");
  return r.data[0];
}

std::uint8_t Client::get_storage_health(int timeout_ms) {
  const Response r = require_ok(read(0x5, 0x03, 0, timeout_ms), "storage_health");
  if (r.data.empty()) throw std::runtime_error("storage_health malformed");
  return r.data[0];
}

objects::ErrorRecord Client::get_error_last(int timeout_ms) {
  return decode_or_throw<objects::ErrorRecord>(
      require_ok(read(0x4, 0x03, 0, timeout_ms), "error_last"), "error_last");
}

objects::CaptureProfile Client::get_capture_profile(int timeout_ms) {
  return decode_or_throw<objects::CaptureProfile>(
      require_ok(read(0x3, 0x12, 0, timeout_ms), "capture_profile"), "capture_profile");
}

Response Client::set_capture_profile(const objects::CaptureProfile& value, int timeout_ms) {
  return write(0x3, 0x12, 0, objects::encode(value), timeout_ms);
}

objects::Position Client::get_position(int timeout_ms) {
  return decode_or_throw<objects::Position>(
      require_ok(read(0x6, 0x07, 0, timeout_ms), "position"), "position");
}

objects::Attitude Client::get_attitude(int timeout_ms) {
  return decode_or_throw<objects::Attitude>(
      require_ok(read(0x6, 0x08, 0, timeout_ms), "attitude"), "attitude");
}

objects::FlightStatus Client::get_flight_status(int timeout_ms) {
  return decode_or_throw<objects::FlightStatus>(
      require_ok(read(0x6, 0x09, 0, timeout_ms), "flight_status"), "flight_status");
}

objects::TimeSyncStatus Client::get_time_sync_status(int timeout_ms) {
  return decode_or_throw<objects::TimeSyncStatus>(
      require_ok(read(0x6, 0x0A, 0, timeout_ms), "time_sync_status"), "time_sync_status");
}

std::int32_t Client::get_rgb_focus(int timeout_ms) {
  const Response response = require_ok(read(0x2, 0x0C, 0, timeout_ms), "rgb_focus");
  if (response.data.size() < 4) throw std::runtime_error("rgb_focus malformed");
  return static_cast<std::int32_t>(read_u32_data(response.data, 0));
}

Response Client::set_rgb_focus(std::int32_t value, int timeout_ms) {
  return write(0x2, 0x0C, 0, u32_bytes(static_cast<std::uint32_t>(value)), timeout_ms);
}

std::int16_t Client::get_rgb_ev_x10(int timeout_ms) {
  const Response response = require_ok(read(0x2, 0x0D, 0, timeout_ms), "rgb_ev");
  if (response.data.size() < 2) throw std::runtime_error("rgb_ev malformed");
  return static_cast<std::int16_t>(read_u16_data(response.data, 0));
}

Response Client::set_rgb_ev_x10(std::int16_t value, int timeout_ms) {
  std::vector<std::uint8_t> data;
  append_u16(data, static_cast<std::uint16_t>(value));
  return write(0x2, 0x0D, 0, data, timeout_ms);
}

float Client::get_lens_focal_mm(int timeout_ms) {
  const Response response = require_ok(read(0x2, 0x0E, 0, timeout_ms), "lens_focal");
  if (response.data.size() < 4) throw std::runtime_error("lens_focal malformed");
  return read_f32_data(response.data, 0);
}

Response Client::set_lens_focal_mm(float value, int timeout_ms) {
  return write(0x2, 0x0E, 0, f32_bytes(value), timeout_ms);
}

std::uint8_t Client::get_storage_target(int timeout_ms) {
  const Response response = require_ok(read(0x5, 0x08, 0, timeout_ms), "storage_target");
  if (response.data.empty()) throw std::runtime_error("storage_target malformed");
  return response.data[0];
}

Response Client::set_storage_target(std::uint8_t value, int timeout_ms) {
  return write(0x5, 0x08, 0, {value}, timeout_ms);
}

objects::GimbalState Client::get_gimbal_state(int timeout_ms) {
  return decode_or_throw<objects::GimbalState>(
      require_ok(read(0x9, 0x01, 0, timeout_ms), "gimbal_state"), "gimbal_state");
}

objects::GimbalLimits Client::get_gimbal_limits(int timeout_ms) {
  return decode_or_throw<objects::GimbalLimits>(
      require_ok(read(0x9, 0x02, 0, timeout_ms), "gimbal_limits"), "gimbal_limits");
}

Response Client::gimbal_control(const objects::GimbalControl& value, int timeout_ms) {
  return action(0x9, 0x10, 0, objects::encode(value), timeout_ms);
}

Response Client::gimbal_reset(std::uint8_t mode, int timeout_ms) {
  return action(0x9, 0x11, 0, {mode}, timeout_ms);
}

Response Client::gimbal_sweep_start(const objects::GimbalSweepStart& value, int timeout_ms) {
  return action(0x9, 0x12, 0, objects::encode(value), timeout_ms);
}

Response Client::gimbal_sweep_stop(int timeout_ms) {
  return action(0x9, 0x13, 0, {}, timeout_ms);
}

objects::GimbalSweepStatus Client::get_gimbal_sweep_status(int timeout_ms) {
  return decode_or_throw<objects::GimbalSweepStatus>(
      require_ok(read(0x9, 0x14, 0, timeout_ms), "gimbal_sweep_status"),
      "gimbal_sweep_status");
}

std::uint32_t Client::copy_session(std::uint32_t source_session,
                                   const std::string& destination_name,
                                   std::uint32_t confirm, int timeout_ms) {
  if (destination_name.size() > 64) {
    throw std::invalid_argument("destination name exceeds 64 bytes");
  }
  std::vector<std::uint8_t> args;
  args.reserve(9 + destination_name.size());
  const auto source_bytes = u32_bytes(source_session);
  const auto confirm_bytes = u32_bytes(confirm);
  args.insert(args.end(), source_bytes.begin(), source_bytes.end());
  args.push_back(static_cast<std::uint8_t>(destination_name.size()));
  args.insert(args.end(), destination_name.begin(), destination_name.end());
  args.insert(args.end(), confirm_bytes.begin(), confirm_bytes.end());
  const Response response = action(0x8, 0x10, 0, args, timeout_ms);
  if (response.result != kResultAccepted && response.result != kResultOk) {
    throw std::runtime_error("copy_session rejected: result=" +
                             std::to_string(response.result));
  }
  if (response.data.size() < 4) throw std::runtime_error("copy_session malformed");
  return read_u32_data(response.data, 0);
}

objects::CopyProgress Client::get_copy_progress(std::uint32_t job_id, int timeout_ms) {
  const Response response = request(kSvcRead, 0x8, 0x11, 0, u32_bytes(job_id), 3, timeout_ms);
  return decode_or_throw<objects::CopyProgress>(require_ok(response, "copy_progress"),
                                                 "copy_progress");
}

objects::PowerStatus Client::get_power_status(int timeout_ms) {
  objects::PowerStatus status;
  const Response voltage = require_ok(read(0xA, 0x04, 0, timeout_ms), "input_voltage");
  const Response current = require_ok(read(0xA, 0x05, 0, timeout_ms), "input_current");
  const Response temp = require_ok(read(0xA, 0x06, 0, timeout_ms), "board_temp");
  if (voltage.data.size() < 4 || current.data.size() < 4 || temp.data.size() < 2) {
    throw std::runtime_error("power status malformed");
  }
  status.input_voltage_mv = read_u32_data(voltage.data, 0);
  status.input_current_ma = read_u32_data(current.data, 0);
  status.board_temp_c_x10 = static_cast<std::int16_t>(read_u16_data(temp.data, 0));
  return status;
}

objects::CpuStatus Client::get_cpu_status(int timeout_ms) {
  objects::CpuStatus status;
  const Response temp = require_ok(read(0xA, 0x07, 0, timeout_ms), "cpu_temp");
  const Response freq = require_ok(read(0xA, 0x08, 0, timeout_ms), "cpu_freq");
  if (temp.data.size() < 2 || freq.data.size() < 2) {
    throw std::runtime_error("cpu status malformed");
  }
  status.cpu_temp_c_x10 = static_cast<std::int16_t>(read_u16_data(temp.data, 0));
  status.cpu_freq_mhz = read_u16_data(freq.data, 0);
  return status;
}

Response Client::shutdown(std::uint8_t mode, int timeout_ms) {
  return action(0xA, 0x09, 0, {mode}, timeout_ms);
}

std::vector<objects::SessionEntry> Client::list_sessions(int timeout_ms) {
  const Response response = require_ok(read(0x08, 0x01, 0, timeout_ms), "sessions");
  std::vector<objects::SessionEntry> entries;
  if (!objects::decode_sessions(response.data, &entries)) {
    throw std::runtime_error("sessions malformed");
  }
  return entries;
}

objects::SessionEntry Client::describe_session(std::uint32_t session_id, int timeout_ms) {
  const Response response =
      require_ok(read(0x08, 0x02, 0, u32_bytes(session_id), timeout_ms), "session_describe");
  objects::SessionEntry entry;
  if (!objects::decode(response.data, entry)) {
    throw std::runtime_error("session_describe malformed");
  }
  return entry;
}

std::vector<objects::FileEntry> Client::list_files(std::uint32_t session_id, int timeout_ms) {
  const Response response =
      require_ok(read(0x08, 0x03, 0, u32_bytes(session_id), timeout_ms), "file_list");
  std::vector<objects::FileEntry> entries;
  if (!objects::decode_files(response.data, &entries)) {
    throw std::runtime_error("file_list malformed");
  }
  return entries;
}

std::vector<std::uint8_t> Client::read_file(std::uint32_t session_id, std::uint16_t file_id,
                                            std::uint64_t offset, std::uint32_t length,
                                            int timeout_ms) {
  std::vector<std::uint8_t> args = u32_bytes(session_id);
  append_u16(args, file_id);
  for (int i = 0; i < 8; ++i) {
    args.push_back(static_cast<std::uint8_t>((offset >> (8 * i)) & 0xFF));
  }
  for (int i = 0; i < 4; ++i) {
    args.push_back(static_cast<std::uint8_t>((length >> (8 * i)) & 0xFF));
  }
  return require_ok(read(0x08, 0x04, 0, args, timeout_ms), "file_read").data;
}

std::vector<objects::PreviewSource> Client::get_preview_sources(int timeout_ms) {
  const Response response = require_ok(read(0x07, 0x01, 0, timeout_ms), "preview_sources");
  std::vector<objects::PreviewSource> entries;
  if (!objects::decode_preview_sources(response.data, &entries)) {
    throw std::runtime_error("preview_sources malformed");
  }
  return entries;
}

objects::PreviewState Client::get_preview_state(int timeout_ms) {
  const Response response = require_ok(read(0x07, 0x03, 0, timeout_ms), "preview_state");
  objects::PreviewState state;
  if (!objects::decode(response.data, state)) {
    throw std::runtime_error("preview_state malformed");
  }
  return state;
}

std::vector<objects::PreviewProfile> Client::get_preview_profiles(int timeout_ms) {
  const Response response = require_ok(read(0x07, 0x04, 0, timeout_ms), "preview_profiles");
  std::vector<objects::PreviewProfile> entries;
  if (!objects::decode_preview_profiles(response.data, &entries)) {
    throw std::runtime_error("preview_profiles malformed");
  }
  return entries;
}


objects::Dictionary Client::get_dictionary(int timeout_ms) {
  const Response response = require_ok(read(0x01, 0x04, 0, timeout_ms), "dictionary");
  objects::Dictionary dictionary;
  if (!objects::decode_dictionary(response.data, &dictionary)) {
    throw std::runtime_error("dictionary malformed");
  }
  return dictionary;
}

objects::Descriptor Client::get_descriptor(std::uint16_t addr, std::uint8_t sub, int timeout_ms) {
  const std::vector<std::uint8_t> args = {
      static_cast<std::uint8_t>(addr & 0xFF), static_cast<std::uint8_t>((addr >> 8) & 0xFF), sub};
  const Response response = require_ok(read(0x01, 0x05, 0, args, timeout_ms), "descriptor");
  objects::Descriptor descriptor;
  if (!objects::decode(response.data, descriptor)) {
    throw std::runtime_error("descriptor malformed");
  }
  return descriptor;
}}  // namespace otl
