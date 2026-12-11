#!/usr/bin/env python3
"""host_pump.py —— 上位机轮询骨架（事件 + 遥测 + 看门狗 + 重连）

只使用分发包里的 `otl_sdk`（Python 包 + otl_sdk 动态库），不依赖 SDK 源码。
配套文档：share/otl-sdk/docs/枚举与状态.md、用户指南.md、无人机集成指南.md。

要点（文档里容易踩的坑）：
  * poll_event(timeout_ms) 的 timeout 必须 > 0，0 只会看本地队列、不读链路；
  * poll_event 也会把遥测放进本地队列，所以 poll_event(50) + poll_telemetry(1) 可同时收；
  * 断链时 poll 返回 None，不抛异常 —— 自己加看门狗；
  * 完成事件的 result 是“完成码”（0 成功/1 失败/2 中止/3 拒绝），不是普通应答码。

用法：
    python host_pump.py 192.168.3.9
"""
from __future__ import annotations

import struct
import sys
import time

from otl_sdk import Client, discover, finish_reason_name

DEVICE_STATE = {
    0: "INIT", 1: "SELF_TEST", 2: "IDLE", 3: "ACQUIRING",
    4: "STOPPING", 5: "FAULT", 6: "MAINTENANCE", 7: "SLEEP",
}
TASK_STATE = {
    0: "NONE", 1: "STARTING", 2: "RUNNING", 3: "STOPPING",
    4: "COMPLETED", 5: "FAILED", 6: "ABORTED",
}
COMPLETION_RESULT = {0: "SUCCESS", 1: "FAILED", 2: "ABORTED", 3: "REJECTED"}
JOB_KIND = {1: "ACQUISITION", 2: "SESSION_DELETE", 3: "CALIBRATE_OR_FORMAT", 4: "PREVIEW"}
EVENT_CLASS = {0: "INFO", 1: "WARN", 2: "ERROR", 3: "CRITICAL"}


def state_name(table: dict[int, str], value: int) -> str:
    return table.get(value, "UNKNOWN(%d)" % value)


def completion_summary(data: bytes) -> str:
    """完成事件公共头：job_kind(1) job_id(4) task_id(4) session_id(4) result(1) detail(4)。"""
    if len(data) < 18:
        return "完成事件数据不足 %d B" % len(data)
    job_kind, job_id, task_id, session_id, result, detail = struct.unpack_from("<BIIIBI", data, 0)
    return ("job=%s id=%d task=%d session=%d result=%s detail=%d"
            % (state_name(JOB_KIND, job_kind), job_id, task_id, session_id,
               state_name(COMPLETION_RESULT, result), detail))


def telemetry_summary(data: bytes) -> str:
    """遥测页 1（30 B）：state(1) task(1) task_id(4) total(8) free(8) temp(2) err(2) uptime_ms(4)。"""
    if len(data) < 30:
        return "遥测数据不足 %d B" % len(data)
    state, task = data[0], data[1]
    total, free = struct.unpack_from("<QQ", data, 6)
    temp_x10, err = struct.unpack_from("<hH", data, 22)
    uptime_ms = struct.unpack_from("<I", data, 26)[0]
    return ("state=%s task=%s free=%.1f/%.1f GiB temp=%.1fC err=%d up=%.0fs"
            % (state_name(DEVICE_STATE, state), state_name(TASK_STATE, task),
               free / 2**30, total / 2**30, temp_x10 / 10.0, err, uptime_ms / 1000.0))


def run(ip: str) -> int:
    client = Client.tcp(ip, 9100, node_id=1)
    try:
        ident = client.identify()
        print("identify:", ident.vendor, ident.product)
        lic = client.get_license_status()
        print("license: state=%d detail=%d info=%r" % (lic.state, lic.detail, lic.info))
        if lic.state != 0:
            print("提示：未授权时除 identify/hello/授权查询外都会被 DENIED，先处理授权文件")

        client.hello(0x484F5354)  # 'HOST'
        print("telemetry period:", client.subscribe(1, 1000), "ms")

        last_telemetry = time.monotonic()
        last_probe = 0.0
        while True:
            # 1) 事件（timeout 必须 > 0；顺带把遥测收进本地队列）
            event = client.poll_event(50)
            if event is not None:
                last_telemetry = time.monotonic()
                line = "event class=%s code=0x%04X seq=%d" % (
                    state_name(EVENT_CLASS, event.event_class), event.code, event.seq)
                if event.code in (0x0010, 0x0011, 0x0012, 0x0013, 0x0020, 0x0021, 0x0022, 0x0030, 0x0031, 0x0090, 0x0401):
                    line += "  " + completion_summary(event.data)
                    if event.code == 0x0013 and len(event.data) >= 39:
                        reason = event.data[38]
                        line += "  finish_reason=%s" % (finish_reason_name(reason) or reason)
                    if event.code in (0x0010, 0x0401) and len(event.data) >= 38:
                        # 采集统计：frames(4) dropped(4) bytes(8) duration_ms(4) 追加在公共头后
                        frames, dropped, nbytes, dur = struct.unpack_from("<IIQI", event.data, 18)
                        line += "  frames=%d dropped=%d bytes=%d %dms" % (
                            frames, dropped, nbytes, dur)
                    elif event.code == 0x0090 and len(event.data) >= 20:
                        failed_item = struct.unpack_from("<H", event.data, 18)[0]
                        line += "  failed_item=%d" % failed_item
                elif event.code == 0x0023 and len(event.data) >= 5:
                    percent, eta_s = struct.unpack_from("<BI", event.data, 0)
                    line += "  format %d%% eta=%ds" % (percent, eta_s)
                elif event.code == 0x0024:
                    line += "  format.started（无数据）"
                print(line)

            # 2) 遥测（非阻塞，避免事件被饿死）
            telemetry = client.poll_telemetry(1)
            if telemetry is not None:
                last_telemetry = time.monotonic()
                print("telemetry:", telemetry_summary(telemetry.data))

            # 3) 看门狗：3 s 无数据 → identify 探测；失败则重连
            now = time.monotonic()
            if now - last_telemetry > 3.0 and now - last_probe > 3.0:
                last_probe = now
                try:
                    client.identify()
                except Exception as error:  # noqa: BLE001 - 演示用宽异常
                    print("link lost (%s), reconnecting..." % error)
                    try:
                        client.reconnect()
                        client.hello(0x484F5354)
                        client.subscribe(1, 1000)
                        last_telemetry = time.monotonic()
                        print("reconnected")
                    except Exception as reconnect_error:  # noqa: BLE001
                        print("reconnect failed:", reconnect_error)
                        return 1
            time.sleep(0.01)
    except KeyboardInterrupt:
        return 0
    finally:
        client.close()


def main() -> int:
    ip = sys.argv[1] if len(sys.argv) > 1 else None
    if ip is None:
        devices = discover(timeout_ms=800)
        if not devices:
            print("no device found")
            return 1
        ip = devices[0].address
        print("using discovered device", ip)
    return run(ip)


if __name__ == "__main__":
    raise SystemExit(main())
