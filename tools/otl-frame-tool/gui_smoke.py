"""GUI 冒烟测试（无窗口）：构造主窗口，走一遍完整收发链路。

用法：
    .venv/Scripts/python gui_smoke.py
"""
from __future__ import annotations

import os
import socket
import sys
import time

os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from PySide6.QtCore import QEventLoop, QTimer  # noqa: E402
from PySide6.QtWidgets import QApplication, QTreeWidgetItem  # noqa: E402

from otl_frame_tool import protocol as p  # noqa: E402
from otl_frame_tool.main_window import MainWindow  # noqa: E402
from otl_frame_tool.models import make_record  # noqa: E402

PASSED = 0


def check(name: str, condition: bool, detail: str = "") -> None:
    global PASSED
    if condition:
        PASSED += 1
        print(f"  PASS  {name}")
    else:
        print(f"  FAIL  {name}  {detail}")
        raise SystemExit(1)


def wait_for_receive(win: MainWindow, transport: str) -> None:
    deadline = time.monotonic() + 3.0
    loop = QEventLoop()

    def poll() -> None:
        if any(r.direction == "RX" and r.transport == transport for r in win._packet_list._records):
            loop.quit()
        elif time.monotonic() >= deadline:
            loop.quit()
        else:
            QTimer.singleShot(20, poll)

    QTimer.singleShot(0, poll)
    loop.exec()


def child(parent: QTreeWidgetItem, name: str) -> QTreeWidgetItem:
    for index in range(parent.childCount()):
        item = parent.child(index)
        if item.text(0) == name:
            return item
    raise AssertionError(f"字段 {parent.text(0)} 缺少子项 {name}")


