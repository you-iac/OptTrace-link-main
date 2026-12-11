#include "otl/client.hpp"

#include <algorithm>
#include <chrono>
#include <stdexcept>

namespace otl {
namespace {

std::uint16_t read_u16(const std::vector<std::uint8_t>& data, std::size_t offset) {
  return static_cast<std::uint16_t>(data[offset]) |
         (static_cast<std::uint16_t>(data[offset + 1]) << 8);
}

std::uint32_t read_u32(const std::vector<std::uint8_t>& data, std::size_t offset) {
  return static_cast<std::uint32_t>(data[offset]) |
         (static_cast<std::uint32_t>(data[offset + 1]) << 8) |
         (static_cast<std::uint32_t>(data[offset + 2]) << 16) |
         (static_cast<std::uint32_t>(data[offset + 3]) << 24);
}

std::string read_fixed(const std::vector<std::uint8_t>& data, std::size_t offset,
                       std::size_t width) {
  if (offset >= data.size()) return {};
  const std::size_t end = std::min(data.size(), offset + width);
  std::size_t length = end - offset;
  while (length > 0 && data[offset + length - 1] == 0) --length;
  return std::string(data.begin() + static_cast<std::ptrdiff_t>(offset),
                     data.begin() + static_cast<std::ptrdiff_t>(offset + length));
}

}  // namespace

Client::Client(std::shared_ptr<ILink> link, std::uint8_t node)
    : endpoint_(std::move(link), node), node_(node) {}

otl::optional<Event> Client::parse_event(const Message& message) const {
  if (message.payload.size() < 7) {
    return otl::nullopt;
  }
  Event event;
  event.seq = read_u16(message.payload, 0);
  event.event_class = message.payload[2];
  event.code = read_u16(message.payload, 3);
  event.src_grp = message.payload[5];
  event.src_obj = message.payload[6];
  event.data.assign(message.payload.begin() + 7, message.payload.end());
  return event;
}

otl::optional<Telemetry> Client::parse_telemetry(const Message& message) const {
  if (message.payload.size() < 3) {
    return otl::nullopt;
  }
  Telemetry telemetry;
  telemetry.seq = read_u16(message.payload, 0);
  telemetry.flags = message.payload[2];
  telemetry.data.assign(message.payload.begin() + 3, message.payload.end());
  return telemetry;
}

Response Client::request(std::uint8_t svc, std::uint8_t grp, std::uint8_t obj, std::uint8_t sub,
                         const std::vector<std::uint8_t>& args, std::uint8_t pri,
                         int timeout_ms, std::uint16_t tid_override) {
  const std::uint16_t tid = tid_override != 0 ? tid_override : next_tid_++;
  std::vector<std::uint8_t> payload;
  payload.reserve(3 + args.size());
  payload.push_back(static_cast<std::uint8_t>(tid & 0xFF));
  payload.push_back(static_cast<std::uint8_t>((tid >> 8) & 0xFF));
  payload.push_back(sub);
  payload.insert(payload.end(), args.begin(), args.end());

  const std::uint32_t request_id = make_id(pri, 0, svc, grp, obj, node_);
  std::string error;
  const auto can_retry = [&](const std::string& message) {
    // Never silently replay an ACTION on a new connection: the old action may
    // have executed. The caller must reconnect and read state instead.
    return svc != kSvcAction && !reconnecting_ &&
           message.find("timeout") == std::string::npos;
  };
  bool sent = endpoint_.send_message(request_id, payload, timeout_ms, &error);
  if (!sent && can_retry(error) && reconnect()) {
    error.clear();
    sent = endpoint_.send_message(request_id, payload, timeout_ms, &error);
  }
  if (!sent) {
    throw std::runtime_error("send failed: " + error);
  }

  const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);
  bool retried_receive = false;
  while (true) {
    const auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(
                               deadline - std::chrono::steady_clock::now())
                               .count();
    if (remaining <= 0) {
      throw std::runtime_error("response timeout");
    }
    auto message = endpoint_.receive_message(static_cast<int>(remaining), &error);
    if (!message) {
      if (!retried_receive && can_retry(error) && reconnect()) {
        retried_receive = true;
        error.clear();
        if (!endpoint_.send_message(request_id, payload, timeout_ms, &error)) {
          throw std::runtime_error("resend failed: " + error);
        }
        continue;
      }
      throw std::runtime_error("receive failed: " + error);
    }
    const std::uint8_t message_svc = id_svc(message->id);
    if (message_svc == kSvcEvent || message_svc == kSvcTelemetry || message_svc == kSvcLog) {
      if (message_svc == kSvcEvent) {
        if (auto event = parse_event(*message)) {
          pending_events_.push_back(std::move(*event));
        }
      } else if (message_svc == kSvcTelemetry) {
        if (auto telemetry = parse_telemetry(*message)) {
          pending_telemetry_.push_back(std::move(*telemetry));
        }
      }
      continue;
    }
    if (id_dir(message->id) != 1 || id_node(message->id) != node_) {
      continue;
    }
    if (message->payload.size() < 4) {
      continue;
    }
    const std::uint16_t response_tid = read_u16(message->payload, 0);
    const std::uint8_t response_sub = message->payload[2];
    if (response_tid != tid || response_sub != sub) {
      continue;
    }
    Response response;
    response.tid = response_tid;
    response.sub = response_sub;
    response.result = message->payload[3];
    response.data.assign(message->payload.begin() + 4, message->payload.end());
    return response;
  }
}

