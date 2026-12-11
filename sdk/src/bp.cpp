#include "otl/bp.hpp"

#include <algorithm>
#include <chrono>
#include <cstring>

#include "otl/crc.hpp"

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

std::uint64_t read_u64(const std::vector<std::uint8_t>& data, std::size_t offset) {
  std::uint64_t value = 0;
  for (int i = 7; i >= 0; --i) {
    value = (value << 8) | data[offset + static_cast<std::size_t>(i)];
  }
  return value;
}

void append_u16(std::vector<std::uint8_t>& out, std::uint16_t value) {
  out.push_back(static_cast<std::uint8_t>(value & 0xFF));
  out.push_back(static_cast<std::uint8_t>((value >> 8) & 0xFF));
}

void append_u32(std::vector<std::uint8_t>& out, std::uint32_t value) {
  for (int i = 0; i < 4; ++i) out.push_back(static_cast<std::uint8_t>((value >> (8 * i)) & 0xFF));
}

void append_u64(std::vector<std::uint8_t>& out, std::uint64_t value) {
  for (int i = 0; i < 8; ++i) out.push_back(static_cast<std::uint8_t>((value >> (8 * i)) & 0xFF));
}

std::vector<std::uint8_t> make_open(std::uint32_t session_id, std::uint16_t file_id,
                                    std::uint64_t offset, std::uint64_t length) {
  std::vector<std::uint8_t> data;
  data.push_back(0);  // direction: read
  append_u32(data, session_id);
  append_u16(data, file_id);
  append_u64(data, offset);
  append_u64(data, length);
  return data;
}

bool parse_open(const std::vector<std::uint8_t>& data, std::uint8_t& direction,
                std::uint32_t& session_id, std::uint16_t& file_id, std::uint64_t& offset,
                std::uint64_t& length) {
  if (data.size() != 23) return false;
  direction = data[0];
  session_id = read_u32(data, 1);
  file_id = read_u16(data, 5);
  offset = read_u64(data, 7);
  length = read_u64(data, 15);
  return true;
}

bool receive_bp(TcpLink& link, BpFrame& frame, int timeout_ms, std::string* err) {
  const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);
  while (true) {
    const auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(
                               deadline - std::chrono::steady_clock::now())
                               .count();
    if (remaining <= 0) {
      if (err != nullptr) *err = "BP receive timeout";
      return false;
    }
    std::vector<std::uint8_t> raw;
    bool timeout = false;
    if (!link.receive(raw, static_cast<int>(remaining), &timeout, err)) return false;
    auto decoded = decode_bp_frame(raw.data(), raw.size());
    if (!decoded) continue;
    frame = std::move(*decoded);
    return true;
  }
}

}  // namespace

BpClient::BpClient(std::string host, std::uint16_t port, std::uint8_t node)
    : host_(std::move(host)), port_(port), node_(node) {}

bool BpClient::read(std::uint32_t session_id, std::uint16_t file_id, std::uint64_t offset,
                    std::uint64_t length, std::vector<std::uint8_t>& out, std::string* err) {
  auto link = TcpLink::connect(host_, port_, err);
  if (!link) return false;

  BpFrame open;
  open.node = node_;
  open.type = BpType::Open;
  open.transfer_id = 1;
  open.data = make_open(session_id, file_id, offset, length);
  if (!link->send(encode_bp_frame(open), err)) return false;

  std::uint64_t expected_total = 0;
  out.clear();
  while (true) {
    BpFrame frame;
    if (!receive_bp(*link, frame, 3000, err)) return false;
    if (frame.type == BpType::OpenAck) {
      if (frame.data.size() < 12) {
        if (err != nullptr) *err = "malformed OPEN_ACK";
        return false;
      }
      const std::uint8_t status = frame.data[0];
      if (status != 0) {
        if (err != nullptr) *err = "BP OPEN rejected, status=" + std::to_string(status);
        return false;
      }
      expected_total = read_u64(frame.data, 3);
      continue;
    }
    if (frame.type == BpType::Data) {
      out.insert(out.end(), frame.data.begin(), frame.data.end());
      continue;
    }
    if (frame.type == BpType::Close) {
      if (frame.data.size() < 4) {
        if (err != nullptr) *err = "malformed BP CLOSE";
        return false;
      }
      const std::uint32_t expected_crc = read_u32(frame.data, 0);
      const std::uint32_t actual_crc = crc32c(out.data(), out.size());
      BpFrame ack;
      ack.node = node_;
      ack.type = BpType::CloseAck;
      ack.transfer_id = frame.transfer_id;
      ack.data.push_back(expected_crc == actual_crc ? 0 : 1);
      append_u64(ack.data, out.size());
      link->send(encode_bp_frame(ack), err);
      if (expected_crc != actual_crc) {
        if (err != nullptr) *err = "BP total CRC mismatch";
        return false;
      }
      if (expected_total != 0 && expected_total != out.size()) {
        if (err != nullptr) *err = "BP total length mismatch";
        return false;
      }
      return true;
    }
    if (frame.type == BpType::Error || frame.type == BpType::Abort) {
      if (err != nullptr) *err = "BP transfer aborted";
      return false;
    }
  }
}

