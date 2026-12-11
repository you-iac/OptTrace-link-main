"""跟踪工具主窗口，统一配置传输并记录每帧的网络端点。"""
from __future__ import annotations

from PySide6.QtCore import Qt, Signal
from PySide6.QtNetwork import QAbstractSocket, QNetworkInterface
from PySide6.QtWidgets import (
    QComboBox, QHBoxLayout, QLabel, QLineEdit, QMainWindow, QPushButton,
    QSpinBox, QSplitter, QVBoxLayout, QWidget,
)

from .composer import ComposePanel
from .mock import MockDevice
from .models import Endpoint, PacketRecord, endpoint_text, make_record
from .packets import PacketListView, PduDetailPanel
from .topology import TopologyView
from .transport import TcpTransport, UdpTransport


class MainWindow(QMainWindow):
    """OTL/1 组帧发送与数据包跟踪工具。"""

    sig_frame = Signal(str, str, bytes, object, object)
    sig_disconnected = Signal(str, str)
    sig_status = Signal(str)

    def __init__(self) -> None:
        super().__init__()
        self.setWindowTitle("OTL/1 数据包跟踪")
        self.resize(1320, 780)
        self._transport = TcpTransport()
        self._udp = UdpTransport()
        self._mock = MockDevice()
        self._index = 0
        self._tx_count = 0
        self._rx_count = 0

        self._transport.on_frame = lambda raw, src, dst: self.sig_frame.emit("RX", "TCP", raw, src, dst)
        self._transport.on_status = self.sig_status.emit
        self._transport.on_disconnected = lambda reason: self.sig_disconnected.emit("TCP", reason)
        self._udp.on_frame = lambda raw, src, dst: self.sig_frame.emit("RX", "UDP", raw, src, dst)
        self._udp.on_status = self.sig_status.emit
        self._udp.on_disconnected = lambda reason: self.sig_disconnected.emit("UDP", reason)
        self._mock.on_frame_received = lambda raw, src, dst: self.sig_frame.emit("RX", "模拟", raw, src, dst)
        self._mock.on_frame_sent = lambda raw, src, dst: self.sig_frame.emit("TX", "模拟", raw, src, dst)
        self._mock.on_status = self.sig_status.emit
        self.sig_frame.connect(self._on_frame)
        self.sig_disconnected.connect(self._on_disconnected)
        self.sig_status.connect(self._on_status)

        self._topology = TopologyView()
        self._packet_list = PacketListView()
        self._pdu = PduDetailPanel()
        self._composer = ComposePanel()
        self._composer.send_frames.connect(self._on_send_frames)
        self._packet_list.packet_selected.connect(self._pdu.show_record)
        self._packet_list.cleared.connect(self._on_clear)

        trace_split = QSplitter(Qt.Vertical)
        trace_split.addWidget(self._packet_list)
        trace_split.addWidget(self._pdu)
        trace_split.setStretchFactor(0, 3)
        trace_split.setStretchFactor(1, 2)
        trace_split.setSizes([350, 230])
        trace_split.setChildrenCollapsible(False)

        trace = QWidget()
        trace_layout = QVBoxLayout(trace)
        trace_layout.setContentsMargins(0, 0, 0, 0)
        trace_layout.setSpacing(6)
        trace_layout.addWidget(self._topology)
        trace_layout.addWidget(trace_split, 1)

        central = QSplitter(Qt.Horizontal)
        central.addWidget(self._composer)
        central.addWidget(trace)
        central.setStretchFactor(1, 1)
        central.setSizes([285, 1010])
        central.setChildrenCollapsible(False)

        root = QWidget()
        root_layout = QVBoxLayout(root)
        root_layout.setContentsMargins(8, 8, 8, 6)
        root_layout.setSpacing(6)
        root_layout.addWidget(self._build_connection_bar())
        root_layout.addWidget(central, 1)
        self.setCentralWidget(root)

        self._stat_label = QLabel()
        self.statusBar().addPermanentWidget(self._stat_label)
        self._update_stat()
        self._sync_connection_controls()

    def _build_connection_bar(self) -> QWidget:
        bar = QWidget()
        self._transport_combo = QComboBox()
        self._transport_combo.addItem("TCP", "tcp")
        self._transport_combo.addItem("UDP", "udp")
        self._transport_combo.currentIndexChanged.connect(self._on_transport_changed)

        self._host_edit = QLineEdit("192.168.61.128")
        self._host_edit.setMaximumWidth(150)
        self._host_edit.setAccessibleName("目标 IP 或主机名")
        self._port_spin = QSpinBox()
        self._port_spin.setRange(1, 65535)
        self._port_spin.setValue(9100)
        self._port_spin.setAccessibleName("目标端口")

        self._interface_combo = QComboBox()
        self._interface_combo.setMaximumWidth(160)
        self._interface_combo.setAccessibleName("UDP 本地网卡")
        self._interface_combo.setToolTip("UDP 本地接口。自动模式使用系统为目标选出的源 IPv4。")
        self._interface_combo.addItem("网卡：自动", None)
        for interface in QNetworkInterface.allInterfaces():
            if not interface.flags() & QNetworkInterface.InterfaceFlag.IsUp:
                continue
            for entry in interface.addressEntries():
                if entry.ip().protocol() != QAbstractSocket.NetworkLayerProtocol.IPv4Protocol:
                    continue
                ip = entry.ip().toString()
                self._interface_combo.addItem(ip, (ip, entry.broadcast().toString()))
                index = self._interface_combo.count() - 1
                self._interface_combo.setItemData(index, interface.humanReadableName(), Qt.ToolTipRole)
        self._interface_combo.currentIndexChanged.connect(self._sync_connection_controls)

        self._broadcast_btn = QPushButton("子网广播")
        self._broadcast_btn.setToolTip("用所选网卡的子网广播地址填入目标")
        self._broadcast_btn.clicked.connect(self._use_subnet_broadcast)
        self._connect_btn = QPushButton("连接")
        self._connect_btn.clicked.connect(self._toggle_connection)

        self._mock_port_spin = QSpinBox()
        self._mock_port_spin.setRange(1, 65535)
        self._mock_port_spin.setValue(19000)
        self._mock_port_spin.setAccessibleName("模拟设备 TCP 端口")
        self._mock_btn = QPushButton("启动模拟")
        self._mock_btn.clicked.connect(self._toggle_mock)

        layout = QHBoxLayout(bar)
        layout.setContentsMargins(0, 0, 0, 0)
        layout.setSpacing(6)
        layout.addWidget(self._transport_combo)
        layout.addWidget(QLabel("目标"))
        layout.addWidget(self._host_edit)
        layout.addWidget(self._port_spin)
        layout.addWidget(self._interface_combo)
        layout.addWidget(self._broadcast_btn)
        layout.addWidget(self._connect_btn)
        layout.addStretch(1)
        layout.addWidget(QLabel("模拟端口"))
        layout.addWidget(self._mock_port_spin)
        layout.addWidget(self._mock_btn)
        return bar

    @property
    def _active_transport(self) -> TcpTransport | UdpTransport:
        return self._udp if self._transport_combo.currentData() == "udp" else self._transport

    @property
    def _transport_name(self) -> str:
        return str(self._transport_combo.currentData()).upper()

    def _on_transport_changed(self, _index: int) -> None:
        udp = self._active_transport is self._udp
        self._host_edit.setText("255.255.255.255" if udp else "192.168.61.128")
        self._port_spin.setValue(9100)
        self._sync_connection_controls()

    def _sync_connection_controls(self) -> None:
        transport = self._active_transport
        active = transport.connected
        udp = transport is self._udp
        for field in (self._transport_combo, self._host_edit, self._port_spin, self._interface_combo):
            field.setEnabled(not active)
        self._interface_combo.setVisible(udp)
        self._broadcast_btn.setVisible(udp)
        entry = self._interface_combo.currentData()
        self._broadcast_btn.setEnabled(not active and entry is not None and bool(entry[1]))
        self._connect_btn.setText(("关闭" if udp else "断开") if active else ("打开 UDP" if udp else "连接"))
        self._composer.set_send_enabled(active)
        self._composer.set_udp_mode(udp)
        local = endpoint_text(transport.local_endpoint) if active else "未连接"
        remote = endpoint_text(transport.remote_endpoint) if active else "—"
        self._topology.set_endpoints(local, remote, self._transport_name, active)

    def _use_subnet_broadcast(self) -> None:
        entry = self._interface_combo.currentData()
        if entry is not None and entry[1]:
            self._host_edit.setText(entry[1])

    def _toggle_connection(self) -> None:
        if self._active_transport.connected:
            self._on_disconnect()
        else:
            self._on_connect()

    def _on_connect(self) -> None:
        host = self._host_edit.text().strip()
        if not host:
            self._on_status("请输入目标 IP 或主机名")
            return
        port = self._port_spin.value()
        transport = self._active_transport
        try:
            if transport is self._udp:
                entry = self._interface_combo.currentData()
                transport.connect(host, port, local_ip=entry[0] if entry is not None else None)
            else:
                transport.connect(host, port)
        except OSError as error:
            self._on_status(f"打开链路失败：{error}")
        self._sync_connection_controls()

    def _on_disconnect(self) -> None:
        self._active_transport.close()
        self._sync_connection_controls()

    def _toggle_mock(self) -> None:
        if self._mock.running:
            self._on_mock_stop()
        else:
            self._on_mock_start()

    def _on_mock_start(self) -> None:
        try:
            self._mock.start(self._mock_port_spin.value())
        except OSError as error:
            self._on_status(f"启动模拟设备失败：{error}")
            return
        self._mock_btn.setText("停止模拟")
        self._mock_port_spin.setEnabled(False)
        if not self._active_transport.connected:
            self._transport_combo.setCurrentIndex(0)
            self._host_edit.setText("127.0.0.1")
            self._port_spin.setValue(self._mock.port)

    def _on_mock_stop(self) -> None:
        self._mock.stop()
        self._mock_btn.setText("启动模拟")
        self._mock_port_spin.setEnabled(True)
        self._on_status("模拟设备已停止")

    def _on_send_frames(self, frames: list[bytes], label: str) -> None:
        transport = self._active_transport
        source, destination = transport.local_endpoint, transport.remote_endpoint
        if not transport.connected or source is None or destination is None:
            self._on_status("请先打开目标链路")
            return
        sent = 0
        for frame in frames:
            if not transport.send(frame):
                break
            self._add_record("TX", self._transport_name, frame, source, destination)
            sent += 1
        if sent:
            self._topology.animate_tx(label, frame_count=sent)
            self._tx_count += sent
            self._update_stat()

    def _on_frame(self, direction: str, transport: str, raw: bytes,
                  source: Endpoint, destination: Endpoint) -> None:
        record = self._add_record(direction, transport, raw, source, destination)
        if direction == "RX" and transport != "模拟":
            self._topology.animate_rx(record.svc_name if record.kind == "CP帧" else record.kind)
            self._rx_count += 1
            self._update_stat()

    def _add_record(self, direction: str, transport: str, raw: bytes,
                    source: Endpoint, destination: Endpoint) -> PacketRecord:
        self._index += 1
        record = make_record(direction, transport, raw, self._index, source, destination)
        self._packet_list.add_record(record)
        return record

    def _on_disconnected(self, transport: str, reason: str) -> None:
        if self._transport_name == transport and not self._active_transport.connected:
            self._sync_connection_controls()
            self._on_status(reason)

    def _on_status(self, text: str) -> None:
        self.statusBar().showMessage(text, 5000)

    def _on_clear(self) -> None:
        self._pdu.clear()
        self._tx_count = self._rx_count = 0
        self._update_stat()

    def _update_stat(self) -> None:
        self._stat_label.setText(f"发送 {self._tx_count} · 接收 {self._rx_count}")

    def closeEvent(self, event) -> None:  # noqa: N802
        self._transport.close()
        self._udp.close()
        self._mock.stop()
        event.accept()
