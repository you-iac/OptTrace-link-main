#!/usr/bin/env python3
"""drone_demo.py —— 无人机载荷 OTL/1 控制示例（Python）

依赖：把 <sdk>/python 加入 PYTHONPATH（或安装该包），并保证 otl_sdk 动态库可加载。

用法：
    python3 drone_demo.py                 # 自动发现
    python3 drone_demo.py 192.168.3.9     # 直连
"""
import struct
import sys
import time

from otl_sdk import Client, discover


def main() -> int:
    ip = sys.argv[1] if len(sys.argv) > 1 else None
    if ip is None:
        devices = discover(timeout_ms=800)
        if not devices:
            print("no device found")
            return 1
        ip = devices[0].address
        print("using discovered device", ip, "node", devices[0].node_id)

    client = Client.tcp(ip, 9100, node_id=1)
    try:
        ident = client.identify()
        print("identify:", ident.vendor, "/", ident.product,
              "(proto %d.%d, dict r%d)" % (ident.protocol_version >> 8,
                                           ident.protocol_version & 0xFF,
                                           ident.dictionary_revision))

        lic = client.get_license_status()
        print("license: state=%d detail=%d info=%r authorized=%s" %
              (lic.state, lic.detail, lic.info, client.is_authorized()))

        sn = client.read(0x00, 0x32)
        if sn.result == 0 and sn.data:
            print("camera SN:", sn.data.decode("ascii", "replace").rstrip("\x00 "))

        client.hello(0x44524F4E)  # 'DRON'
        print("telemetry period:", client.subscribe(1, 1000), "ms")

        for _ in range(3):
            telemetry = client.poll_telemetry(1500)
            if telemetry is None:
                break
            data = telemetry.data
            if len(data) < 30:
                continue
            # data：state(1) task_state(1) task_id(4) total(8) free(8) temp(2) err(2) uptime(4)
            free_bytes = struct.unpack_from("<Q", data, 14)[0]
            temp_c = struct.unpack_from("<h", data, 22)[0] / 10.0
            print("telemetry: seq=%d state=%d task=%d free=%.1fGB temp=%.1fC" %
                  (telemetry.seq, data[0], data[1], free_bytes / (1024 ** 3), temp_c))

        # 原子光学参数：exp(u32) fps×100(u32) gain×100(u16) binw(u8) binh(u8)
        optics = bytes(client.read(0x02, 0x20).data)   # 按项目标定配置修改字段
        write = client.write(0x02, 0x20, 0, optics)
        print("set optics result =", write.result)

        readback = client.read(0x02, 0x20)
        if readback.result == 0 and len(readback.data) >= 12:
            exp, fps, gain, binw, binh = struct.unpack_from("<IIHBB", readback.data, 0)
            print("optics applied: exp=%dus fps=%.2f gain=%.2f bin=%dx%d" %
                  (exp, fps / 100.0, gain / 100.0, binw, binh))

        stream_id = client.preview_start()
        print("preview:", client.get_preview_uri(), "stream =", stream_id)
        time.sleep(2)
        print("preview stop:", client.preview_stop(stream_id).result)

        started = client.start_acquisition(0, "drone_demo_py")
        print("acquisition: task=0x%08X session=0x%08X" %
              (started.task_id, started.session_id))

        for _ in range(10):
            event = client.poll_event(500)
            if event is None:
                continue
            print("event: code=0x%04X class=%d len=%d" %
                  (event.code, event.event_class, len(event.data)))
            if event.code in (0x0010, 0x0401, 0x0A01):
                break

        print("stop acquisition:", client.stop_acquisition(0).result)
    finally:
        client.close()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
