#include "otl/huafei.hpp"

#include <algorithm>
#include <chrono>
#include <cstring>

namespace otl {
namespace {

constexpr std::uint8_t kHuafeiHead[4] = {0xFF, 0x5A, 0x5B, 0x5C};
constexpr std::uint8_t kFuncHeartbeat = 0x09;
constexpr std::uint8_t kFuncGps = 0x08;
constexpr std::uint8_t kFuncStop = 0x10;
constexpr std::uint8_t kFuncStart = 0x11;
constexpr std::uint8_t kFuncCalibration = 0x12;
constexpr std::uint8_t kFuncAbort = 0x13;
constexpr std::uint8_t kFuncFormat = 0x14;
constexpr std::uint8_t kFuncNeedSpace = 0x15;
constexpr std::uint8_t kFuncFlightHeight = 0x16;
constexpr std::uint8_t kFuncSetVideo = 0x17;
constexpr std::uint8_t kFuncGetVideo = 0x18;

void append_u32(std::vector<std::uint8_t>& out, std::uint32_t value) {
  for (int i = 0; i < 4; ++i) out.push_back(static_cast<std::uint8_t>((value >> (8 * i)) & 0xFF));
}

void append_u64(std::vector<std::uint8_t>& out, std::uint64_t value) {
  for (int i = 0; i < 8; ++i) out.push_back(static_cast<std::uint8_t>((value >> (8 * i)) & 0xFF));
}

void append_float(std::vector<std::uint8_t>& out, float value) {
  std::uint32_t bits = 0;
  std::memcpy(&bits, &value, sizeof(bits));
  append_u32(out, bits);
}

void append_double(std::vector<std::uint8_t>& out, double value) {
  std::uint64_t bits = 0;
  std::memcpy(&bits, &value, sizeof(bits));
  append_u64(out, bits);
}

std::uint16_t read_u16(const std::uint8_t* data) {
  return static_cast<std::uint16_t>(data[0]) |
         (static_cast<std::uint16_t>(data[1]) << 8);
}

std::uint32_t read_u32(const std::uint8_t* data) {
  return static_cast<std::uint32_t>(data[0]) |
         (static_cast<std::uint32_t>(data[1]) << 8) |
         (static_cast<std::uint32_t>(data[2]) << 16) |
         (static_cast<std::uint32_t>(data[3]) << 24);
}

bool parse_heartbeat(const HuafeiFrame& frame, HuafeiHeartbeat* out) {
  if (frame.func != kFuncHeartbeat || frame.data.size() < 9) return false;
  if (out != nullptr) {
    out->total_mb = read_u32(frame.data.data());
    out->free_mb = read_u32(frame.data.data() + 4);
    out->project_status = frame.data[8];
  }
  return true;
}

}  // namespace

std::vector<std::uint8_t> encode_huafei_frame(std::uint8_t func,
                                              const std::vector<std::uint8_t>& data) {
  // Huafei payload = FUNC + DATA, and the legacy wire requires at least 5 bytes.
  std::vector<std::uint8_t> payload;
  payload.reserve(std::max<std::size_t>(5, data.size() + 1));
  payload.push_back(func);
  payload.insert(payload.end(), data.begin(), data.end());
  while (payload.size() < 5) payload.push_back(0x00);
  if (payload.size() + 1 > 8192) return {};
  std::vector<std::uint8_t> frame;
  frame.reserve(6 + payload.size() + 1);
  frame.insert(frame.end(), std::begin(kHuafeiHead), std::end(kHuafeiHead));
  const std::uint16_t length = static_cast<std::uint16_t>(payload.size() + 1);  // + checksum
  frame.push_back(static_cast<std::uint8_t>(length & 0xFF));
  frame.push_back(static_cast<std::uint8_t>((length >> 8) & 0xFF));
  frame.insert(frame.end(), payload.begin(), payload.end());
  std::uint8_t checksum = 0;
  for (std::uint8_t byte : payload) checksum = static_cast<std::uint8_t>(checksum + byte);
  frame.push_back(checksum);
  return frame;
}

bool decode_huafei_frame(std::vector<std::uint8_t>& buffer, HuafeiFrame& frame,
                         std::vector<std::uint8_t>* raw) {
  while (buffer.size() >= 6) {
    if (!std::equal(std::begin(kHuafeiHead), std::end(kHuafeiHead), buffer.begin())) {
      buffer.erase(buffer.begin());
      continue;
    }
    const std::uint16_t length = read_u16(buffer.data() + 4);
    if (length < 6 || length > 8192) {  // Huafei minimum payload is 5 bytes
      buffer.erase(buffer.begin());
      continue;
    }
    const std::size_t total = 6 + length;
    if (buffer.size() < total) return false;
    const std::size_t data_len = length - 1;
    std::uint8_t checksum = 0;
    for (std::size_t i = 0; i < data_len; ++i) {
      checksum = static_cast<std::uint8_t>(checksum + buffer[6 + i]);
    }
    if (checksum != buffer[6 + data_len]) {
      buffer.erase(buffer.begin());
      continue;
    }
    if (raw != nullptr) raw->assign(buffer.begin(), buffer.begin() + total);
    frame.func = buffer[6];
    frame.data.assign(buffer.begin() + 7, buffer.begin() + 6 + data_len);
    buffer.erase(buffer.begin(), buffer.begin() + total);
    return true;
  }
  return false;
}

bool decode_huafei_frame(std::vector<std::uint8_t>& buffer, HuafeiFrame& frame) {
  return decode_huafei_frame(buffer, frame, nullptr);
}

HuafeiClient::~HuafeiClient() { close(); }

std::shared_ptr<HuafeiClient> HuafeiClient::connect(const std::string& host, std::uint16_t port,
                                                    std::string* err) {
  auto link = TcpLink::connect(host, port, err);
  if (!link) return nullptr;
  auto client = std::shared_ptr<HuafeiClient>(new HuafeiClient());
  client->link_ = std::move(link);
  return client;
}

void HuafeiClient::close() {
  std::lock_guard<std::mutex> lock(mutex_);
  if (link_) link_->close();
  rx_buffer_.clear();
  queued_heartbeat_ = otl::nullopt;
}

void HuafeiClient::set_timeout_ms(int timeout_ms) {
  std::lock_guard<std::mutex> lock(mutex_);
  timeout_ms_ = std::max(1, timeout_ms);
}

int HuafeiClient::timeout_ms() const { return timeout_ms_; }

bool HuafeiClient::reconnect(std::string* err) {
  std::lock_guard<std::mutex> lock(mutex_);
  if (!link_) {
    if (err != nullptr) *err = "Huafei client is not connected";
    return false;
  }
  rx_buffer_.clear();
  queued_heartbeat_ = otl::nullopt;
  return link_->reconnect(err);
}

bool HuafeiClient::receive(HuafeiFrame& frame, int timeout_ms, std::string* err) {
  const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);
  while (true) {
    std::vector<std::uint8_t> raw_frame;
    if (decode_huafei_frame(rx_buffer_, frame, &raw_frame)) {
      if (raw_frame_hook_ && !raw_frame.empty()) {
        raw_frame_hook_(false, raw_frame.data(), raw_frame.size());
      }
      return true;
    }
    const auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(
                               deadline - std::chrono::steady_clock::now())
                               .count();
    if (remaining <= 0) {
      if (err != nullptr) *err = "Huafei response timeout";
      return false;
    }
    if (!link_) {
      if (err != nullptr) *err = "Huafei client is not connected";
      return false;
    }
    std::vector<std::uint8_t> chunk;
    bool timeout = false;
    if (!link_->receive_bytes(chunk, static_cast<int>(remaining), &timeout, err)) {
      if (timeout) {
        if (err != nullptr) *err = "Huafei response timeout";
      }
      return false;
    }
    rx_buffer_.insert(rx_buffer_.end(), chunk.begin(), chunk.end());
  }
}