def main() -> None:
    app = QApplication(sys.argv)
    win = MainWindow()
    win.show()

    # 1. 启动模拟设备并连接
    win._mock_port_spin.setValue(19001)
    win._on_mock_start()
    check("模拟设备启动", win._mock.running)
    win._host_edit.setText("127.0.0.1")
    win._port_spin.setValue(win._mock.port)
    win._on_connect()
    check("TCP 已连接", win._transport.connected)

    # 2. 组帧（与 Composer 同一路径）并发送
    win._composer._preset_identify()  # noqa: SLF001
    frames, frame_id, _message = win._composer._build_message()  # noqa: SLF001
    check("identify 帧 1 帧且 ID=0x04100101", len(frames) == 1 and frame_id == 0x04100101,
          hex(frame_id))
    win._composer.send_frames.emit(frames, "MGMT")
    check("发送计数 +1", win._tx_count == 1)

    # 3. 等应答（TCP 收帧记录出现或超时）
    wait_for_receive(win, "TCP")
    records = win._packet_list._records  # noqa: SLF001
    kinds = [(r.direction, r.transport) for r in records]
    expected = [("TX", "TCP"), ("RX", "模拟"), ("TX", "模拟"), ("RX", "TCP")]
    check("事件列表 4 条：TX/RX × TCP/模拟（顺序随线程到达时间）",
          sorted(kinds) == sorted(expected), str(kinds))
    rx_record = next((r for r in records if r.direction == "RX" and r.transport == "TCP"), None)
    check("收到应答且 CRC 通过", rx_record is not None and rx_record.ok and rx_record.crc_ok)
    check("应答服务 MGMT OBJ=0x01", rx_record is not None and rx_record.svc == p.SVC_MGMT
          and rx_record.obj == 0x01, rx_record.summary if rx_record else "None")
    tcp_tx = next(r for r in records if r.direction == "TX" and r.transport == "TCP")
    mock_rx = next(r for r in records if r.direction == "RX" and r.transport == "模拟")
    check("TCP 与模拟侧记录同一组实际端点",
          rx_record is not None and tcp_tx.source == rx_record.destination == mock_rx.source
          and tcp_tx.destination == rx_record.source == mock_rx.destination
          and tcp_tx.destination == ("127.0.0.1", win._mock.port))

    # 4. 验证树节点的父子关系和遥测页 1 的实际值。
    assert rx_record is not None
    win._pdu.show_record(rx_record)
    tree = win._pdu._tree
    check("PDU 只保留一个帧根节点", tree.topLevelItemCount() == 1)
    frame = tree.topLevelItem(0)
    check("ID 位域嵌套在帧的 ID 字段下",
          frame.text(0) == "CP 帧" and child(child(frame, "ID"), "SVC").text(2) == "MGMT")
    message = child(child(frame, "TP 段"), "消息（MGMT）")
    check("应答结果与身份字段嵌套在消息下",
          child(message, "result").text(1) == "0x00"
          and child(child(message, "data"), "node_id").text(1) == "1")

    telemetry = bytes.fromhex(
        "A5 5A 01 01 10 64 16 23 00 21 B1 00 00 "
        "02 00 00 00 00 00 00 00 00 00 10 00 00 00 "
        "00 00 00 00 08 00 00 00 A4 01 00 00 D2 04 00 00 D8 96"
    )
    telemetry_record = make_record("RX", "TCP", telemetry, 1)
    check("截图示例遥测帧 CRC 正确", telemetry_record.crc_ok)
    win._pdu.show_record(telemetry_record)
    telemetry_message = child(child(tree.topLevelItem(0), "TP 段"), "消息（TELEMETRY）")
    data = child(telemetry_message, "data")
    check("页 1 状态、存储与温度嵌套在遥测 data 下",
          child(telemetry_message, "seq").text(1) == "177"
          and child(data, "device_state").text(2) == "IDLE"
          and child(data, "storage_total_bytes").text(1) == "64 GiB"
          and child(data, "temperature_0_1c").text(1) == "42.0 °C")

    # 5. 动画信封已产生
    check("拓扑动画已产生", len(win._topology._envelopes) > 0)  # noqa: SLF001

    # UDP 应答可来自不同于发送目标的源端口，列表应显示真实来源。
    win._on_disconnect()
    win._transport_combo.setCurrentIndex(1)
    win._composer._preset_identify()
    udp_frames, udp_id, _ = win._composer._build_message()
    check("UDP 发现模板使用 NODE=0", p.id_node(udp_id) == 0)
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as listener, \
            socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as responder:
        listener.bind(("127.0.0.1", 0))
        listener.settimeout(2.0)
        responder.bind(("127.0.0.1", 0))
        win._host_edit.setText("127.0.0.1")
        win._port_spin.setValue(listener.getsockname()[1])
        win._on_connect()
        check("UDP 自动选择并绑定本地 IPv4",
              win._udp.local_endpoint is not None and win._udp.local_endpoint[0] == "127.0.0.1")
        win._composer.send_frames.emit(udp_frames, "MGMT")
        raw, client = listener.recvfrom(1024)
        check("UDP 发送端点与报文一致",
              raw == udp_frames[0] and records[-1].source == client
              and records[-1].destination == listener.getsockname())
        assert rx_record is not None
        responder.sendto(rx_record.raw, client)
        wait_for_receive(win, "UDP")
        udp_rx = records[-1]
        check("UDP 接收实际源端口，保留本地目的端口",
              udp_rx.direction == "RX" and udp_rx.transport == "UDP"
              and udp_rx.source == responder.getsockname() and udp_rx.destination == client)
        table = win._packet_list._table
        check("表格显示 UDP 源和目的 IP:端口",
              table.item(table.rowCount() - 1, 3).text() == f"127.0.0.1:{responder.getsockname()[1]}"
              and table.item(table.rowCount() - 1, 4).text() == f"127.0.0.1:{client[1]}")
        table.selectRow(table.rowCount() - 1)
        check("详情标题显示两端地址", str(client[1]) in win._pdu._title.text()
              and str(responder.getsockname()[1]) in win._pdu._title.text())
        win._packet_list._direction.setCurrentIndex(2)
        check("收发过滤保留接收帧", table.isRowHidden(table.rowCount() - 2)
              and not table.isRowHidden(table.rowCount() - 1))
        win._packet_list.clear()
        check("清空同步重置列表和详情", table.rowCount() == 0
              and win._pdu._tree.topLevelItemCount() == 0)

    win.close()
    app.processEvents()
    print(f"\nGUI 冒烟测试全部通过（{PASSED} 项）")


if __name__ == "__main__":
    main()
