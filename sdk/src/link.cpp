#include "otl/link.hpp"

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstring>
#include <deque>
#include <mutex>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#else
#include <arpa/inet.h>
#include <cerrno>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <termios.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace otl {

namespace {

// 监听/长连接 socket 设 CLOEXEC：避免 system()/fork 出来的子进程（例如 mount.ntfs
// 守护进程）继承监听 socket，导致程序重启后 bind 失败。
void set_close_on_exec(int fd) {
#ifdef _WIN32
  (void)fd;
#else
  if (fd < 0) return;
  const int flags = ::fcntl(fd, F_GETFD, 0);
  if (flags >= 0) ::fcntl(fd, F_SETFD, flags | FD_CLOEXEC);
#endif
}

}  // namespace
namespace {

struct LoopbackBus {
  std::mutex mutex;
  std::condition_variable cv;
  std::deque<std::vector<std::uint8_t>> queues[2];
};

class LoopbackLink final : public ILink {
 public:
  LoopbackLink(std::shared_ptr<LoopbackBus> bus, int inbox, int outbox)
      : bus_(std::move(bus)), inbox_(inbox), outbox_(outbox) {}

  bool send(const std::vector<std::uint8_t>& frame, std::string*) override {
    {
      std::lock_guard<std::mutex> lock(bus_->mutex);
      bus_->queues[outbox_].push_back(frame);
    }
    bus_->cv.notify_all();
    return true;
  }

  bool receive(std::vector<std::uint8_t>& frame, int timeout_ms, bool* timeout,
               std::string*) override {
    std::unique_lock<std::mutex> lock(bus_->mutex);
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);
    if (!bus_->cv.wait_until(lock, deadline, [&] { return !bus_->queues[inbox_].empty(); })) {
      if (timeout != nullptr) {
        *timeout = true;
      }
      return false;
    }
    frame = std::move(bus_->queues[inbox_].front());
    bus_->queues[inbox_].pop_front();
    return true;
  }

 private:
  std::shared_ptr<LoopbackBus> bus_;
  int inbox_ = 0;
  int outbox_ = 1;
};

#ifdef _WIN32
void ensure_winsock() {
  static std::once_flag once;
  std::call_once(once, [] {
    WSADATA data{};
    WSAStartup(MAKEWORD(2, 2), &data);
  });
}

std::string socket_error() {
  return "socket error " + std::to_string(WSAGetLastError());
}
#else
std::string socket_error() { return std::strerror(errno); }
#endif

}  // namespace

std::pair<std::shared_ptr<ILink>, std::shared_ptr<ILink>> make_loopback_pair() {
  auto bus = std::make_shared<LoopbackBus>();
  auto a = std::make_shared<LoopbackLink>(bus, 0, 1);
  auto b = std::make_shared<LoopbackLink>(bus, 1, 0);
  return {a, b};
}

struct UdpLink::Impl {
#ifdef _WIN32
  SOCKET sock = INVALID_SOCKET;
#else
  int sock = -1;
#endif
  sockaddr_in remote{};
  sockaddr_in peer{};
  bool has_remote = false;
  bool has_peer = false;
  bool bound = false;
  std::uint16_t local_port = 0;
};

UdpLink::UdpLink() : impl_(std::make_unique<Impl>()) {}

UdpLink::~UdpLink() {
  if (impl_ == nullptr) {
    return;
  }
#ifdef _WIN32
  if (impl_->sock != INVALID_SOCKET) {
    closesocket(impl_->sock);
  }
#else
  if (impl_->sock >= 0) {
    ::close(impl_->sock);
  }
#endif
}

