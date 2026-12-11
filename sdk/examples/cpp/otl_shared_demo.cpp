// C++ example linking the shared library (DLL/SO) using exported C++ APIs.
#include <cstdint>
#include <iostream>
#include <stdexcept>

#include "otl/client.hpp"
#include "otl/mock_device.hpp"

int main() {
  using namespace otl;
  try {
    auto pair = make_loopback_pair();
    MockDevice device(pair.second, 1);
    device.start();
    Client client(pair.first, 1);

    std::cout << "identity vendor=0x" << std::hex << client.identify().vendor_id
              << std::dec << "\n";
    std::cout << "exposure=" << client.get_exposure_us() << " us\n";
    client.set_exposure_us(1234);
    client.hello();
    const StartResult started = client.start_acquisition(0, "shared_demo");
    std::cout << "task=0x" << std::hex << started.task_id << std::dec << "\n";
    client.stop_acquisition();
    device.stop();
    return 0;
  } catch (const std::exception& error) {
    std::cerr << "shared example failed: " << error.what() << "\n";
    return 1;
  }
}
