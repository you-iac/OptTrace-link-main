#include "otl/endpoint.hpp"

#include <algorithm>
#include <chrono>
#include <thread>

namespace otl {

Endpoint::Endpoint(std::shared_ptr<ILink> link, std::uint8_t node)
    : link_(std::move(link)), node_(node) {}

bool Endpoint::reconnect(std::string* err) {
  transfers_.clear();
  message_inbox_.clear();
  return link_->reconnect(err);
}

bool Endpoint::receive_frame(Frame& frame, int timeout_ms, std::string* err) {
  const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);
  while (true) {
    const auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(
                               deadline - std::chrono::steady_clock::now())
                               .count();
    if (remaining <= 0) {
      if (err != nullptr) {
        *err = "receive timeout";
      }
      return false;
    }
    std::vector<std::uint8_t> raw;
    bool timeout = false;
    if (!link_->receive(raw, static_cast<int>(remaining), &timeout, err)) {
      if (timeout && err != nullptr) {
        *err = "receive timeout";
      }
      return false;
    }
    if (raw_frame_hook_) raw_frame_hook_(false, raw.data(), raw.size());
    auto decoded = decode_frame(raw.data(), raw.size());
    if (!decoded) {
      continue;  // ignore malformed frame, keep waiting until deadline
    }
    frame = std::move(*decoded);
    return true;
  }
}

bool Endpoint::send_frame(std::uint32_t id, const std::vector<std::uint8_t>& tp,
                          std::string* err) {
  std::lock_guard<std::mutex> lock(frame_send_mutex_);
  const auto bytes = encode_frame(id, tp);
  if (raw_frame_hook_) raw_frame_hook_(true, bytes.data(), bytes.size());
  return link_->send(bytes, err);
}

void Endpoint::sleep_stmin(std::uint8_t stmin) {
  if (stmin == 0) return;
  if (stmin >= 0xF1 && stmin <= 0xF9) {
    std::this_thread::sleep_for(std::chrono::microseconds((stmin - 0xF0) * 100));
  } else if (stmin <= 0x7F) {
    std::this_thread::sleep_for(std::chrono::milliseconds(stmin));
  }
}

void Endpoint::expire_transfers() {
  const auto now = std::chrono::steady_clock::now();
  for (auto it = transfers_.begin(); it != transfers_.end();) {
    const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                             now - it->second.last_activity)
                             .count();
    if (elapsed > settings_.n_cr_ms) {
      it = transfers_.erase(it);
    } else {
      ++it;
    }
  }
}

void Endpoint::handle_tp_frame(const Frame& frame, std::vector<Message>* completed) {
  const TpFrame tp = parse_tp(frame.tp);
  switch (tp.type) {
    case TpFrame::Type::Single:
      completed->push_back(Message{frame.id, tp.data});
      return;
    case TpFrame::Type::First: {
      if (tp.total_length == 0 || tp.total_length > kMaxMessageSize) {
        transfers_.erase(frame.id);
        return;
      }
      Transfer transfer;
      transfer.total = tp.total_length;
      transfer.next_sequence = 1;
      transfer.since_fc = 0;
      transfer.last_activity = std::chrono::steady_clock::now();
      transfer.data = tp.data;
      if (transfer.data.size() >= transfer.total) {
        transfer.data.resize(transfer.total);
        completed->push_back(Message{frame.id, std::move(transfer.data)});
        transfers_.erase(frame.id);
        return;
      }
      // A duplicate FF resets the partial message; this is also how a sender
      // retries after a lost FC.
      transfers_[frame.id] = std::move(transfer);
      const auto fc = make_flow_control(0, settings_.rx_block_size, settings_.rx_stmin_ms);
      std::string ignored;
      // FC travels opposite to the segmented message: toggle DIR, keep SVC/GRP/OBJ/NODE.
      {
      const auto bytes = encode_frame(frame.id ^ (1u << 25), fc);
      if (raw_frame_hook_) raw_frame_hook_(true, bytes.data(), bytes.size());
      link_->send(bytes, &ignored);
    }
      return;
    }
    case TpFrame::Type::Consecutive: {
      auto it = transfers_.find(frame.id);
      if (it == transfers_.end()) {
        return;
      }
      Transfer& transfer = it->second;
      if (tp.sequence != transfer.next_sequence) {
        transfers_.erase(it);
        return;
      }
      transfer.data.insert(transfer.data.end(), tp.data.begin(), tp.data.end());
      if (transfer.data.size() > transfer.total) {
        transfers_.erase(it);
        return;
      }
      transfer.next_sequence = static_cast<std::uint8_t>((transfer.next_sequence + 1) & 0x0F);
      ++transfer.since_fc;
      transfer.last_activity = std::chrono::steady_clock::now();
      if (transfer.data.size() == transfer.total) {
        Message message{frame.id, std::move(transfer.data)};
        transfers_.erase(it);
        completed->push_back(std::move(message));
        return;
      }
      if (settings_.rx_block_size != 0 && transfer.since_fc >= settings_.rx_block_size) {
        transfer.since_fc = 0;
        const auto fc = make_flow_control(0, settings_.rx_block_size, settings_.rx_stmin_ms);
        std::string ignored;
        {
      const auto bytes = encode_frame(frame.id ^ (1u << 25), fc);
      if (raw_frame_hook_) raw_frame_hook_(true, bytes.data(), bytes.size());
      link_->send(bytes, &ignored);
    }
      }
      return;
    }
    case TpFrame::Type::FlowControl:
    default:
      return;
  }
}