std::shared_ptr<UdpLink> UdpLink::bind(std::uint16_t port, std::string* err) {
#ifdef _WIN32
  ensure_winsock();
#endif
  auto link = std::shared_ptr<UdpLink>(new UdpLink());
  auto& impl = *link->impl_;
#ifdef _WIN32
  impl.sock = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  if (impl.sock == INVALID_SOCKET) {
#else
  impl.sock = ::socket(AF_INET, SOCK_DGRAM, 0);
  if (impl.sock < 0) {
#endif
    if (err != nullptr) {
      *err = socket_error();
    }
    return nullptr;
  }
  set_close_on_exec(static_cast<int>(impl.sock));
  const int broadcast = 1;
  setsockopt(impl.sock, SOL_SOCKET, SO_BROADCAST,
             reinterpret_cast<const char*>(&broadcast), sizeof(broadcast));

  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_addr.s_addr = htonl(INADDR_ANY);
  addr.sin_port = htons(port);
#ifdef _WIN32
  if (::bind(impl.sock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == SOCKET_ERROR) {
#else
  if (::bind(impl.sock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
#endif
    if (err != nullptr) {
      *err = socket_error();
    }
    return nullptr;
  }

  sockaddr_in actual{};
#ifdef _WIN32
  int actual_len = sizeof(actual);
#else
  socklen_t actual_len = sizeof(actual);
#endif
  if (getsockname(impl.sock, reinterpret_cast<sockaddr*>(&actual), &actual_len) == 0) {
    impl.local_port = ntohs(actual.sin_port);
  }
  impl.bound = true;
  return link;
}

std::shared_ptr<UdpLink> UdpLink::connect(const std::string& host, std::uint16_t port,
                                          std::string* err) {
#ifdef _WIN32
  ensure_winsock();
#endif
  auto link = std::shared_ptr<UdpLink>(new UdpLink());
  auto& impl = *link->impl_;
#ifdef _WIN32
  impl.sock = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  if (impl.sock == INVALID_SOCKET) {
#else
  impl.sock = ::socket(AF_INET, SOCK_DGRAM, 0);
  if (impl.sock < 0) {
#endif
    if (err != nullptr) {
      *err = socket_error();
    }
    return nullptr;
  }
  set_close_on_exec(static_cast<int>(impl.sock));
  const int broadcast = 1;
  setsockopt(impl.sock, SOL_SOCKET, SO_BROADCAST,
             reinterpret_cast<const char*>(&broadcast), sizeof(broadcast));

  impl.remote.sin_family = AF_INET;
  impl.remote.sin_port = htons(port);
  if (inet_pton(AF_INET, host.c_str(), &impl.remote.sin_addr) != 1) {
    if (err != nullptr) {
      *err = "invalid IPv4 address: " + host;
    }
    return nullptr;
  }
  impl.has_remote = true;
  impl.peer = impl.remote;
  impl.has_peer = true;

  sockaddr_in local{};
  local.sin_family = AF_INET;
  local.sin_addr.s_addr = htonl(INADDR_ANY);
  local.sin_port = 0;
  ::bind(impl.sock, reinterpret_cast<sockaddr*>(&local), sizeof(local));
#ifdef _WIN32
  int local_len = sizeof(local);
#else
  socklen_t local_len = sizeof(local);
#endif
  if (getsockname(impl.sock, reinterpret_cast<sockaddr*>(&local), &local_len) == 0) {
    impl.local_port = ntohs(local.sin_port);
  }
  return link;
}

bool UdpLink::send(const std::vector<std::uint8_t>& frame, std::string* err) {
  if (!impl_->has_remote) {
    if (err != nullptr) {
      *err = "UDP peer address is not known yet";
    }
    return false;
  }
  const auto sent = ::sendto(impl_->sock, reinterpret_cast<const char*>(frame.data()),
                             static_cast<int>(frame.size()), 0,
                             reinterpret_cast<const sockaddr*>(&impl_->remote),
                             sizeof(impl_->remote));
  if (sent != static_cast<int>(frame.size())) {
    if (err != nullptr) {
      *err = socket_error();
    }
    return false;
  }
  return true;
}

bool UdpLink::receive(std::vector<std::uint8_t>& frame, int timeout_ms, bool* timeout,
                      std::string* err) {
  if (timeout != nullptr) {
    *timeout = false;
  }

#ifdef _WIN32
  fd_set read_set;
  FD_ZERO(&read_set);
  FD_SET(impl_->sock, &read_set);
  timeval tv{};
  tv.tv_sec = timeout_ms / 1000;
  tv.tv_usec = (timeout_ms % 1000) * 1000;
  const int ready = ::select(0, &read_set, nullptr, nullptr, &tv);
  if (ready == 0) {
    if (timeout != nullptr) {
      *timeout = true;
    }
    return false;
  }
  if (ready == SOCKET_ERROR) {
    if (err != nullptr) {
      *err = socket_error();
    }
    return false;
  }
#else
  pollfd pfd{};
  pfd.fd = impl_->sock;
  pfd.events = POLLIN;
  const int ready = ::poll(&pfd, 1, timeout_ms);
  if (ready == 0) {
    if (timeout != nullptr) {
      *timeout = true;
    }
    return false;
  }
  if (ready < 0) {
    if (err != nullptr) {
      *err = socket_error();
    }
    return false;
  }
#endif

  std::uint8_t buffer[2048];
  sockaddr_in from{};
#ifdef _WIN32
  int from_len = sizeof(from);
#else
  socklen_t from_len = sizeof(from);
#endif
  const int received = ::recvfrom(impl_->sock, reinterpret_cast<char*>(buffer), sizeof(buffer), 0,
                                  reinterpret_cast<sockaddr*>(&from), &from_len);
  if (received <= 0) {
    if (err != nullptr) {
      *err = socket_error();
    }
    return false;
  }
  impl_->peer = from;
  impl_->has_peer = true;
  if (impl_->bound) {
    impl_->remote = from;
    impl_->has_remote = true;
  }
  frame.assign(buffer, buffer + received);
  return true;
}

std::uint16_t UdpLink::local_port() const { return impl_->local_port; }

std::string UdpLink::peer_address() const {
  if (!impl_->has_peer) return {};
  char text[INET_ADDRSTRLEN]{};
  if (::inet_ntop(AF_INET, &impl_->peer.sin_addr, text, sizeof(text)) == nullptr) return {};
  return text;
}

std::uint16_t UdpLink::peer_port() const {
  return impl_->has_peer ? ntohs(impl_->peer.sin_port) : 0;
}

namespace {

std::intptr_t tcp_socket_create(std::string* err) {
#ifdef _WIN32
  ensure_winsock();
  SOCKET sock = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
  if (sock == INVALID_SOCKET) {
    if (err != nullptr) *err = socket_error();
    return -1;
  }
  return static_cast<std::intptr_t>(sock);
#else
  int sock = ::socket(AF_INET, SOCK_STREAM, 0);
  if (sock < 0) {
    if (err != nullptr) *err = socket_error();
    return -1;
  }
  set_close_on_exec(sock);
  return static_cast<std::intptr_t>(sock);
#endif
}

void tcp_socket_close(std::intptr_t sock) {
#ifdef _WIN32
  if (sock >= 0) closesocket(static_cast<SOCKET>(sock));
#else
  if (sock >= 0) close(static_cast<int>(sock));
#endif
}

int tcp_set_nodelay(std::intptr_t sock) {
  const int one = 1;
  return setsockopt(static_cast<int>(sock), IPPROTO_TCP, TCP_NODELAY,
                    reinterpret_cast<const char*>(&one), sizeof(one));
}

bool extract_stream_frame(std::vector<std::uint8_t>& buffer, std::vector<std::uint8_t>& out) {
  while (true) {
    std::size_t start = 0;
    while (start + 1 < buffer.size()) {
      if (buffer[start] == 0xA5 && (buffer[start + 1] == 0x5A || buffer[start + 1] == 0x5B)) {
        break;
      }
      ++start;
    }
    if (start + 1 >= buffer.size()) {
      // Keep a trailing 0xA5; drop everything else.
      if (!buffer.empty() && buffer.back() == 0xA5) {
        buffer.erase(buffer.begin(), buffer.end() - 1);
      } else {
        buffer.clear();
      }
      return false;
    }
    if (start > 0) {
      buffer.erase(buffer.begin(), buffer.begin() + static_cast<std::ptrdiff_t>(start));
    }

    if (buffer[0] == 0xA5 && buffer[1] == 0x5A) {
      if (buffer.size() < 8) return false;
      const std::uint8_t len = buffer[7];
      if (len < 1 || len > 64) {
        buffer.erase(buffer.begin());
        continue;
      }
      const std::size_t total = 10 + len;
      if (buffer.size() < total) return false;
      out.assign(buffer.begin(), buffer.begin() + static_cast<std::ptrdiff_t>(total));
      buffer.erase(buffer.begin(), buffer.begin() + static_cast<std::ptrdiff_t>(total));
      return true;
    }

    // A5 5B (BP): VER, NODE, TYPE, LEN(2)
    if (buffer.size() < 7) return false;
    const std::uint16_t len = static_cast<std::uint16_t>(buffer[5]) |
                              (static_cast<std::uint16_t>(buffer[6]) << 8);
    if (len > 4096) {
      buffer.erase(buffer.begin());
      continue;
    }
    const std::size_t total = 19 + len;
    if (buffer.size() < total) return false;
    out.assign(buffer.begin(), buffer.begin() + static_cast<std::ptrdiff_t>(total));
    buffer.erase(buffer.begin(), buffer.begin() + static_cast<std::ptrdiff_t>(total));
    return true;
  }
}

}  // namespace

struct TcpLink::Impl {
  std::intptr_t sock = -1;
  std::string host;
  std::uint16_t port = 0;
  std::vector<std::uint8_t> buffer;
};

TcpLink::TcpLink() : impl_(std::make_unique<Impl>()) {}

TcpLink::~TcpLink() {
  if (impl_ != nullptr) {
    tcp_socket_close(impl_->sock);
  }
}

std::shared_ptr<TcpLink> TcpLink::connect(const std::string& host, std::uint16_t port,
                                          std::string* err) {
  const std::intptr_t sock = tcp_socket_create(err);
  if (sock < 0) return nullptr;

  sockaddr_in remote{};
  remote.sin_family = AF_INET;
  remote.sin_port = htons(port);
  if (inet_pton(AF_INET, host.c_str(), &remote.sin_addr) != 1) {
    if (err != nullptr) *err = "invalid IPv4 address: " + host;
    tcp_socket_close(sock);
    return nullptr;
  }
  if (::connect(static_cast<int>(sock), reinterpret_cast<sockaddr*>(&remote), sizeof(remote)) != 0) {
    if (err != nullptr) *err = socket_error();
    tcp_socket_close(sock);
    return nullptr;
  }
  tcp_set_nodelay(sock);

  auto link = std::shared_ptr<TcpLink>(new TcpLink());
  link->impl_->sock = sock;
  link->impl_->host = host;
  link->impl_->port = port;
  return link;
}

bool TcpLink::reconnect(std::string* err) {
  close();
  if (impl_->host.empty() || impl_->port == 0) {
    if (err != nullptr) *err = "TCP link has no reconnect target";
    return false;
  }
  const std::intptr_t sock = tcp_socket_create(err);
  if (sock < 0) return false;
  sockaddr_in remote{};
  remote.sin_family = AF_INET;
  remote.sin_port = htons(impl_->port);
  if (inet_pton(AF_INET, impl_->host.c_str(), &remote.sin_addr) != 1) {
    if (err != nullptr) *err = "invalid IPv4 address: " + impl_->host;
    tcp_socket_close(sock);
    return false;
  }
  if (::connect(static_cast<int>(sock), reinterpret_cast<sockaddr*>(&remote), sizeof(remote)) != 0) {
    if (err != nullptr) *err = socket_error();
    tcp_socket_close(sock);
    return false;
  }
  tcp_set_nodelay(sock);
  impl_->sock = sock;
  impl_->buffer.clear();
  return true;
}

void TcpLink::close() {
  tcp_socket_close(impl_->sock);
  impl_->sock = -1;
  impl_->buffer.clear();
}

bool TcpLink::send(const std::vector<std::uint8_t>& frame, std::string* err) {
  if (impl_->sock < 0) {
    if (err != nullptr) *err = "TCP socket is not connected";
    return false;
  }
  std::size_t offset = 0;
  while (offset < frame.size()) {
    const int sent = ::send(static_cast<int>(impl_->sock),
                            reinterpret_cast<const char*>(frame.data() + offset),
                            static_cast<int>(frame.size() - offset), 0);
    if (sent <= 0) {
      if (err != nullptr) *err = socket_error();
      return false;
    }
    offset += static_cast<std::size_t>(sent);
  }
  return true;
}

bool TcpLink::send_bytes(const std::vector<std::uint8_t>& bytes, std::string* err) {
  if (impl_->sock < 0) {
    if (err != nullptr) *err = "TCP socket is not connected";
    return false;
  }
  std::size_t offset = 0;
  while (offset < bytes.size()) {
    const int sent = ::send(static_cast<int>(impl_->sock),
                            reinterpret_cast<const char*>(bytes.data() + offset),
                            static_cast<int>(bytes.size() - offset), 0);
    if (sent <= 0) {
      if (err != nullptr) *err = socket_error();
      return false;
    }
    offset += static_cast<std::size_t>(sent);
  }
  return true;
}

bool TcpLink::receive_bytes(std::vector<std::uint8_t>& bytes, int timeout_ms, bool* timeout,
                            std::string* err) {
  if (timeout != nullptr) *timeout = false;
  const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);
  while (true) {
    const auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(
                               deadline - std::chrono::steady_clock::now())
                               .count();
    if (remaining <= 0) {
      if (timeout != nullptr) *timeout = true;
      return false;
    }
#ifdef _WIN32
    fd_set read_set;
    FD_ZERO(&read_set);
    FD_SET(static_cast<SOCKET>(impl_->sock), &read_set);
    timeval tv{};
    tv.tv_sec = static_cast<long>(remaining / 1000);
    tv.tv_usec = static_cast<long>((remaining % 1000) * 1000);
    const int ready = ::select(0, &read_set, nullptr, nullptr, &tv);
    if (ready == 0) {
      if (timeout != nullptr) *timeout = true;
      return false;
    }
    if (ready == SOCKET_ERROR) {
      if (err != nullptr) *err = socket_error();
      return false;
    }
#else
    pollfd pfd{};
    pfd.fd = static_cast<int>(impl_->sock);
    pfd.events = POLLIN;
    const int ready = ::poll(&pfd, 1, static_cast<int>(remaining));
    if (ready == 0) {
      if (timeout != nullptr) *timeout = true;
      return false;
    }
    if (ready < 0) {
      if (err != nullptr) *err = socket_error();
      return false;
    }
#endif
    std::uint8_t chunk[4096];
    const int received = ::recv(static_cast<int>(impl_->sock), reinterpret_cast<char*>(chunk),
                                sizeof(chunk), 0);
    if (received <= 0) {
      if (err != nullptr) *err = "TCP connection closed";
      return false;
    }
    bytes.assign(chunk, chunk + received);
    return true;
  }
}

bool TcpLink::receive(std::vector<std::uint8_t>& frame, int timeout_ms, bool* timeout,
                      std::string* err) {
  if (timeout != nullptr) *timeout = false;
  if (extract_stream_frame(impl_->buffer, frame)) return true;

  const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);
  while (true) {
    const auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(
                               deadline - std::chrono::steady_clock::now())
                               .count();
    if (remaining <= 0) {
      if (timeout != nullptr) *timeout = true;
      return false;
    }

#ifdef _WIN32
    fd_set read_set;
    FD_ZERO(&read_set);
    FD_SET(static_cast<SOCKET>(impl_->sock), &read_set);
    timeval tv{};
    tv.tv_sec = static_cast<long>(remaining / 1000);
    tv.tv_usec = static_cast<long>((remaining % 1000) * 1000);
    const int ready = ::select(0, &read_set, nullptr, nullptr, &tv);
    if (ready == 0) {
      if (timeout != nullptr) *timeout = true;
      return false;
    }
    if (ready == SOCKET_ERROR) {
      if (err != nullptr) *err = socket_error();
      return false;
    }
#else
    pollfd pfd{};
    pfd.fd = static_cast<int>(impl_->sock);
    pfd.events = POLLIN;
    const int ready = ::poll(&pfd, 1, static_cast<int>(remaining));
    if (ready == 0) {
      if (timeout != nullptr) *timeout = true;
      return false;
    }
    if (ready < 0) {
      if (err != nullptr) *err = socket_error();
      return false;
    }
#endif

    std::uint8_t chunk[4096];
    const int received = ::recv(static_cast<int>(impl_->sock), reinterpret_cast<char*>(chunk),
                                sizeof(chunk), 0);
    if (received <= 0) {
      if (err != nullptr) *err = "TCP connection closed";
      return false;
    }
    impl_->buffer.insert(impl_->buffer.end(), chunk, chunk + received);
    if (extract_stream_frame(impl_->buffer, frame)) return true;
  }
}

struct TcpListener::Impl {
  std::intptr_t sock = -1;
  std::uint16_t local_port = 0;
};

TcpListener::TcpListener() : impl_(std::make_unique<Impl>()) {}

TcpListener::~TcpListener() {
  if (impl_ != nullptr) tcp_socket_close(impl_->sock);
}

std::shared_ptr<TcpListener> TcpListener::bind(std::uint16_t port, std::string* err) {
  const std::intptr_t sock = tcp_socket_create(err);
  if (sock < 0) return nullptr;

  const int one = 1;
  set_close_on_exec(static_cast<int>(sock));
  setsockopt(static_cast<int>(sock), SOL_SOCKET, SO_REUSEADDR,
             reinterpret_cast<const char*>(&one), sizeof(one));

  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_addr.s_addr = htonl(INADDR_ANY);
  addr.sin_port = htons(port);
  if (::bind(static_cast<int>(sock), reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
    if (err != nullptr) *err = socket_error();
    tcp_socket_close(sock);
    return nullptr;
  }
  if (::listen(static_cast<int>(sock), 4) != 0) {
    if (err != nullptr) *err = socket_error();
    tcp_socket_close(sock);
    return nullptr;
  }

  auto listener = std::shared_ptr<TcpListener>(new TcpListener());
  listener->impl_->sock = sock;
  sockaddr_in actual{};
#ifdef _WIN32
  int actual_len = sizeof(actual);
#else
  socklen_t actual_len = sizeof(actual);
#endif
  if (getsockname(static_cast<int>(sock), reinterpret_cast<sockaddr*>(&actual), &actual_len) == 0) {
    listener->impl_->local_port = ntohs(actual.sin_port);
  }
  return listener;
}

std::shared_ptr<TcpLink> TcpListener::accept(int timeout_ms, std::string* err) {
  if (impl_->sock < 0) {
    if (err != nullptr) *err = "TCP listener is closed";
    return nullptr;
  }

#ifdef _WIN32
  fd_set read_set;
  FD_ZERO(&read_set);
  FD_SET(static_cast<SOCKET>(impl_->sock), &read_set);
  timeval tv{};
  tv.tv_sec = timeout_ms / 1000;
  tv.tv_usec = (timeout_ms % 1000) * 1000;
  const int ready = ::select(0, &read_set, nullptr, nullptr, &tv);
  if (ready <= 0) return nullptr;
#else
  pollfd pfd{};
  pfd.fd = static_cast<int>(impl_->sock);
  pfd.events = POLLIN;
  const int ready = ::poll(&pfd, 1, timeout_ms);
  if (ready <= 0) return nullptr;
#endif

  sockaddr_in peer{};
#ifdef _WIN32
  int peer_len = sizeof(peer);
#else
  socklen_t peer_len = sizeof(peer);
#endif
#ifdef _WIN32
  const SOCKET accepted = ::accept(static_cast<SOCKET>(impl_->sock),
                                   reinterpret_cast<sockaddr*>(&peer), &peer_len);
  if (accepted == INVALID_SOCKET) return nullptr;
#else
  const int accepted = ::accept(static_cast<int>(impl_->sock),
                                reinterpret_cast<sockaddr*>(&peer), &peer_len);
  if (accepted < 0) return nullptr;
#endif
  tcp_set_nodelay(static_cast<std::intptr_t>(accepted));
#ifndef _WIN32
  set_close_on_exec(accepted);
#endif
  auto link = std::shared_ptr<TcpLink>(new TcpLink());
  link->impl_->sock = static_cast<std::intptr_t>(accepted);
  return link;
}

std::uint16_t TcpListener::local_port() const { return impl_->local_port; }


struct SerialLink::Impl {
#ifdef _WIN32
  HANDLE handle = INVALID_HANDLE_VALUE;
#else
  int fd = -1;
#endif
  std::string path;
  SerialConfig config;
  std::vector<std::uint8_t> buffer;
};

SerialLink::SerialLink() : impl_(std::make_unique<Impl>()) {}

SerialLink::~SerialLink() { close(); }

std::uint32_t SerialLink::baud() const { return impl_->config.baud; }

#ifdef _WIN32

bool SerialLink::open_impl(Impl& impl, std::string* err) {
  HANDLE handle = ::CreateFileA(impl.path.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr,
                                OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (handle == INVALID_HANDLE_VALUE) {
    if (err != nullptr) *err = "cannot open serial port " + impl.path + " (error " +
                               std::to_string(::GetLastError()) + ")";
    return false;
  }
  DCB dcb{};
  dcb.DCBlength = sizeof(dcb);
  if (!::GetCommState(handle, &dcb)) {
    if (err != nullptr) *err = "GetCommState failed";
    ::CloseHandle(handle);
    return false;
  }
  dcb.BaudRate = impl.config.baud;
  dcb.ByteSize = impl.config.data_bits;
  dcb.Parity = impl.config.parity == 1 ? ODDPARITY
               : impl.config.parity == 2 ? EVENPARITY
                                          : NOPARITY;
  dcb.fParity = impl.config.parity != 0 ? TRUE : FALSE;
  dcb.StopBits = impl.config.stop_bits == 2 ? TWOSTOPBITS : ONESTOPBIT;
  dcb.fBinary = TRUE;
  dcb.fOutxCtsFlow = impl.config.flow == 1 ? TRUE : FALSE;
  dcb.fRtsControl = impl.config.flow == 1 ? RTS_CONTROL_HANDSHAKE : RTS_CONTROL_ENABLE;
  dcb.fOutX = FALSE;
  dcb.fInX = FALSE;
  dcb.fDtrControl = DTR_CONTROL_ENABLE;
  if (!::SetCommState(handle, &dcb)) {
    if (err != nullptr) *err = "SetCommState failed";
    ::CloseHandle(handle);
    return false;
  }
  ::SetupComm(handle, 4096, 4096);
  COMMTIMEOUTS timeouts{};
  timeouts.ReadIntervalTimeout = 20;
  timeouts.ReadTotalTimeoutConstant = 20;
  timeouts.ReadTotalTimeoutMultiplier = 0;
  timeouts.WriteTotalTimeoutConstant = 200;
  timeouts.WriteTotalTimeoutMultiplier = 0;
  ::SetCommTimeouts(handle, &timeouts);
  impl.handle = handle;
  return true;
}

std::shared_ptr<SerialLink> SerialLink::open(const std::string& path, const SerialConfig& config,
                                             std::string* err) {
  auto link = std::shared_ptr<SerialLink>(new SerialLink());
  link->impl_->path = path;
  link->impl_->config = config;
  if (!open_impl(*link->impl_, err)) return nullptr;
  return link;
}

void SerialLink::close() {
  if (impl_->handle != INVALID_HANDLE_VALUE) {
    ::CloseHandle(impl_->handle);
    impl_->handle = INVALID_HANDLE_VALUE;
  }
  impl_->buffer.clear();
}

bool SerialLink::reconnect(std::string* err) {
  close();
  return open_impl(*impl_, err);
}

bool SerialLink::send(const std::vector<std::uint8_t>& frame, std::string* err) {
  if (impl_->handle == INVALID_HANDLE_VALUE) {
    if (err != nullptr) *err = "serial port is not open";
    return false;
  }
  std::size_t offset = 0;
  while (offset < frame.size()) {
    DWORD written = 0;
    if (!::WriteFile(impl_->handle, frame.data() + offset,
                     static_cast<DWORD>(frame.size() - offset), &written, nullptr) ||
        written == 0) {
      if (err != nullptr) *err = "serial write failed (error " +
                                 std::to_string(::GetLastError()) + ")";
      return false;
    }
    offset += written;
  }
  return true;
}

bool SerialLink::receive(std::vector<std::uint8_t>& frame, int timeout_ms, bool* timeout,
                         std::string* err) {
  if (timeout != nullptr) *timeout = false;
  if (extract_stream_frame(impl_->buffer, frame)) return true;
  const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);
  while (std::chrono::steady_clock::now() < deadline) {
    std::uint8_t chunk[4096];
    DWORD received = 0;
    if (!::ReadFile(impl_->handle, chunk, sizeof(chunk), &received, nullptr)) {
      const DWORD code = ::GetLastError();
      if (code == ERROR_OPERATION_ABORTED || code == ERROR_TIMEOUT) continue;
      if (err != nullptr) *err = "serial read failed (error " + std::to_string(code) + ")";
      return false;
    }
    if (received == 0) {
      ::Sleep(1);
      continue;
    }
    impl_->buffer.insert(impl_->buffer.end(), chunk, chunk + received);
    if (extract_stream_frame(impl_->buffer, frame)) return true;
  }
  if (timeout != nullptr) *timeout = true;
  return false;
}

#else  // POSIX

namespace {

speed_t serial_speed(std::uint32_t baud, bool* ok) {
  *ok = true;
  switch (baud) {
    case 9600: return B9600;
    case 19200: return B19200;
    case 38400: return B38400;
    case 57600: return B57600;
    case 115200: return B115200;
    case 230400: return B230400;
    case 460800: return B460800;
#ifdef B921600
    case 921600: return B921600;
#endif
#ifdef B1000000
    case 1000000: return B1000000;
#endif
#ifdef B1500000
    case 1500000: return B1500000;
#endif
#ifdef B2000000
    case 2000000: return B2000000;
#endif
#ifdef B3000000
    case 3000000: return B3000000;
#endif
#ifdef B4000000
    case 4000000: return B4000000;
#endif
    default: *ok = false; return B115200;
  }
}

}  // namespace

bool SerialLink::open_impl(Impl& impl, std::string* err) {
  const int fd = ::open(impl.path.c_str(), O_RDWR | O_NOCTTY | O_NONBLOCK);
  if (fd < 0) {
    if (err != nullptr) *err = "cannot open serial port " + impl.path + ": " + std::strerror(errno);
    return false;
  }
  termios tio{};
  if (::tcgetattr(fd, &tio) != 0) {
    if (err != nullptr) *err = "tcgetattr failed: " + std::string(std::strerror(errno));
    ::close(fd);
    return false;
  }
  ::cfmakeraw(&tio);
  tio.c_cflag |= CLOCAL | CREAD;
  tio.c_cflag &= ~CSIZE;
  switch (impl.config.data_bits) {
    case 5: tio.c_cflag |= CS5; break;
    case 6: tio.c_cflag |= CS6; break;
    case 7: tio.c_cflag |= CS7; break;
    default: tio.c_cflag |= CS8; break;
  }
  tio.c_cflag &= ~(PARENB | PARODD);
  if (impl.config.parity == 1) tio.c_cflag |= PARENB | PARODD;
  if (impl.config.parity == 2) tio.c_cflag |= PARENB;
  tio.c_cflag &= ~CSTOPB;
  if (impl.config.stop_bits == 2) tio.c_cflag |= CSTOPB;
#ifdef CRTSCTS
  tio.c_cflag &= ~CRTSCTS;
  if (impl.config.flow == 1) tio.c_cflag |= CRTSCTS;
#endif
  tio.c_cc[VMIN] = 0;
  tio.c_cc[VTIME] = 0;
  bool speed_ok = false;
  const speed_t speed = serial_speed(impl.config.baud, &speed_ok);
  if (!speed_ok) {
    if (err != nullptr) *err = "unsupported serial baud rate";
    ::close(fd);
    return false;
  }
  ::cfsetispeed(&tio, speed);
  ::cfsetospeed(&tio, speed);
  if (::tcsetattr(fd, TCSANOW, &tio) != 0) {
    if (err != nullptr) *err = "tcsetattr failed: " + std::string(std::strerror(errno));
    ::close(fd);
    return false;
  }
  impl.fd = fd;
  return true;
}

std::shared_ptr<SerialLink> SerialLink::open(const std::string& path, const SerialConfig& config,
                                             std::string* err) {
  auto link = std::shared_ptr<SerialLink>(new SerialLink());
  link->impl_->path = path;
  link->impl_->config = config;
  if (!open_impl(*link->impl_, err)) return nullptr;
  return link;
}

void SerialLink::close() {
  if (impl_->fd >= 0) {
    ::close(impl_->fd);
    impl_->fd = -1;
  }
  impl_->buffer.clear();
}

bool SerialLink::reconnect(std::string* err) {
  close();
  return open_impl(*impl_, err);
}

bool SerialLink::send(const std::vector<std::uint8_t>& frame, std::string* err) {
  if (impl_->fd < 0) {
    if (err != nullptr) *err = "serial port is not open";
    return false;
  }
  std::size_t offset = 0;
  while (offset < frame.size()) {
    const ssize_t written = ::write(impl_->fd, frame.data() + offset, frame.size() - offset);
    if (written < 0) {
      if (errno == EAGAIN || errno == EWOULDBLOCK) {
        pollfd pfd{};
        pfd.fd = impl_->fd;
        pfd.events = POLLOUT;
        ::poll(&pfd, 1, 100);
        continue;
      }
      if (err != nullptr) *err = "serial write failed: " + std::string(std::strerror(errno));
      return false;
    }
    offset += static_cast<std::size_t>(written);
  }
  return true;
}

bool SerialLink::receive(std::vector<std::uint8_t>& frame, int timeout_ms, bool* timeout,
                         std::string* err) {
  if (timeout != nullptr) *timeout = false;
  if (extract_stream_frame(impl_->buffer, frame)) return true;
  const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);
  while (std::chrono::steady_clock::now() < deadline) {
    const auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(
                               deadline - std::chrono::steady_clock::now())
                               .count();
    pollfd pfd{};
    pfd.fd = impl_->fd;
    pfd.events = POLLIN;
    const int ready = ::poll(&pfd, 1, static_cast<int>(std::max<long long>(1, remaining)));
    if (ready <= 0) continue;
    std::uint8_t chunk[4096];
    const ssize_t received = ::read(impl_->fd, chunk, sizeof(chunk));
    if (received < 0) {
      if (errno == EAGAIN || errno == EWOULDBLOCK) continue;
      if (err != nullptr) *err = "serial read failed: " + std::string(std::strerror(errno));
      return false;
    }
    if (received == 0) continue;
    impl_->buffer.insert(impl_->buffer.end(), chunk, chunk + received);
    if (extract_stream_frame(impl_->buffer, frame)) return true;
  }
  if (timeout != nullptr) *timeout = true;
  return false;
}

#endif  // _WIN32

namespace {

struct VirtualSerialBus {
  std::mutex mutex;
  std::condition_variable cv;
  std::deque<std::uint8_t> queues[2];
};

class VirtualSerialLink final : public ILink {
 public:
  VirtualSerialLink(std::shared_ptr<VirtualSerialBus> bus, int inbox, int outbox)
      : bus_(std::move(bus)), inbox_(inbox), outbox_(outbox) {}

  bool send(const std::vector<std::uint8_t>& frame, std::string*) override {
    {
      std::lock_guard<std::mutex> lock(bus_->mutex);
      bus_->queues[outbox_].insert(bus_->queues[outbox_].end(), frame.begin(), frame.end());
    }
    bus_->cv.notify_all();
    return true;
  }

  bool receive(std::vector<std::uint8_t>& frame, int timeout_ms, bool* timeout,
               std::string*) override {
    if (timeout != nullptr) *timeout = false;
    if (extract_stream_frame(buffer_, frame)) return true;
    std::unique_lock<std::mutex> lock(bus_->mutex);
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);
    while (true) {
      if (!bus_->queues[inbox_].empty()) {
        buffer_.insert(buffer_.end(), bus_->queues[inbox_].begin(), bus_->queues[inbox_].end());
        bus_->queues[inbox_].clear();
        lock.unlock();
        if (extract_stream_frame(buffer_, frame)) return true;
        lock.lock();
      }
      if (bus_->cv.wait_until(lock, deadline) == std::cv_status::timeout) {
        if (timeout != nullptr) *timeout = true;
        return false;
      }
    }
  }

 private:
  std::shared_ptr<VirtualSerialBus> bus_;
  int inbox_ = 0;
  int outbox_ = 1;
  std::vector<std::uint8_t> buffer_;
};

}  // namespace

std::pair<std::shared_ptr<ILink>, std::shared_ptr<ILink>> make_virtual_serial_pair() {
  auto bus = std::make_shared<VirtualSerialBus>();
  return {std::make_shared<VirtualSerialLink>(bus, 0, 1),
          std::make_shared<VirtualSerialLink>(bus, 1, 0)};
}

}  // namespace otl