bool HuafeiClient::request_frame(std::uint8_t func, const std::vector<std::uint8_t>& data,
                                 HuafeiFrame& frame, int timeout_ms, std::string* err) {
  const auto request = encode_huafei_frame(func, data);
  if (request.empty()) {
    if (err != nullptr) *err = "Huafei request is too large";
    return false;
  }
  if (raw_frame_hook_) raw_frame_hook_(true, request.data(), request.size());
  if (!link_ || !link_->send_bytes(request, err)) return false;
  const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);
  while (std::chrono::steady_clock::now() < deadline) {
    const auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(
                               deadline - std::chrono::steady_clock::now())
                               .count();
    HuafeiFrame incoming;
    if (!receive(incoming, static_cast<int>(std::max<long long>(1, remaining)), err)) return false;
    if (incoming.func == kFuncHeartbeat) {
      HuafeiHeartbeat heartbeat;
      if (parse_heartbeat(incoming, &heartbeat)) queued_heartbeat_ = heartbeat;
      continue;
    }
    if (incoming.func == func) {
      frame = std::move(incoming);
      return true;
    }
  }
  if (err != nullptr) *err = "Huafei response timeout";
  return false;
}

bool HuafeiClient::send_raw(std::uint8_t func, const std::vector<std::uint8_t>& data,
                            HuafeiFrame* out, int timeout_ms, std::string* err) {
  HuafeiFrame frame;
  if (!request_frame(func, data, frame, timeout_ms, err)) return false;
  if (out != nullptr) *out = std::move(frame);
  return true;
}

bool HuafeiClient::request(std::uint8_t func, const std::vector<std::uint8_t>& data,
                           HuafeiResponse& response, int timeout_ms, std::string* err) {
  HuafeiFrame frame;
  if (!request_frame(func, data, frame, timeout_ms, err)) return false;
  response.func = frame.func;
  response.status = frame.data.empty() ? 1 : frame.data[0];
  response.data.assign(frame.data.begin() + (frame.data.empty() ? 0 : 1), frame.data.end());
  return true;
}

