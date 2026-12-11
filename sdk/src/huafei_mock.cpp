#include "otl/huafei_mock.hpp"

#include <chrono>

#include "otl/huafei.hpp"

namespace otl {
namespace {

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

std::uint32_t read_u32(const std::vector<std::uint8_t>& data) {
  if (data.size() < 4) return 0;
  return static_cast<std::uint32_t>(data[0]) |
         (static_cast<std::uint32_t>(data[1]) << 8) |
         (static_cast<std::uint32_t>(data[2]) << 16) |
         (static_cast<std::uint32_t>(data[3]) << 24);
}

void append_u32(std::vector<std::uint8_t>& out, std::uint32_t value) {
  for (int i = 0; i < 4; ++i) out.push_back(static_cast<std::uint8_t>((value >> (8 * i)) & 0xFF));
}

}  // namespace

HuafeiMockDevice::HuafeiMockDevice(std::shared_ptr<TcpListener> listener)
    : listener_(std::move(listener)) {}

HuafeiMockDevice::~HuafeiMockDevice() {
  stop_.store(true);
  if (thread_.joinable()) thread_.join();
}

std::shared_ptr<HuafeiMockDevice> HuafeiMockDevice::bind(std::uint16_t port, std::string* err) {
  auto listener = TcpListener::bind(port, err);
  if (!listener) return nullptr;
  auto device = std::shared_ptr<HuafeiMockDevice>(new HuafeiMockDevice(std::move(listener)));
  HuafeiMockDevice* raw = device.get();
  device->thread_ = std::thread([raw] { raw->run(); });
  return device;
}

std::uint16_t HuafeiMockDevice::local_port() const { return listener_->local_port(); }

void HuafeiMockDevice::run() {
  while (!stop_.load()) {
    std::string error;
    auto link = listener_->accept(100, &error);
    if (!link) continue;
    serve(link);
  }
}

void HuafeiMockDevice::send_frame(const std::shared_ptr<TcpLink>& link, std::uint8_t func,
                                  const std::vector<std::uint8_t>& data) {
  const auto frame = encode_huafei_frame(func, data);
  if (frame.empty()) return;
  std::string error;
  link->send_bytes(frame, &error);
}

void HuafeiMockDevice::send_heartbeat(const std::shared_ptr<TcpLink>& link) {
  std::vector<std::uint8_t> data;
  {
    std::lock_guard<std::mutex> lock(mutex_);
    append_u32(data, total_mb_);
    append_u32(data, free_mb_);
    data.push_back(project_active_ ? 1 : 0);
  }
  send_frame(link, kFuncHeartbeat, data);
}

void HuafeiMockDevice::send_status(const std::shared_ptr<TcpLink>& link, std::uint8_t func,
                                   std::uint8_t status) {
  send_frame(link, func, {status, 0x00, 0x00, 0x00});
}

void HuafeiMockDevice::send_u32(const std::shared_ptr<TcpLink>& link, std::uint8_t func,
                                std::uint32_t value) {
  std::vector<std::uint8_t> data;
  append_u32(data, value);
  send_frame(link, func, data);
}

void HuafeiMockDevice::process(const std::shared_ptr<TcpLink>& link, std::uint8_t func,
                               const std::vector<std::uint8_t>& data) {
  switch (func) {
    case kFuncGps:
      if (data.size() != 40) return;
      return;  // GPS is fire-and-forget on the Huafei wire.
    case kFuncStart: {
      std::lock_guard<std::mutex> lock(mutex_);
      if (project_active_) {
        send_status(link, func, 1);
      } else {
        project_active_ = true;
        send_status(link, func, 0);
      }
      return;
    }
    case kFuncStop:
    case kFuncAbort: {
      std::lock_guard<std::mutex> lock(mutex_);
      if (!project_active_) {
        send_status(link, func, 1);
      } else {
        project_active_ = false;
        send_status(link, func, 0);
      }
      return;
    }
    case kFuncCalibration:
    case kFuncFormat:
      send_status(link, func, 0);
      return;
    case kFuncNeedSpace:
      if (data.size() < 4) {
        send_status(link, func, 1);
        return;
      }
      send_u32(link, func, read_u32(data) * 2);
      return;
    case kFuncFlightHeight: {
      std::lock_guard<std::mutex> lock(mutex_);
      if (data.size() < 4) {
        send_status(link, func, 1);
        return;
      }
      flight_height_ = read_u32(data);
      send_status(link, func, 0);
      return;
    }
    case kFuncSetVideo: {
      std::lock_guard<std::mutex> lock(mutex_);
      if (data.size() < 4 || read_u32(data) > 2) {
        send_status(link, func, 1);
        return;
      }
      video_type_ = read_u32(data);
      send_status(link, func, 0);
      return;
    }
    case kFuncGetVideo: {
      std::lock_guard<std::mutex> lock(mutex_);
      send_u32(link, func, video_type_);
      return;
    }
    default:
      send_status(link, func, 1);
      return;
  }
}

void HuafeiMockDevice::serve(const std::shared_ptr<TcpLink>& link) {
  send_heartbeat(link);
  auto last_beat = std::chrono::steady_clock::now();
  std::vector<std::uint8_t> buffer;
  while (!stop_.load()) {
    std::vector<std::uint8_t> chunk;
    bool timeout = false;
    std::string error;
    if (!link->receive_bytes(chunk, 100, &timeout, &error)) {
      if (!timeout) break;
    } else {
      buffer.insert(buffer.end(), chunk.begin(), chunk.end());
    }
    HuafeiFrame frame;
    while (decode_huafei_frame(buffer, frame)) {
      process(link, frame.func, frame.data);
    }
    const auto now = std::chrono::steady_clock::now();
    if (now - last_beat >= std::chrono::milliseconds(500)) {
      send_heartbeat(link);
      last_beat = now;
    }
  }
}

}  // namespace otl
