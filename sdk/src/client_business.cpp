#include "otl/client.hpp"

#include <stdexcept>

namespace otl {
namespace {

std::uint32_t read_u32(const std::vector<std::uint8_t>& data, std::size_t offset) {
  return static_cast<std::uint32_t>(data[offset]) |
         (static_cast<std::uint32_t>(data[offset + 1]) << 8) |
         (static_cast<std::uint32_t>(data[offset + 2]) << 16) |
         (static_cast<std::uint32_t>(data[offset + 3]) << 24);
}

std::uint64_t read_u64(const std::vector<std::uint8_t>& data, std::size_t offset) {
  std::uint64_t value = 0;
  for (int i = 0; i < 8; ++i) {
    value |= static_cast<std::uint64_t>(data[offset + i]) << (8 * i);
  }
  return value;
}

std::vector<std::uint8_t> u64_bytes(std::uint64_t value) {
  std::vector<std::uint8_t> out;
  out.reserve(8);
  for (int i = 0; i < 8; ++i) {
    out.push_back(static_cast<std::uint8_t>((value >> (8 * i)) & 0xFF));
  }
  return out;
}

std::string trim_trailing_nul(std::vector<std::uint8_t> data) {
  while (!data.empty() && data.back() == 0) data.pop_back();
  return std::string(data.begin(), data.end());
}

std::vector<std::uint8_t> u32_bytes(std::uint32_t value) {
  return {static_cast<std::uint8_t>(value & 0xFF),
          static_cast<std::uint8_t>((value >> 8) & 0xFF),
          static_cast<std::uint8_t>((value >> 16) & 0xFF),
          static_cast<std::uint8_t>((value >> 24) & 0xFF)};
}

Response require_ok(Response response, const char* what) {
  if (response.result != kResultOk) {
    throw std::runtime_error(std::string(what) + " rejected: result=" +
                             std::to_string(response.result));
  }
  return response;
}

}  // namespace

std::uint32_t Client::get_exposure_us(int timeout_ms) {
  const Response response = require_ok(read(0x2, 0x01, 0, timeout_ms), "exposure");
  if (response.data.size() < 4) throw std::runtime_error("exposure malformed");
  return read_u32(response.data, 0);
}

Response Client::set_exposure_us(std::uint32_t exposure_us, int timeout_ms) {
  return write(0x2, 0x01, 0, u32_bytes(exposure_us), timeout_ms);
}

std::uint8_t Client::get_device_state(int timeout_ms) {
  const Response response = require_ok(read(0x0, 0x03, 0, timeout_ms), "device_state");
  if (response.data.empty()) throw std::runtime_error("device_state malformed");
  return response.data[0];
}

StartResult Client::start_acquisition(std::uint8_t mode, const std::string& name,
                                     int timeout_ms) {
  if (name.size() > 255) throw std::invalid_argument("acquisition name too long");
  std::vector<std::uint8_t> args;
  args.reserve(2 + name.size());
  args.push_back(mode);
  args.push_back(static_cast<std::uint8_t>(name.size()));
  args.insert(args.end(), name.begin(), name.end());
  const Response response = action(0x3, 0x01, 0, args, timeout_ms);
  if (response.result != kResultAccepted && response.result != kResultOk) {
    throw std::runtime_error("start_acquisition rejected: result=" +
                             std::to_string(response.result));
  }
  if (response.data.size() < 12) throw std::runtime_error("start_acquisition malformed");
  StartResult result;
  result.task_id = read_u32(response.data, 0);
  result.session_id = read_u32(response.data, 4);
  result.params_hash = read_u32(response.data, 8);
  return result;
}

Response Client::stop_acquisition(std::uint8_t mode, int timeout_ms) {
  return action(0x3, 0x02, 0, {mode}, timeout_ms);
}

Response Client::abort_acquisition(std::uint8_t reason, int timeout_ms) {
  return action(0x3, 0x03, 0, {reason}, timeout_ms);
}

Response Client::trigger(std::uint8_t count, int timeout_ms) {
  return action(0x3, 0x06, 0, {count}, timeout_ms);
}

std::uint8_t Client::get_cp_link_select(int timeout_ms) {
  const Response response = require_ok(read(0x0, 0x1A, 0, timeout_ms), "cp_link_select");
  if (response.data.empty()) throw std::runtime_error("cp_link_select malformed");
  return response.data[0];
}

Response Client::set_cp_link_select(std::uint8_t value, int timeout_ms) {
  return write(0x0, 0x1A, 0, {value}, timeout_ms);
}

std::string Client::get_serial_port(int timeout_ms) {
  const Response response = require_ok(read(0x0, 0x1B, 0, timeout_ms), "serial_port");
  if (response.data.size() > 128) throw std::runtime_error("serial_port too long");
  return std::string(response.data.begin(), response.data.end());
}

Response Client::set_serial_port(const std::string& port, int timeout_ms) {
  if (port.size() > 128) throw std::invalid_argument("serial port exceeds 128 bytes");
  const std::vector<std::uint8_t> data(port.begin(), port.end());
  return write(0x0, 0x1B, 0, data, timeout_ms);
}

std::uint32_t Client::get_serial_baud(int timeout_ms) {
  const Response response = require_ok(read(0x0, 0x1C, 0, timeout_ms), "serial_baud");
  if (response.data.size() < 4) throw std::runtime_error("serial_baud malformed");
  return read_u32(response.data, 0);
}

Response Client::set_serial_baud(std::uint32_t baud, int timeout_ms) {
  return write(0x0, 0x1C, 0, u32_bytes(baud), timeout_ms);
}

std::uint8_t Client::get_serial_format(int timeout_ms) {
  const Response response = require_ok(read(0x0, 0x1D, 0, timeout_ms), "serial_format");
  if (response.data.empty()) throw std::runtime_error("serial_format malformed");
  return response.data[0];
}

Response Client::set_serial_format(std::uint8_t format, int timeout_ms) {
  return write(0x0, 0x1D, 0, {format}, timeout_ms);
}

std::uint8_t Client::get_serial_status(int timeout_ms) {
  const Response response = require_ok(read(0x0, 0x1E, 0, timeout_ms), "serial_status");
  if (response.data.empty()) throw std::runtime_error("serial_status malformed");
  return response.data[0];
}

std::uint64_t Client::get_total_bytes(int timeout_ms) {
  const Response response = require_ok(read(0x5, 0x01, 0, timeout_ms), "total_bytes");
  if (response.data.size() < 8) throw std::runtime_error("total_bytes malformed");
  return read_u64(response.data, 0);
}

std::uint64_t Client::get_free_bytes(int timeout_ms) {
  const Response response = require_ok(read(0x5, 0x02, 0, timeout_ms), "free_bytes");
  if (response.data.size() < 8) throw std::runtime_error("free_bytes malformed");
  return read_u64(response.data, 0);
}

std::uint64_t Client::estimate_space(std::uint32_t runtime_s, std::uint8_t mode,
                                     int timeout_ms) {
  std::vector<std::uint8_t> args = u32_bytes(runtime_s);
  args.push_back(mode);
  const Response response = request(kSvcRead, 0x5, 0x04, 0, args, 3, timeout_ms);
  require_ok(response, "estimate_space");
  if (response.data.size() < 8) throw std::runtime_error("estimate_space malformed");
  return read_u64(response.data, 0);
}

Response Client::format_storage(std::uint8_t target, std::uint8_t quick, std::uint32_t confirm,
                                int timeout_ms) {
  std::vector<std::uint8_t> args = {target, quick};
  const auto confirm_bytes = u32_bytes(confirm);
  args.insert(args.end(), confirm_bytes.begin(), confirm_bytes.end());
  return action(0x5, 0x05, 0, args, timeout_ms);
}

FormatProgress Client::get_format_progress(int timeout_ms) {
  const Response response = require_ok(read(0x5, 0x06, 0, timeout_ms), "format_progress");
  if (response.data.size() < 6) throw std::runtime_error("format_progress malformed");
  FormatProgress progress;
  progress.state = response.data[0];
  progress.percent = response.data[1];
  progress.eta_s = read_u32(response.data, 2);
  return progress;
}

TimeInfo Client::get_time_now(int timeout_ms) {
  const Response response = require_ok(read(0x6, 0x01, 0, timeout_ms), "time_now");
  if (response.data.size() < 21) throw std::runtime_error("time_now malformed");
  TimeInfo info;
  info.utc_ns = read_u64(response.data, 0);
  info.mono_ns = read_u64(response.data, 8);
  info.sync_state = response.data[16];
  info.uncertainty_ns = read_u32(response.data, 17);
  return info;
}

std::uint64_t Client::set_time(std::uint64_t utc_ns, std::uint32_t uncertainty_ns,
                               int timeout_ms) {
  std::vector<std::uint8_t> args;
  const auto utc_bytes = u64_bytes(utc_ns);
  const auto uncertainty_bytes = u32_bytes(uncertainty_ns);
  args.insert(args.end(), utc_bytes.begin(), utc_bytes.end());
  args.insert(args.end(), uncertainty_bytes.begin(), uncertainty_bytes.end());
  const Response response = request(kSvcMgmt, 0x00, 0x02, 0x00, args, 1, timeout_ms);
  require_ok(response, "time_set");
  if (response.data.size() < 8) throw std::runtime_error("time_set malformed");
  return read_u64(response.data, 0);
}

std::uint8_t Client::get_preview_source(int timeout_ms) {
  const Response response = require_ok(read(0x7, 0x02, 0, timeout_ms), "preview_source");
  if (response.data.empty()) throw std::runtime_error("preview_source malformed");
  return response.data[0];
}

Response Client::set_preview_source(std::uint8_t source, int timeout_ms) {
  return write(0x7, 0x02, 0, {source}, timeout_ms);
}

std::string Client::get_preview_uri(int timeout_ms) {
  const Response response = require_ok(read(0x7, 0x07, 0, timeout_ms), "preview_uri");
  if (response.data.size() > 512) throw std::runtime_error("preview_uri too long");
  return std::string(response.data.begin(), response.data.end());
}

Response Client::delete_session(std::uint32_t session_id, std::uint32_t confirm,
                                int timeout_ms) {
  std::vector<std::uint8_t> args = u32_bytes(session_id);
  const auto confirm_bytes = u32_bytes(confirm);
  args.insert(args.end(), confirm_bytes.begin(), confirm_bytes.end());
  return action(0x3, 0x04, 0, args, timeout_ms);
}

Response Client::calibrate(std::uint8_t type, std::uint8_t mode, int timeout_ms) {
  return action(0x3, 0x05, 0, {type, mode}, timeout_ms);
}

std::uint32_t Client::preview_start(std::uint8_t source, std::uint8_t profile,
                                    std::uint8_t transport, int timeout_ms) {
  const Response response =
      action(0x7, 0x05, 0, {source, profile, transport}, timeout_ms);
  if (response.result != kResultAccepted && response.result != kResultOk) {
    throw std::runtime_error("preview_start rejected: result=" +
                             std::to_string(response.result));
  }
  if (response.data.size() < 4) throw std::runtime_error("preview_start malformed");
  return read_u32(response.data, 0);
}

Response Client::preview_stop(std::uint32_t stream_id, int timeout_ms) {
  return action(0x7, 0x06, 0, u32_bytes(stream_id), timeout_ms);
}

std::string Client::get_vendor_name(int timeout_ms) {
  const Response response = require_ok(read(0x0, 0x22, 0, timeout_ms), "vendor_name");
  if (response.data.size() > 16) throw std::runtime_error("vendor_name malformed");
  return trim_trailing_nul(response.data);
}

std::string Client::get_product_name(int timeout_ms) {
  const Response response = require_ok(read(0x0, 0x23, 0, timeout_ms), "product_name");
  if (response.data.size() > 16) throw std::runtime_error("product_name malformed");
  return trim_trailing_nul(response.data);
}

std::string Client::get_serial_string(int timeout_ms) {
  const Response response = require_ok(read(0x0, 0x24, 0, timeout_ms), "serial_string");
  if (response.data.size() > 64) throw std::runtime_error("serial_string malformed");
  return trim_trailing_nul(response.data);
}

LicenseStatus Client::get_license_status(int timeout_ms) {
  const Response response = require_ok(read(0x0, 0x30, 0, timeout_ms), "license_status");
  if (response.data.size() < 8) throw std::runtime_error("license_status malformed");
  LicenseStatus status;
  status.state = response.data[0];
  status.flags = response.data[1];
  status.detail = static_cast<std::uint16_t>(response.data[2] | (response.data[3] << 8));
  status.expiry_utc = read_u32(response.data, 4);
  const Response info = read(0x0, 0x31, 0, timeout_ms);
  if (info.result == kResultOk && info.data.size() <= 64) {
    status.info = trim_trailing_nul(info.data);
  }
  return status;
}

bool Client::is_authorized(int timeout_ms) {
  return get_license_status(timeout_ms).state == 0;
}

std::uint64_t Client::get_capability_bitmap(int timeout_ms) {
  const Response response = require_ok(read(0x1, 0x01, 0, timeout_ms), "capability_bitmap");
  if (response.data.size() < 8) throw std::runtime_error("capability_bitmap malformed");
  return read_u64(response.data, 0);
}

Limits Client::get_limits(int timeout_ms) {
  const Response response = require_ok(read(0x1, 0x03, 0, timeout_ms), "limits");
  if (response.data.size() < 16) throw std::runtime_error("limits malformed");
  Limits limits;
  limits.max_tp_message = read_u32(response.data, 0);
  limits.max_read_len = read_u32(response.data, 4);
  limits.max_chunk = static_cast<std::uint16_t>(response.data[8] | (response.data[9] << 8));
  limits.max_transfers = response.data[10];
  limits.max_subscriptions = response.data[11];
  limits.dedup_window_ms =
      static_cast<std::uint16_t>(response.data[12] | (response.data[13] << 8));
  limits.tp_seg_max = response.data[14];
  limits.reserved = response.data[15];
  return limits;
}

Response Client::reset(std::uint8_t mode, int timeout_ms) {
  return request(kSvcMgmt, 0x00, 0x03, 0x00, {mode}, 1, timeout_ms);
}

std::uint8_t Client::get_cp_link_active(int timeout_ms) {
  const Response response = require_ok(read(0x0, 0x1F, 0, timeout_ms), "cp_link_active");
  if (response.data.empty()) throw std::runtime_error("cp_link_active malformed");
  return response.data[0];
}

ActiveTask Client::get_active_task(int timeout_ms) {
  const Response response = require_ok(read(0x3, 0x10, 0, timeout_ms), "active_task");
  if (response.data.size() < 21) throw std::runtime_error("active_task malformed");
  ActiveTask task;
  task.task_id = read_u32(response.data, 0);
  task.session_id = read_u32(response.data, 4);
  task.state = response.data[8];
  task.started_utc_ns = read_u64(response.data, 9);
  task.params_hash = read_u32(response.data, 17);
  return task;
}

}  // namespace otl
