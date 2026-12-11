#pragma once

#include <chrono>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include "otl/export.hpp"
#include "otl/optional.hpp"
#include "otl/link.hpp"
#include "otl/protocol.hpp"

namespace otl {

struct Message {
  std::uint32_t id = 0;
  std::vector<std::uint8_t> payload;
};

struct TpSettings {
  std::uint8_t tx_block_size = 0;   // 0 = send all CFs, wait only for FC at start
  std::uint8_t tx_stmin_ms = 0;     // 0..0x7F ms, 0xF1..0xF9 = 100..900 us
  std::uint8_t rx_block_size = 4;   // FC BS advertised to the peer; 0 = no block wait
  std::uint8_t rx_stmin_ms = 0;     // FC STmin advertised to the peer
  int max_retries = 1;              // whole-message retries after FC timeout
  int n_bs_ms = 1000;               // sender waits for FC
  int n_cr_ms = 1000;               // receiver waits for next CF
};

class OTL_SDK_API Endpoint {
 public:
  Endpoint(std::shared_ptr<ILink> link, std::uint8_t node);

  // Send an application message using SF/FF+CF, waiting for FC when segmented.
  bool send_message(std::uint32_t id, const std::vector<std::uint8_t>& payload, int timeout_ms,
                    std::string* err);

  // Receive one complete application message, reassembling TP frames as needed.
  otl::optional<Message> receive_message(int timeout_ms, std::string* err);

  std::uint8_t node() const { return node_; }
  bool reconnect(std::string* err);

  // 原始帧钩子（调试抓包用）：tx=true 为发送，data/len 是完整 CP 帧（含帧头/CRC）。
  using RawFrameHook = std::function<void(bool tx, const std::uint8_t* data, std::size_t len)>;
  void set_raw_frame_hook(RawFrameHook hook) { raw_frame_hook_ = std::move(hook); }
  void close_link() { link_->close(); }
  void set_tp_settings(const TpSettings& settings) { settings_ = settings; }
  const TpSettings& tp_settings() const { return settings_; }

 private:
  struct Transfer {
    std::uint32_t total = 0;
    std::uint8_t next_sequence = 1;
    std::uint8_t since_fc = 0;
    std::chrono::steady_clock::time_point last_activity;
    std::vector<std::uint8_t> data;
  };

  struct FlowControl {
    std::uint8_t status = 0;
    std::uint8_t block_size = 0;
    std::uint8_t stmin = 0;
  };

  RawFrameHook raw_frame_hook_;
  bool receive_frame(Frame& frame, int timeout_ms, std::string* err);
  bool send_frame(std::uint32_t id, const std::vector<std::uint8_t>& tp, std::string* err);
  bool wait_for_fc(std::uint32_t id, int timeout_ms, FlowControl* fc, std::string* err);
  void handle_tp_frame(const Frame& frame, std::vector<Message>* completed);
  void expire_transfers();
  static void sleep_stmin(std::uint8_t stmin);

  std::shared_ptr<ILink> link_;
  std::uint8_t node_ = 1;
  std::unordered_map<std::uint32_t, Transfer> transfers_;
  std::deque<Message> message_inbox_;
  TpSettings settings_;
  std::mutex frame_send_mutex_;
  std::mutex receive_mutex_;
  std::unordered_map<std::uint32_t, FlowControl> fc_inbox_;
};

}  // namespace otl
