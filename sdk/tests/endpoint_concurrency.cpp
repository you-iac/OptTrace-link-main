#include <atomic>
#include <cstdint>
#include <iostream>
#include <mutex>
#include <thread>
#include <vector>

#include "otl/endpoint.hpp"

int main() {
  using namespace otl;
  auto pair = make_loopback_pair();
  Endpoint sender(pair.first, 1);
  Endpoint receiver(pair.second, 1);

  const std::vector<std::uint8_t> payload_a(2000, 0x11);
  const std::vector<std::uint8_t> payload_b(2000, 0x22);
  const std::uint32_t id_a = make_id(3, 0, kSvcWrite, 2, 1, 1);
  const std::uint32_t id_b = make_id(3, 0, kSvcWrite, 2, 2, 1);

  std::mutex mutex;
  std::vector<Message> received;
  std::thread receiver_thread([&] {
    for (int i = 0; i < 2; ++i) {
      std::string error;
      auto message = receiver.receive_message(5000, &error);
      if (!message) break;
      std::lock_guard<std::mutex> lock(mutex);
      received.push_back(std::move(*message));
    }
  });

  std::string error_a;
  std::string error_b;
  std::thread send_a([&] { sender.send_message(id_a, payload_a, 5000, &error_a); });
  std::thread send_b([&] { sender.send_message(id_b, payload_b, 5000, &error_b); });
  send_a.join();
  send_b.join();
  receiver_thread.join();

  bool ok = error_a.empty() && error_b.empty() && received.size() == 2;
  bool saw_a = false;
  bool saw_b = false;
  for (const auto& message : received) {
    if (message.id == id_a && message.payload == payload_a) saw_a = true;
    if (message.id == id_b && message.payload == payload_b) saw_b = true;
  }
  ok = ok && saw_a && saw_b;
  if (!ok) {
    std::cerr << "concurrent TP test failed: received=" << received.size()
              << " error_a=" << error_a << " error_b=" << error_b << "\n";
    return 1;
  }
  std::cout << "concurrent TP test: 2 interleaved messages reassembled\n";
  return 0;
}