BpServer::BpServer(std::shared_ptr<TcpListener> listener, std::uint8_t node)
    : listener_(std::move(listener)), node_(node) {}

BpServer::~BpServer() {
  stop_.store(true);
  if (thread_.joinable()) thread_.join();
}

std::shared_ptr<BpServer> BpServer::bind(std::uint16_t port, std::uint8_t node, std::string* err) {
  auto listener = TcpListener::bind(port, err);
  if (!listener) return nullptr;
  auto server = std::shared_ptr<BpServer>(new BpServer(std::move(listener), node));
  BpServer* raw = server.get();
  server->thread_ = std::thread([raw] { raw->run(); });
  return server;
}

std::uint16_t BpServer::local_port() const { return listener_->local_port(); }

void BpServer::set_file(std::uint32_t session_id, std::uint16_t file_id,
                        std::vector<std::uint8_t> data) {
  std::lock_guard<std::mutex> lock(mutex_);
  files_[(static_cast<std::uint64_t>(session_id) << 16) | file_id] = std::move(data);
}

void BpServer::run() {
  while (!stop_.load()) {
    auto link = listener_->accept(100, nullptr);
    if (!link) continue;
    serve(link);
  }
}

void BpServer::serve(const std::shared_ptr<TcpLink>& link) {
  BpFrame open;
  if (!receive_bp(*link, open, 2000, nullptr) || open.type != BpType::Open) return;

  std::uint8_t direction = 0;
  std::uint32_t session_id = 0;
  std::uint16_t file_id = 0;
  std::uint64_t offset = 0;
  std::uint64_t length = 0;
  if (!parse_open(open.data, direction, session_id, file_id, offset, length)) return;

  auto send_ack = [&](std::uint8_t status, std::uint16_t max_chunk, std::uint64_t total_len) {
    BpFrame ack;
    ack.node = node_;
    ack.type = BpType::OpenAck;
    ack.transfer_id = open.transfer_id;
    ack.data.push_back(status);
    append_u16(ack.data, max_chunk);
    append_u64(ack.data, total_len);
    ack.data.push_back(0);  // CRC-32C mode
    link->send(encode_bp_frame(ack), nullptr);
  };

  if (direction != 0) {
    send_ack(4, 0, 0);
    return;
  }

  std::vector<std::uint8_t> file;
  {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto it = files_.find((static_cast<std::uint64_t>(session_id) << 16) | file_id);
    if (it == files_.end()) {
      send_ack(1, 0, 0);
      return;
    }
    file = it->second;
  }
  if (offset > file.size()) {
    send_ack(3, 0, 0);
    return;
  }
  const std::uint64_t available = file.size() - offset;
  const std::uint64_t total = length == 0 ? available : std::min(length, available);
  if (total > 64ull * 1024 * 1024) {
    send_ack(3, 0, 0);
    return;
  }

  send_ack(0, 1024, total);
  constexpr std::size_t chunk = 1024;
  std::uint32_t sequence = 0;
  for (std::uint64_t sent = 0; sent < total; sent += chunk) {
    const std::size_t count = static_cast<std::size_t>(std::min<std::uint64_t>(chunk, total - sent));
    BpFrame data;
    data.node = node_;
    data.type = BpType::Data;
    data.transfer_id = open.transfer_id;
    data.sequence = sequence++;
    data.data.assign(file.begin() + static_cast<std::ptrdiff_t>(offset + sent),
                     file.begin() + static_cast<std::ptrdiff_t>(offset + sent + count));
    if (!link->send(encode_bp_frame(data), nullptr)) return;
  }

  BpFrame close;
  close.node = node_;
  close.type = BpType::Close;
  close.transfer_id = open.transfer_id;
  close.sequence = sequence;
  const std::uint32_t crc = crc32c(file.data() + offset, static_cast<std::size_t>(total));
  append_u32(close.data, crc);
  link->send(encode_bp_frame(close), nullptr);
}

}  // namespace otl