bool HuafeiClient::send_only(std::uint8_t func, const std::vector<std::uint8_t>& data,
                             std::string* err) {
  const auto frame = encode_huafei_frame(func, data);
  if (frame.empty()) {
    if (err != nullptr) *err = "Huafei request is too large";
    return false;
  }
  if (raw_frame_hook_) raw_frame_hook_(true, frame.data(), frame.size());
  return link_ && link_->send_bytes(frame, err);
}

bool HuafeiClient::start(std::string* err) {
  std::lock_guard<std::mutex> lock(mutex_);
  HuafeiResponse response;
  return request(kFuncStart, {}, response, timeout_ms_, err) && response.status == 0;
}

bool HuafeiClient::stop(std::string* err) {
  std::lock_guard<std::mutex> lock(mutex_);
  HuafeiResponse response;
  return request(kFuncStop, {}, response, timeout_ms_, err) && response.status == 0;
}

bool HuafeiClient::abort(std::string* err) {
  std::lock_guard<std::mutex> lock(mutex_);
  HuafeiResponse response;
  return request(kFuncAbort, {}, response, timeout_ms_, err) && response.status == 0;
}

bool HuafeiClient::auto_calibration(std::string* err) {
  std::lock_guard<std::mutex> lock(mutex_);
  HuafeiResponse response;
  return request(kFuncCalibration, {}, response, timeout_ms_, err) && response.status == 0;
}

bool HuafeiClient::format_ssd(std::string* err) {
  std::lock_guard<std::mutex> lock(mutex_);
  HuafeiResponse response;
  return request(kFuncFormat, {}, response, timeout_ms_, err) && response.status == 0;
}

bool HuafeiClient::set_flight_height(std::uint32_t height, std::string* err) {
  std::lock_guard<std::mutex> lock(mutex_);
  std::vector<std::uint8_t> data;
  append_u32(data, height);
  HuafeiResponse response;
  return request(kFuncFlightHeight, data, response, timeout_ms_, err) &&
         response.status == 0;
}

bool HuafeiClient::set_video_type(std::uint32_t type, std::string* err) {
  std::lock_guard<std::mutex> lock(mutex_);
  std::vector<std::uint8_t> data;
  append_u32(data, type);
  HuafeiResponse response;
  return request(kFuncSetVideo, data, response, timeout_ms_, err) && response.status == 0;
}

bool HuafeiClient::get_video_type(std::uint32_t* type, std::string* err) {
  std::lock_guard<std::mutex> lock(mutex_);
  HuafeiFrame frame;
  if (!request_frame(kFuncGetVideo, {}, frame, timeout_ms_, err)) return false;
  if (frame.data.size() < 4) {
    if (err != nullptr) *err = "Huafei video type response is too short";
    return false;
  }
  if (type != nullptr) *type = read_u32(frame.data.data());
  return true;
}

bool HuafeiClient::get_need_space(std::uint32_t runtime_s, std::uint32_t* need_mb,
                                  std::string* err) {
  std::lock_guard<std::mutex> lock(mutex_);
  std::vector<std::uint8_t> data;
  append_u32(data, runtime_s);
  HuafeiFrame frame;
  if (!request_frame(kFuncNeedSpace, data, frame, timeout_ms_, err)) return false;
  if (frame.data.size() < 4) {
    if (err != nullptr) *err = "Huafei need-space response is too short";
    return false;
  }
  if (need_mb != nullptr) *need_mb = read_u32(frame.data.data());
  return true;
}

bool HuafeiClient::send_gps(std::uint64_t utc_seconds, double longitude, double latitude, float altitude,
                            float yaw, float roll, float pitch, std::string* err) {
  std::lock_guard<std::mutex> lock(mutex_);
  std::vector<std::uint8_t> data;
  data.reserve(40);
  append_u64(data, utc_seconds);
  append_double(data, longitude);
  append_double(data, latitude);
  append_float(data, altitude);
  append_float(data, yaw);
  append_float(data, roll);
  append_float(data, pitch);
  return send_only(kFuncGps, data, err);
}

int HuafeiClient::poll_heartbeat(HuafeiHeartbeat* heartbeat, int timeout_ms, std::string* err) {
  std::lock_guard<std::mutex> lock(mutex_);
  if (queued_heartbeat_) {
    if (heartbeat != nullptr) *heartbeat = *queued_heartbeat_;
    queued_heartbeat_ = otl::nullopt;
    return 1;
  }
  const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);
  while (std::chrono::steady_clock::now() < deadline) {
    const auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(
                               deadline - std::chrono::steady_clock::now())
                               .count();
    HuafeiFrame frame;
    if (!receive(frame, static_cast<int>(std::max<long long>(1, remaining)), err)) {
      if (err != nullptr && *err == "Huafei response timeout") return 0;
      return -1;
    }
    if (frame.func == kFuncHeartbeat) {
      HuafeiHeartbeat parsed;
      if (!parse_heartbeat(frame, &parsed)) continue;
      if (heartbeat != nullptr) *heartbeat = parsed;
      return 1;
    }
  }
  return 0;
}

}  // namespace otl
