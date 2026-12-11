/*
 * drone_demo.c —— 无人机载荷 OTL/1 控制示例（C ABI）
 *
 * 流程：发现 → 连接 → 身份/授权/设备序列号 → 能力/limits → hello+订阅遥测
 *       → 读/写相机参数（原子对象 0x2:0x20）→ 预览（RTSP）→ 采集 → 事件
 *
 * 编译（Linux）：
 *   gcc drone_demo.c -I<sdk>/include -L<sdk>/build/bin -lotl_sdk -Wl,-rpath,<sdk>/build/bin
 * 编译（Windows/MinGW）：
 *   gcc drone_demo.c -I<sdk>/include -L<sdk>/build/lib -lotl_sdk
 *   （运行时把 otl_sdk.dll 放到 exe 同目录）
 *
 * 用法：
 *   ./drone_demo                 # 自动发现第一台设备
 *   ./drone_demo 192.168.3.9     # 直连
 *   ./drone_demo --discover      # 只列设备
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "otl/otl_c_api.h"

#if defined(_WIN32)
#include <windows.h>
static void msleep(unsigned ms) { Sleep(ms); }
#else
#include <unistd.h>
static void msleep(unsigned ms) { usleep(ms * 1000u); }
#endif

static uint16_t le16(const uint8_t* p) { return (uint16_t)(p[0] | (p[1] << 8)); }
static uint32_t le32(const uint8_t* p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}
static uint64_t le64(const uint8_t* p) {
    return (uint64_t)le32(p) | ((uint64_t)le32(p + 4) << 32);
}
static void put_u32(uint8_t* p, uint32_t v) {
    for (int i = 0; i < 4; ++i) p[i] = (uint8_t)(v >> (8 * i));
}
static void put_u16(uint8_t* p, uint16_t v) {
    p[0] = (uint8_t)(v & 0xFF);
    p[1] = (uint8_t)(v >> 8);
}

static const char* result_text(uint8_t r) {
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

static int list_devices(void) {
    otl_discovery_t found[8];
    uint32_t count = 0;
    const int rc = otl_discover(NULL, 9100, 1200, found, 8, &count);
    if (rc != 0) {
        printf("discover failed: %s\n", otl_last_error());
        return 1;
    }
    printf("found %u device(s):\n", count);
    for (uint32_t i = 0; i < count; ++i) {
        printf("  %s:%u node=%u vendor=0x%04X product=0x%04X\n", found[i].address,
               found[i].port, found[i].node_id, found[i].vendor_id, found[i].product_id);
    }
    return 0;
}

static int run(const char* ip, uint16_t port) {
    otl_client_t* c = otl_client_new_tcp(ip, port, 1);
    if (c == NULL) {
        printf("connect failed: %s\n", otl_last_error());
        return 1;
    }
    printf("OTL SDK %s, target %s (%u-bit)\n", otl_version(), otl_arch(),
           (unsigned)otl_pointer_bits());

    /* ---- 身份 / 授权 / 设备序列号 ---- */
    otl_identity_v2_t id;
    if (otl_client_identify_v2(c, &id) < 0) {
        printf("identify failed: %s\n", otl_last_error());
        otl_client_free(c);
        return 1;
    }
    printf("identify: %s / %s  (proto %u.%u, dict r%u)\n", id.vendor, id.product,
           (unsigned)(id.protocol_version >> 8),
           (unsigned)(id.protocol_version & 0xFF), (unsigned)id.dictionary_revision);

    otl_license_t lic;
    int authorized = 0;
    if (otl_client_get_license_status(c, &lic) == 0 && otl_client_is_authorized(c, &authorized) == 0) {
        printf("license: state=%u authorized=%s info='%s'\n", (unsigned)lic.state,
               authorized ? "yes" : "no", lic.info);
    }

    uint8_t sn[64] = {0};
    uint8_t res = 0xFF;
    int n = otl_client_read(c, 0x00, 0x32, 0, sn, sizeof(sn) - 1, &res);
    if (n > 0 && res == 0x00) {
        sn[n] = 0;
        printf("camera SN: %s\n", (char*)sn);
    } else {
        printf("camera SN: unavailable (result=%s)\n", result_text(res));
    }

    uint64_t caps = 0;
    otl_limits_t limits;
    if (otl_client_get_capability_bitmap(c, &caps) == 0)
        printf("capabilities: 0x%016llX\n", (unsigned long long)caps);
    if (otl_client_get_limits(c, &limits) == 0)
        printf("limits: max_tp=%u max_read=%u dedup=%ums\n", (unsigned)limits.max_tp_message,
               (unsigned)limits.max_read_len, (unsigned)limits.dedup_window_ms);

    /* ---- hello + 遥测订阅（页 1，1 Hz） ---- */
    if (otl_client_hello(c, 0x44524F4E) < 0)
        printf("hello failed: %s\n", otl_last_error());
    uint16_t granted = 0;
    if (otl_client_subscribe(c, 1, 1000, 0, &granted) == 0)
        printf("telemetry subscribed: %u ms\n", (unsigned)granted);
    else
        printf("telemetry subscribe failed: %s\n", otl_last_error());

    for (int i = 0; i < 3; ++i) {
        otl_telemetry_t t;
        const int got = otl_client_poll_telemetry(c, &t, 1500);
        if (got <= 0) break;
        if (t.data_len < 30) continue;
        /* data：state(1) task_state(1) task_id(4) total(8) free(8) temp(2) err(2) uptime(4) */
        const uint8_t* d = t.data;
        printf("telemetry: seq=%u state=%u task=%u free=%.1fGB temp=%.1fC uptime=%us\n",
               (unsigned)t.seq, (unsigned)d[0], (unsigned)d[1],
               (double)le64(d + 14) / (1024.0 * 1024.0 * 1024.0), (int)(int16_t)le16(d + 22) / 10.0,
               (unsigned)(le32(d + 26) / 1000));
    }

    /* ---- 光学配置：读回 + 原子写入 0x2:0x20 ---- */
    uint32_t exp_us = 0, fps_x100 = 0;
    otl_client_get_exposure_us(c, &exp_us);
    otl_client_get_frame_rate_x100(c, &fps_x100);
    printf("optics before: exp=%uus fps=%.2f\n", (unsigned)exp_us, fps_x100 / 100.0);

    uint8_t optics[12] = {0};
    /* 读取当前 12 B，按项目标定值修改后写回 */
    res = 0xFF;
    otl_client_read(c, 0x02, 0x20, 0, optics, sizeof(optics), &res);
    res = 0xFF;
    if (otl_client_write(c, 0x02, 0x20, 0, optics, sizeof(optics), &res) == 0)
        printf("set optics: result=%s\n", result_text(res));
    else
        printf("set optics failed: %s\n", otl_last_error());

    uint8_t optics_rb[12] = {0};
    res = 0xFF;
    if (otl_client_read(c, 0x02, 0x20, 0, optics_rb, sizeof(optics_rb), &res) > 0 && res == 0x00) {
        printf("optics applied: exp=%uus fps=%.2f gain=%.2f bin=%ux%u\n",
               (unsigned)le32(optics_rb + 0), le32(optics_rb + 4) / 100.0,
               le16(optics_rb + 8) / 100.0, (unsigned)optics_rb[10], (unsigned)optics_rb[11]);
    }

    /* ---- 预览（RTSP） ---- */
    uint32_t stream_id = 0;
    if (otl_client_preview_start(c, 0, 0, 0, &stream_id) == 0) {
        char uri[256] = {0};
        uint32_t len = 0;
        if (otl_client_get_preview_uri(c, uri, sizeof(uri), &len) == 0)
            printf("preview: %s  stream=%u\n", uri, (unsigned)stream_id);
        msleep(2000); /* 这里可用 ffplay/OpenCV 拉流 */
        uint8_t stop_res = 0;
        otl_client_preview_stop(c, stream_id, &stop_res);
        printf("preview stopped: %s\n", result_text(stop_res));
    } else {
        printf("preview start failed: %s\n", otl_last_error());
    }

    /* ---- 采集（长动作：ACCEPTED + 事件） ---- */
    otl_start_result_t started;
    res = 0xFF;
    if (otl_client_start_acquisition(c, 0, "drone_demo", &started, &res) == 0) {
        printf("acquisition: task=0x%08X session=0x%08X result=%s\n",
               (unsigned)started.task_id, (unsigned)started.session_id, result_text(res));
    } else {
        printf("start acquisition failed: %s\n", otl_last_error());
    }

    for (int i = 0; i < 10; ++i) {
        otl_event_t ev;
        const int got = otl_client_poll_event(c, &ev, 500);
        if (got < 0) break;
        if (got == 0) continue;
        printf("event: seq=%u class=%u code=0x%04X len=%u\n", (unsigned)ev.seq,
               (unsigned)ev.event_class, (unsigned)ev.code, (unsigned)ev.data_len);
        if (ev.code == 0x0010 || ev.code == 0x0401 || ev.code == 0x0A01) break;
    }

    res = 0xFF;
    if (otl_client_stop_acquisition(c, 0, &res) == 0)
        printf("stop acquisition: %s\n", result_text(res));

    otl_client_free(c);
    return 0;
}

int main(int argc, char** argv) {
    if (argc >= 2 && strcmp(argv[1], "--discover") == 0) return list_devices();

    const char* ip = argc >= 2 ? argv[1] : NULL;
    uint16_t port = argc >= 3 ? (uint16_t)atoi(argv[2]) : 9100;

    if (ip == NULL) {
        otl_discovery_t found[8];
        uint32_t count = 0;
        if (otl_discover(NULL, 9100, 1200, found, 8, &count) != 0 || count == 0) {
            printf("no device found; usage: %s <ip> [port]\n", argv[0]);
            return 1;
        }
        ip = found[0].address;
        port = found[0].port;
        printf("using discovered device %s:%u\n", ip, (unsigned)port);
    }
    return run(ip, port);
}
