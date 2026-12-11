#include "otl/rtsp.hpp"

#include <algorithm>
#include <chrono>
#include <sstream>
#include <string>

namespace otl {
namespace {

std::string cseq_of(const std::string& request) {
  const std::string key = "CSeq:";
  const auto pos = request.find(key);
  if (pos == std::string::npos) return "0";
  const auto start = pos + key.size();
  const auto end = request.find("\r\n", start);
  std::string value = request.substr(start, end == std::string::npos ? std::string::npos : end - start);
  while (!value.empty() && (value.front() == ' ' || value.front() == '\t')) value.erase(value.begin());
  while (!value.empty() && (value.back() == ' ' || value.back() == '\t')) value.pop_back();
  return value.empty() ? "0" : value;
}

std::string method_of(const std::string& request) {
  const auto end = request.find(' ');
  return end == std::string::npos ? std::string() : request.substr(0, end);
}

std::string response(const std::string& cseq, const std::string& extra,
                     const std::string& body = std::string()) {
  std::ostringstream out;
  out << "RTSP/1.0 200 OK\r\n"
      << "CSeq: " << cseq << "\r\n"
      << "Server: OptTrace-Link-Test/0.6\r\n";
  if (!extra.empty()) out << extra;
  if (!body.empty()) out << "Content-Length: " << body.size() << "\r\n";
  out << "\r\n" << body;
  return out.str();
}

}  // namespace

RtspServer::RtspServer(std::shared_ptr<TcpListener> listener) : listener_(std::move(listener)) {}

RtspServer::~RtspServer() {
  stop_.store(true);
  if (thread_.joinable()) thread_.join();
}

std::shared_ptr<RtspServer> RtspServer::bind(std::uint16_t port, std::string* err) {
  auto listener = TcpListener::bind(port, err);
  if (!listener) return nullptr;
  auto server = std::shared_ptr<RtspServer>(new RtspServer(std::move(listener)));
  RtspServer* raw = server.get();
  server->thread_ = std::thread([raw] { raw->run(); });
  return server;
}

std::uint16_t RtspServer::local_port() const { return listener_->local_port(); }

void RtspServer::run() {
  while (!stop_.load()) {
    auto link = listener_->accept(100, nullptr);
    if (!link) continue;
    serve(link);
  }
}

void RtspServer::serve(const std::shared_ptr<TcpLink>& link) {
  std::string buffer;
  while (!stop_.load()) {
    std::vector<std::uint8_t> chunk;
    bool timeout = false;
    if (!link->receive_bytes(chunk, 500, &timeout, nullptr)) {
      if (timeout) continue;
      return;
    }
    buffer.append(reinterpret_cast<const char*>(chunk.data()), chunk.size());

    while (true) {
      const auto header_end = buffer.find("\r\n\r\n");
      if (header_end == std::string::npos) break;
      const std::string request = buffer.substr(0, header_end + 4);
      buffer.erase(0, header_end + 4);

      const std::string method = method_of(request);
      const std::string cseq = cseq_of(request);
      std::string reply;
      if (method == "OPTIONS") {
        reply = response(cseq, "Public: OPTIONS, DESCRIBE, SETUP, PLAY, TEARDOWN\r\n");
      } else if (method == "DESCRIBE") {
        const std::string sdp =
            "v=0\r\n"
            "o=- 0 0 IN IP4 127.0.0.1\r\n"
            "s=OptTrace Link Test\r\n"
            "c=IN IP4 0.0.0.0\r\n"
            "t=0 0\r\n"
            "m=video 0 RTP/AVP 96\r\n"
            "a=rtpmap:96 H264/90000\r\n"
            "a=control:track1\r\n";
        reply = response(cseq, "Content-Type: application/sdp\r\n", sdp);
      } else if (method == "SETUP") {
        reply = response(cseq,
                         "Transport: RTP/AVP/TCP;unicast;interleaved=0-1\r\n"
                         "Session: 12345678\r\n");
      } else if (method == "PLAY") {
        reply = response(cseq,
                         "Session: 12345678\r\n"
                         "RTP-Info: url=rtsp://127.0.0.1/OptTrace/track1\r\n");
      } else if (method == "TEARDOWN") {
        reply = response(cseq, "Session: 12345678\r\n");
      } else {
        std::ostringstream out;
        out << "RTSP/1.0 404 Not Found\r\nCSeq: " << cseq << "\r\n\r\n";
        reply = out.str();
      }
      const std::vector<std::uint8_t> bytes(reply.begin(), reply.end());
      if (!link->send_bytes(bytes, nullptr)) return;
    }
  }
}

}  // namespace otl
