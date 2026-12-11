/*
 * drone_demo.cpp —— 无人机载荷控制示例（C++，RAII）
 *
 * 流程与 drone_demo.c 一致：发现/连接 → 身份/授权/设备序列号 → 遥测
 *                           → 光学参数 → 预览 → 采集 → 事件
 *
 * 编译（Linux）：
 *   g++ -std=c++17 drone_demo.cpp -I<sdk>/include -L<sdk>/build/bin -lotl_sdk \
 *       -Wl,-rpath,<sdk>/build/bin
 */
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>

#include "otl/otl_c_api.h"

namespace {

struct ClientDeleter {
    void operator()(otl_client_t* c) const {
        if (c != nullptr) otl_client_free(c);
    }
};
using ClientPtr = std::unique_ptr<otl_client_t, ClientDeleter>;

uint32_t le32(const uint8_t* p) {
    return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) | (static_cast<uint32_t>(p[3]) << 24);
}
uint64_t le64(const uint8_t* p) {
    return static_cast<uint64_t>(le32(p)) | (static_cast<uint64_t>(le32(p + 4)) << 32);
}
void put_u32(uint8_t* p, uint32_t v) {
    for (int i = 0; i < 4; ++i) p[i] = static_cast<uint8_t>(v >> (8 * i));
}
void put_u16(uint8_t* p, uint16_t v) {
    p[0] = static_cast<uint8_t>(v & 0xFF);
    p[1] = static_cast<uint8_t>(v >> 8);
}

const char* result_text(uint8_t r) {
    switch (r) {
        case 0x00: return "OK";
        case 0x01: return "ACCEPTED";
        case 0x02: return "INVALID";
        case 0x03: return "STATE";
        case 0x04: return "UNSUPPORTED";
        case 0x05: return "BUSY";
        case 0x06: return "DENIED";
        case 0x07: return "FAILED";
        default: return "?";
    }
}

bool discover_one(std::string* ip, uint16_t* port) {
    otl_discovery_t found[8];
    uint32_t count = 0;
    if (otl_discover(nullptr, 9100, 1200, found, 8, &count) != 0 || count == 0) return false;
    *ip = found[0].address;
    *port = found[0].port;
    return true;
}

}  // namespace

