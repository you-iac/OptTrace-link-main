#include "otl/discovery.hpp"

#include <algorithm>
#include <chrono>
#include <mutex>
#include <set>

#include "otl/protocol.hpp"

namespace otl {
namespace {

void append_u16(std::vector<std::uint8_t>& out, std::uint16_t value) {
  out.push_back(static_cast<std::uint8_t>(value & 0xFF));
  out.push_back(static_cast<std::uint8_t>((value >> 8) & 0xFF));
}

void append_u32(std::vector<std::uint8_t>& out, std::uint32_t value) {
  for (int i = 0; i < 4; ++i) out.push_back(static_cast<std::uint8_t>((value >> (8 * i)) & 0xFF));
}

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

}  // namespace

std::vector<DiscoveryResult> discover(const std::string& host, std::uint16_t port,
                                      int timeout_ms, std::string* err) {
  std::vector<DiscoveryResult> found;
  auto link = UdpLink::connect(host.empty() ? "255.255.255.255" : host, port, err);
  if (!link) return found;

  auto segments = segment_message({0x00, 0x00, 0x00});
  if (segments.empty()) {
    if (err != nullptr) *err = "cannot build identify request";
    return found;
  }
  const std::uint32_t request_id = make_id(1, 0, kSvcMgmt, 0, 0x01, 0);
  if (!link->send(encode_frame(request_id, segments.front()), err)) return found;

  /* 同一网段可能有多台设备（node 默认都是 1）：按“源地址 + node”去重 */
  std::set<std::string> seen;
  const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);
  while (std::chrono::steady_clock::now() < deadline) {
    const auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(
                               deadline - std::chrono::steady_clock::now())
                               .count();
    std::vector<std::uint8_t> raw;
    bool timeout = false;
    if (!link->receive(raw, static_cast<int>(std::max<long long>(1, remaining)), &timeout, err)) {
      if (timeout) break;
      return found;
    }
    auto frame = decode_frame(raw.data(), raw.size());
    if (!frame) continue;
    if (id_dir(frame->id) != 1 || id_svc(frame->id) != kSvcMgmt || id_grp(frame->id) != 0 ||
        id_obj(frame->id) != 0x01) {
      continue;
    }
    const TpFrame tp = parse_tp(frame->tp);
    if (tp.type != TpFrame::Type::Single || tp.data.size() < 21) continue;
    if (tp.data[3] != kResultOk) continue;
    const std::uint8_t node = tp.data[4];
    if (node == 0) continue;
    const std::string peer = link->peer_address();
    const std::uint16_t peer_port = link->peer_port();
    const std::string key = peer + "#" + std::to_string(static_cast<unsigned>(peer_port)) + "#" +
                            std::to_string(static_cast<int>(node));
    if (!seen.insert(key).second) continue;

    DiscoveryResult result;
    result.identity.node = node;
    result.identity.vendor = read_u16(tp.data, 5);
    result.identity.product = read_u16(tp.data, 7);
    result.identity.serial = read_u32(tp.data, 9);
    result.identity.fw = read_u32(tp.data, 13);
    result.identity.protocol = read_u16(tp.data, 17);
    result.identity.dictionary_revision = read_u16(tp.data, 19);
    result.address = link->peer_address();
    result.port = peer_port;
    found.push_back(result);
  }
  return found;
}

std::vector<DiscoveryResult> discover(std::uint16_t port, int timeout_ms, std::string* err) {
  return discover("255.255.255.255", port, timeout_ms, err);
}

UdpDiscoveryServer::UdpDiscoveryServer(std::shared_ptr<UdpLink> link,
                                       const DiscoveryIdentity& identity)
    : link_(std::move(link)), identity_(identity) {}

UdpDiscoveryServer::~UdpDiscoveryServer() {
  stop_.store(true);
  if (thread_.joinable()) thread_.join();
}

std::shared_ptr<UdpDiscoveryServer> UdpDiscoveryServer::bind(std::uint16_t port, std::uint8_t node,
                                                             std::string* err) {
  DiscoveryIdentity identity;
  identity.node = node;
  return bind(port, identity, err);
}

std::shared_ptr<UdpDiscoveryServer> UdpDiscoveryServer::bind(std::uint16_t port,
                                                             const DiscoveryIdentity& identity,
                                                             std::string* err) {
  auto link = UdpLink::bind(port, err);
  if (!link) return nullptr;
  auto server =
      std::shared_ptr<UdpDiscoveryServer>(new UdpDiscoveryServer(std::move(link), identity));
  UdpDiscoveryServer* raw = server.get();
  server->thread_ = std::thread([raw] { raw->run(); });
  return server;
}

void UdpDiscoveryServer::set_identity(const DiscoveryIdentity& identity) {
  std::lock_guard<std::mutex> lock(mutex_);
  identity_ = identity;
}

std::uint16_t UdpDiscoveryServer::local_port() const { return link_->local_port(); }

void UdpDiscoveryServer::run() {
  while (!stop_.load()) {
    std::vector<std::uint8_t> raw;
    bool timeout = false;
    std::string error;
    if (!link_->receive(raw, 100, &timeout, &error)) continue;
    auto frame = decode_frame(raw.data(), raw.size());
    if (!frame) continue;
    if (id_dir(frame->id) != 0 || id_svc(frame->id) != kSvcMgmt ||
        id_grp(frame->id) != 0 || id_obj(frame->id) != 0x01) {
      continue;
    }
    const TpFrame tp = parse_tp(frame->tp);
    if (tp.type != TpFrame::Type::Single) continue;
    const std::uint16_t tid = tp.data.size() >= 2 ? read_u16(tp.data, 0) : 0;
    const std::uint8_t sub = tp.data.size() >= 3 ? tp.data[2] : 0;

    DiscoveryIdentity identity;
    {
      std::lock_guard<std::mutex> lock(mutex_);
      identity = identity_;
    }

    std::vector<std::uint8_t> payload;
    append_u16(payload, tid);
    payload.push_back(sub);
    payload.push_back(kResultOk);
    payload.push_back(identity.node);
    append_u16(payload, identity.vendor);
    append_u16(payload, identity.product);
    append_u32(payload, identity.serial);
    append_u32(payload, identity.fw);
    append_u16(payload, identity.protocol);
    append_u16(payload, identity.dictionary_revision);

    std::vector<std::uint8_t> response_tp;
    response_tp.push_back(0x00);
    response_tp.push_back(static_cast<std::uint8_t>(payload.size()));
    response_tp.insert(response_tp.end(), payload.begin(), payload.end());
    const std::uint32_t response_id =
        make_id(id_pri(frame->id), 1, kSvcMgmt, 0, 0x01, identity.node);
    std::string ignored;
    link_->send(encode_frame(response_id, response_tp), &ignored);
  }
}

}  // namespace otl