bool Endpoint::wait_for_fc(std::uint32_t id, int timeout_ms, FlowControl* fc, std::string* err) {
  const std::uint32_t expected_fc_id = id ^ (1u << 25);
  const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);
  while (true) {
    {
      std::lock_guard<std::mutex> lock(receive_mutex_);
      const auto cached = fc_inbox_.find(expected_fc_id);
      if (cached != fc_inbox_.end()) {
        if (fc != nullptr) *fc = cached->second;
        fc_inbox_.erase(cached);
        return true;
      }
    }
    const auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(
                               deadline - std::chrono::steady_clock::now())
                               .count();
    if (remaining <= 0) {
      if (err != nullptr) *err = "timeout waiting for flow control";
      return false;
    }

    std::lock_guard<std::mutex> lock(receive_mutex_);
    const auto cached = fc_inbox_.find(expected_fc_id);
    if (cached != fc_inbox_.end()) {
      if (fc != nullptr) *fc = cached->second;
      fc_inbox_.erase(cached);
      return true;
    }
    Frame frame;
    if (!receive_frame(frame, static_cast<int>(remaining), err)) {
      return false;
    }
    const TpFrame tp = parse_tp(frame.tp);
    if (tp.type == TpFrame::Type::FlowControl) {
      FlowControl incoming;
      incoming.status = tp.flow_status;
      incoming.block_size = tp.block_size;
      incoming.stmin = tp.stmin;
      if (frame.id == expected_fc_id) {
        if (incoming.status == 0) {
          if (fc != nullptr) *fc = incoming;
          return true;
        }
        if (incoming.status == 1) {
          continue;  // WAIT
        }
        if (err != nullptr) *err = "flow control overflow";
        return false;
      }
      fc_inbox_[frame.id] = incoming;
      continue;
    }
    std::vector<Message> completed;
    handle_tp_frame(frame, &completed);
    for (auto& message : completed) {
      message_inbox_.push_back(std::move(message));
    }
  }
}

bool Endpoint::send_message(std::uint32_t id, const std::vector<std::uint8_t>& payload,
                            int timeout_ms, std::string* err) {
  std::vector<std::vector<std::uint8_t>> segments;
  try {
    segments = segment_message(payload);
  } catch (const std::exception& exc) {
    if (err != nullptr) {
      *err = exc.what();
    }
    return false;
  }
  if (segments.empty()) {
    if (err != nullptr) {
      *err = "no segments generated";
    }
    return false;
  }

  if (segments.size() == 1) {
    return send_frame(id, segments[0], err);
  }

  const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);
  auto remaining_ms = [&]() {
    return static_cast<int>(std::chrono::duration_cast<std::chrono::milliseconds>(
                                deadline - std::chrono::steady_clock::now())
                                .count());
  };
  const int attempts = std::max(1, settings_.max_retries + 1);
  for (int attempt = 0; attempt < attempts; ++attempt) {
    if (remaining_ms() <= 0) break;
    if (!send_frame(id, segments[0], err)) {
      return false;
    }

    FlowControl fc;
    const int fc_timeout = std::min(settings_.n_bs_ms, remaining_ms());
    if (!wait_for_fc(id, fc_timeout, &fc, err)) {
      if (attempt + 1 < attempts) continue;
      return false;
    }
    if (fc.status != 0) {
      if (err != nullptr) *err = "flow control rejected";
      return false;
    }

    std::uint8_t block_size = fc.block_size;
    std::uint8_t stmin = fc.stmin;
    std::uint8_t since_fc = 0;
    bool block_ok = true;
    for (std::size_t i = 1; i < segments.size(); ++i) {
      if (i > 1) sleep_stmin(stmin);
      if (!send_frame(id, segments[i], err)) {
        return false;
      }
      ++since_fc;
      if (block_size != 0 && since_fc >= block_size && i + 1 < segments.size()) {
        const int block_timeout = std::min(settings_.n_bs_ms, remaining_ms());
        if (block_timeout <= 0 || !wait_for_fc(id, block_timeout, &fc, err)) {
          block_ok = false;
          break;
        }
        if (fc.status != 0) {
          if (err != nullptr) *err = "flow control rejected";
          return false;
        }
        block_size = fc.block_size;
        stmin = fc.stmin;
        since_fc = 0;
      }
    }
    if (block_ok) return true;
  }

  if (err != nullptr) *err = "TP retries exhausted";
  return false;
}

otl::optional<Message> Endpoint::receive_message(int timeout_ms, std::string* err) {
  if (!message_inbox_.empty()) {
    Message message = std::move(message_inbox_.front());
    message_inbox_.pop_front();
    return message;
  }

  const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);
  while (true) {
    {
      std::lock_guard<std::mutex> lock(receive_mutex_);
      expire_transfers();
    }
    if (!message_inbox_.empty()) {
      Message message = std::move(message_inbox_.front());
      message_inbox_.pop_front();
      return message;
    }
    const auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(
                               deadline - std::chrono::steady_clock::now())
                               .count();
    if (remaining <= 0) {
      if (err != nullptr) {
        *err = "receive timeout";
      }
      return otl::nullopt;
    }
    Frame frame;
    {
      std::lock_guard<std::mutex> lock(receive_mutex_);
      if (!receive_frame(frame, static_cast<int>(remaining), err)) {
        return otl::nullopt;
      }
    }
    const TpFrame tp = parse_tp(frame.tp);
    if (tp.type == TpFrame::Type::FlowControl) {
      continue;
    }
    std::vector<Message> completed;
    {
      std::lock_guard<std::mutex> lock(receive_mutex_);
      handle_tp_frame(frame, &completed);
    }
    if (!completed.empty()) {
      for (std::size_t i = 1; i < completed.size(); ++i) {
        message_inbox_.push_back(std::move(completed[i]));
      }
      return completed.front();
    }
  }
}

}  // namespace otl