int main(int argc, char** argv) {
    std::string ip;
    uint16_t port = 9100;
    if (argc >= 2) {
        ip = argv[1];
        if (argc >= 3) port = static_cast<uint16_t>(std::atoi(argv[2]));
    } else if (!discover_one(&ip, &port)) {
        std::printf("no device found; usage: %s <ip> [port]\n", argv[0]);
        return 1;
    }
    std::printf("connecting %s:%u\n", ip.c_str(), static_cast<unsigned>(port));

    ClientPtr c(otl_client_new_tcp(ip.c_str(), port, 1));
    if (!c) {
        std::printf("connect failed: %s\n", otl_last_error());
        return 1;
    }
    std::printf("OTL SDK %s (%s, %u-bit)\n", otl_version(), otl_arch(),
                static_cast<unsigned>(otl_pointer_bits()));

    /* 身份 / 授权 / 设备序列号 */
    otl_identity_v2_t id{};
    if (otl_client_identify_v2(c.get(), &id) < 0) {
        std::printf("identify failed: %s\n", otl_last_error());
        return 1;
    }
    std::printf("identify: %s / %s  (proto %u.%u, dict r%u)\n", id.vendor, id.product,
                static_cast<unsigned>(id.protocol_version >> 8),
                static_cast<unsigned>(id.protocol_version & 0xFF),
                static_cast<unsigned>(id.dictionary_revision));

    otl_license_t lic{};
    int authorized = 0;
    if (otl_client_get_license_status(c.get(), &lic) == 0 &&
        otl_client_is_authorized(c.get(), &authorized) == 0) {
        std::printf("license: state=%u authorized=%s info='%s'\n",
                    static_cast<unsigned>(lic.state), authorized ? "yes" : "no", lic.info);
    }

    uint8_t sn[64] = {0};
    uint8_t res = 0xFF;
    const int sn_len = otl_client_read(c.get(), 0x00, 0x32, 0, sn, sizeof(sn) - 1, &res);
    if (sn_len > 0 && res == 0x00) std::printf("camera SN: %s\n", reinterpret_cast<char*>(sn));

    /* 遥测 */
    otl_client_hello(c.get(), 0x44524F4E); /* 'DRON' */
    uint16_t granted = 0;
    if (otl_client_subscribe(c.get(), 1, 1000, 0, &granted) == 0)
        std::printf("telemetry subscribed: %u ms\n", static_cast<unsigned>(granted));

    for (int i = 0; i < 3; ++i) {
        otl_telemetry_t t{};
        if (otl_client_poll_telemetry(c.get(), &t, 1500) <= 0) break;
        if (t.data_len < 30) continue;
        std::printf("telemetry: seq=%u state=%u task=%u free=%.1fGB temp=%.1fC\n",
                    static_cast<unsigned>(t.seq), static_cast<unsigned>(t.data[0]),
                    static_cast<unsigned>(t.data[1]),
                    static_cast<double>(le64(t.data + 14)) / (1024.0 * 1024.0 * 1024.0),
                    static_cast<int>(static_cast<int16_t>(t.data[22] | (t.data[23] << 8))) /
                        10.0);
        (void)0;
    }

    /* 光学配置：原子写 0x2:0x20，再读回实际值 */
    uint8_t optics[12] = {0};   /* 读取当前值，按项目标定配置修改 */
    uint8_t rd = 0xFF;
    otl_client_read(c.get(), 0x02, 0x20, 0, optics, sizeof(optics), &rd);
    uint8_t wr = 0xFF;
    if (otl_client_write(c.get(), 0x02, 0x20, 0, optics, sizeof(optics), &wr) == 0)
        std::printf("set optics: %s\n", result_text(wr));

    uint8_t rb[12] = {0};
    uint8_t rr = 0xFF;
    if (otl_client_read(c.get(), 0x02, 0x20, 0, rb, sizeof(rb), &rr) > 0 && rr == 0x00) {
        std::printf("optics applied: exp=%uus fps=%.2f gain=%.2f bin=%ux%u\n",
                    static_cast<unsigned>(le32(rb)), le32(rb + 4) / 100.0,
                    static_cast<unsigned>(rb[8] | (rb[9] << 8)) / 100.0,
                    static_cast<unsigned>(rb[10]), static_cast<unsigned>(rb[11]));
    }

    /* 预览 + RTSP 地址 */
    uint32_t stream_id = 0;
    if (otl_client_preview_start(c.get(), 0, 0, 0, &stream_id) == 0) {
        char uri[256] = {0};
        uint32_t len = 0;
        if (otl_client_get_preview_uri(c.get(), uri, sizeof(uri), &len) == 0)
            std::printf("preview: %s  stream=%u\n", uri, static_cast<unsigned>(stream_id));
        uint8_t sr = 0;
        otl_client_preview_stop(c.get(), stream_id, &sr);
        std::printf("preview stopped: %s\n", result_text(sr));
    } else {
        std::printf("preview start failed: %s\n", otl_last_error());
    }

    /* 采集：ACCEPTED + 完成事件 */
    otl_start_result_t started{};
    uint8_t start_res = 0xFF;
    if (otl_client_start_acquisition(c.get(), 0, "drone_demo_cpp", &started, &start_res) == 0)
        std::printf("acquisition: task=0x%08X session=0x%08X result=%s\n",
                    static_cast<unsigned>(started.task_id),
                    static_cast<unsigned>(started.session_id), result_text(start_res));

    for (int i = 0; i < 10; ++i) {
        otl_event_t ev{};
        const int got = otl_client_poll_event(c.get(), &ev, 500);
        if (got < 0) break;
        if (got == 0) continue;
        std::printf("event: seq=%u class=%u code=0x%04X len=%u\n", static_cast<unsigned>(ev.seq),
                    static_cast<unsigned>(ev.event_class), static_cast<unsigned>(ev.code),
                    static_cast<unsigned>(ev.data_len));
        if (ev.code == 0x0010 || ev.code == 0x0401 || ev.code == 0x0A01) break;
    }

    uint8_t stop_res = 0xFF;
    if (otl_client_stop_acquisition(c.get(), 0, &stop_res) == 0)
        std::printf("stop acquisition: %s\n", result_text(stop_res));

    return 0;
}