Identity Client::identify() {
  const Response response = request(kSvcMgmt, 0x00, 0x01, 0x00, {}, 1);
  if (response.result != kResultOk || response.data.size() < 17) {
    throw std::runtime_error("identify rejected or malformed");
  }
  const auto& data = response.data;
  Identity identity;
  identity.node_id = data[0];
  identity.vendor_id = read_u16(data, 1);
  identity.product_id = read_u16(data, 3);
  identity.serial_number = read_u32(data, 5);
  identity.fw_version = read_u32(data, 9);
  identity.protocol_version = read_u16(data, 13);
  identity.dictionary_revision = read_u16(data, 15);
  if (data.size() >= 113) {
    identity.vendor = read_fixed(data, 17, 16);
    identity.product = read_fixed(data, 33, 16);
    identity.serial = read_fixed(data, 49, 64);
  }
  return identity;
}

Response Client::read(std::uint8_t grp, std::uint8_t obj, std::uint8_t sub, int timeout_ms) {
  return request(kSvcRead, grp, obj, sub, {}, 3, timeout_ms);
}

Response Client::read(std::uint8_t grp, std::uint8_t obj, std::uint8_t sub,
                      const std::vector<std::uint8_t>& args, int timeout_ms) {
  return request(kSvcRead, grp, obj, sub, args, 3, timeout_ms);
}

Response Client::write(std::uint8_t grp, std::uint8_t obj, std::uint8_t sub,
                       const std::vector<std::uint8_t>& data, int timeout_ms) {
  return request(kSvcWrite, grp, obj, sub, data, 3, timeout_ms);
}

Response Client::action(std::uint8_t grp, std::uint8_t obj, std::uint8_t sub,
                        const std::vector<std::uint8_t>& args, int timeout_ms) {
  return request(kSvcAction, grp, obj, sub, args, 2, timeout_ms);
}

void Client::hello(std::uint32_t client_epoch) {
  std::vector<std::uint8_t> args;
  args.push_back(static_cast<std::uint8_t>(client_epoch & 0xFF));
  args.push_back(static_cast<std::uint8_t>((client_epoch >> 8) & 0xFF));
  args.push_back(static_cast<std::uint8_t>((client_epoch >> 16) & 0xFF));
  args.push_back(static_cast<std::uint8_t>((client_epoch >> 24) & 0xFF));
  const Response response = request(kSvcMgmt, 0x00, 0x05, 0x00, args, 1);
  if (response.result != kResultOk || response.data.size() < 5) {
    throw std::runtime_error("hello rejected or malformed");
  }
  client_epoch_ = client_epoch;
  helloed_ = true;
}

bool Client::reconnect() {
  if (reconnecting_) return false;
  reconnecting_ = true;
  std::string error;
  if (!endpoint_.reconnect(&error)) {
    reconnecting_ = false;
    return false;
  }
  bool ok = true;
  if (helloed_) {
    const std::uint32_t epoch = client_epoch_;
    helloed_ = false;
    try {
      hello(epoch);
    } catch (const std::exception&) {
      ok = false;
    }
  }
  reconnecting_ = false;
  return ok;
}

std::uint16_t Client::subscribe(std::uint8_t page, std::uint16_t period_ms,
                                std::uint16_t ttl_s) {
  std::vector<std::uint8_t> args;
  args.push_back(page);
  args.push_back(static_cast<std::uint8_t>(period_ms & 0xFF));
  args.push_back(static_cast<std::uint8_t>((period_ms >> 8) & 0xFF));
  args.push_back(static_cast<std::uint8_t>(ttl_s & 0xFF));
  args.push_back(static_cast<std::uint8_t>((ttl_s >> 8) & 0xFF));
  const Response response = request(kSvcMgmt, 0x00, 0x04, 0x00, args, 1);
  if (response.result != kResultOk || response.data.size() < 2) {
    throw std::runtime_error("subscribe rejected or malformed");
  }
  return read_u16(response.data, 0);
}

otl::optional<Event> Client::poll_event(int timeout_ms) {
  if (!pending_events_.empty()) {
    Event event = std::move(pending_events_.front());
    pending_events_.pop_front();
    return event;
  }
  const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);
  while (true) {
    const auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(
                               deadline - std::chrono::steady_clock::now())
                               .count();
    if (remaining <= 0) {
      return otl::nullopt;
    }
    std::string error;
    auto message = endpoint_.receive_message(static_cast<int>(remaining), &error);
    if (!message) {
      return otl::nullopt;
    }
    const std::uint8_t svc = id_svc(message->id);
    if (svc == kSvcEvent) {
      return parse_event(*message);
    }
    if (svc == kSvcTelemetry) {
      if (auto telemetry = parse_telemetry(*message)) {
        pending_telemetry_.push_back(std::move(*telemetry));
      }
    }
  }
}

otl::optional<Telemetry> Client::poll_telemetry(int timeout_ms) {
  if (!pending_telemetry_.empty()) {
    Telemetry telemetry = std::move(pending_telemetry_.front());
    pending_telemetry_.pop_front();
    return telemetry;
  }
  const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);
  while (true) {
    const auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(
                               deadline - std::chrono::steady_clock::now())
                               .count();
    if (remaining <= 0) return otl::nullopt;
    std::string error;
    auto message = endpoint_.receive_message(static_cast<int>(remaining), &error);
    if (!message) return otl::nullopt;
    const std::uint8_t svc = id_svc(message->id);
    if (svc == kSvcTelemetry) {
      if (auto telemetry = parse_telemetry(*message)) return telemetry;
    } else if (svc == kSvcEvent) {
      if (auto event = parse_event(*message)) pending_events_.push_back(std::move(*event));
    }
  }
}

}  // namespace otl
