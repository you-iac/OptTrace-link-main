"""组帧面板：手动原始帧与消息自动组帧。"""
from __future__ import annotations

from PySide6.QtCore import Signal
from PySide6.QtWidgets import (
    QComboBox,
    QGridLayout,
    QHBoxLayout,
    QLabel,
    QPlainTextEdit,
    QPushButton,
    QSpinBox,
    QTabWidget,
    QVBoxLayout,
    QWidget,
)

from . import protocol as p
from .models import make_record
from .packets import fixed_font


def parse_hex(text: str) -> bytes:
    """容忍空格/换行/逗号/0x 前缀的十六进制解析。"""
    cleaned = "".join(ch for ch in text.replace("0x", "").replace("0X", "")
                      if ch not in " \t\r\n,;")
    if not cleaned:
        return b""
    if len(cleaned) % 2 != 0:
        raise ValueError("十六进制长度为奇数")
    try:
        return bytes.fromhex(cleaned)
    except ValueError as error:
        raise ValueError("包含非十六进制字符") from error


_SVC_CHOICES = [
    ("MGMT (0x01)", p.SVC_MGMT),
    ("READ (0x02)", p.SVC_READ),
    ("WRITE (0x03)", p.SVC_WRITE),
    ("ACTION (0x04)", p.SVC_ACTION),
    ("EVENT (0x05)", p.SVC_EVENT),
    ("TELEMETRY (0x06)", p.SVC_TELEMETRY),
    ("LOG (0x08)", p.SVC_LOG),
]


class ComposePanel(QWidget):
    """手动组帧 + 消息自动组帧，发送经 send_frames 信号交给主窗口。"""

    send_frames = Signal(object, str)  # (list[bytes], 动画标签)

    def __init__(self, parent: QWidget | None = None) -> None:
        super().__init__(parent)
        self._tid = 0x1000  # 与 SDK Client::next_tid_ 初值一致
        self._udp_mode = False
        tabs = QTabWidget()
        tabs.addTab(self._build_message_tab(), "消息组帧")
        tabs.addTab(self._build_manual_tab(), "原始帧")
        layout = QVBoxLayout(self)
        layout.setContentsMargins(0, 0, 0, 0)
        layout.addWidget(tabs)

    def set_send_enabled(self, enabled: bool) -> None:
        self._send_message.setEnabled(enabled)
        self._send_raw.setEnabled(enabled)

    def set_udp_mode(self, enabled: bool) -> None:
        self._udp_mode = enabled

    # ---------- 手动组帧 ----------
    def _build_manual_tab(self) -> QWidget:
        tab = QWidget()
        self._raw_input = QPlainTextEdit()
        self._raw_input.setFont(fixed_font())
        self._raw_input.setPlaceholderText(
            "粘贴完整帧的十六进制字节，支持空格、换行与 0x 前缀。"
        )
        self._raw_hint = QLabel()
        self._raw_hint.setWordWrap(True)
        self._raw_hint.setStyleSheet("color: gray;")
        parse_btn = QPushButton("解析预览")
        parse_btn.clicked.connect(self._on_parse_raw)
        self._send_raw = QPushButton("原样发送")
        self._send_raw.clicked.connect(self._on_send_raw)
        btn_row = QHBoxLayout()
        btn_row.addWidget(parse_btn)
        btn_row.addWidget(self._send_raw)
        btn_row.addStretch(1)
        layout = QVBoxLayout(tab)
        layout.addWidget(self._raw_input, 1)
        layout.addWidget(self._raw_hint)
        layout.addLayout(btn_row)
        return tab

    def _on_parse_raw(self) -> None:
        try:
            raw = parse_hex(self._raw_input.toPlainText())
        except ValueError as error:
            self._raw_hint.setText(f"解析失败：{error}")
            return
        if not raw:
            self._raw_hint.setText("解析失败：内容为空")
            return
        record = make_record("TX", "手动", raw, 0)
        if record.ok:
            self._raw_hint.setText(f"解析成功：{record.summary}")
        else:
            detail = record.error
            if record.crc_expected or record.crc_actual:
                detail += f"（CRC 期望 0x{record.crc_expected:04X} 实际 0x{record.crc_actual:04X}）"
            self._raw_hint.setText(f"解析失败：{detail}")

    def _on_send_raw(self) -> None:
        try:
            raw = parse_hex(self._raw_input.toPlainText())
        except ValueError as error:
            self._raw_hint.setText(f"发送失败：{error}")
            return
        if not raw:
            self._raw_hint.setText("发送失败：内容为空")
            return
        record = make_record("TX", "手动", raw, 0)
        label = f"{record.kind} {len(raw)}B" if record.ok else f"原始 {len(raw)}B"
        self.send_frames.emit([raw], label)

    # ---------- 消息组帧 ----------
    def _build_message_tab(self) -> QWidget:
        tab = QWidget()
        self._svc = QComboBox()
        self._svc.setSizeAdjustPolicy(QComboBox.AdjustToMinimumContentsLengthWithIcon)
        self._svc.setMinimumContentsLength(9)
        for text, value in _SVC_CHOICES:
            self._svc.addItem(text, value)
        self._grp = QSpinBox()
        self._grp.setRange(0x00, 0x0F)
        self._grp.setDisplayIntegerBase(16)
        self._grp.setPrefix("0x")
        self._obj = QSpinBox()
        self._obj.setRange(0x00, 0xFF)
        self._obj.setDisplayIntegerBase(16)
        self._obj.setPrefix("0x")
        self._sub = QSpinBox()
        self._sub.setRange(0x00, 0xFF)
        self._sub.setDisplayIntegerBase(16)
        self._sub.setPrefix("0x")
        self._node = QSpinBox()
        self._node.setRange(0, 255)
        self._node.setValue(1)
        self._dir = QComboBox()
        self._dir.addItem("请求 (0)", 0)
        self._dir.addItem("应答 (1)", 1)
        self._pri = QSpinBox()
        self._pri.setRange(0, 7)
        self._pri.setValue(1)
        self._tid_spin = QSpinBox()
        self._tid_spin.setRange(0, 0xFFFF)
        self._tid_spin.setValue(self._tid)

        form = QGridLayout()
        form.setSpacing(5)
        for row, fields in enumerate((
            (("SVC", self._svc), ("DIR", self._dir)),
            (("GRP", self._grp), ("OBJ", self._obj)),
            (("SUB", self._sub), ("NODE", self._node)),
            (("PRI", self._pri), ("TID", self._tid_spin)),
        )):
            for column, (name, field) in enumerate(fields):
                caption = QLabel(name)
                caption.setBuddy(field)
                form.addWidget(caption, row, column * 2)
                form.addWidget(field, row, column * 2 + 1)
        form.setColumnStretch(1, 1)
        form.setColumnStretch(3, 1)

        self._payload_input = QPlainTextEdit()
        self._payload_input.setFont(fixed_font())
        self._payload_input.setPlaceholderText(
            "十六进制负载，可留空。TID 和 SUB 自动生成。"
        )
        self._payload_input.setMinimumHeight(64)
        self._preview = QPlainTextEdit()
        self._preview.setReadOnly(True)
        self._preview.setFont(fixed_font())
        self._preview.setPlaceholderText("生成后显示分段与完整帧字节。")

        preset_row = QHBoxLayout()
        preset_row.setSpacing(4)
        for text, slot in (("identify", self._preset_identify), ("hello", self._preset_hello),
                           ("关闭遥测1", self._preset_telemetry_off)):
            button = QPushButton(text)
            button.clicked.connect(slot)
            preset_row.addWidget(button)
        preset_row.addStretch(1)

        build_btn = QPushButton("预览")
        build_btn.clicked.connect(self._on_build_preview)
        self._send_message = QPushButton("发送")
        self._send_message.clicked.connect(self._on_send_message)
        btn_row = QHBoxLayout()
        btn_row.addWidget(build_btn)
        btn_row.addWidget(self._send_message)
        btn_row.addStretch(1)

        layout = QVBoxLayout(tab)
        layout.setContentsMargins(8, 8, 8, 8)
        layout.setSpacing(6)
        layout.addLayout(preset_row)
        layout.addLayout(form)
        layout.addWidget(QLabel("消息负载"))
        layout.addWidget(self._payload_input, 1)
        layout.addLayout(btn_row)
        layout.addWidget(self._preview, 2)
        return tab

    def _preset_identify(self) -> None:
        self._svc.setCurrentIndex(0)  # MGMT
        self._grp.setValue(0x00)
        self._obj.setValue(0x01)
        self._sub.setValue(0x00)
        self._dir.setCurrentIndex(0)
        if self._udp_mode:
            self._node.setValue(0)
        elif self._node.value() == 0:
            self._node.setValue(1)
        self._payload_input.setPlainText("")

    def _preset_hello(self) -> None:
        self._svc.setCurrentIndex(0)  # MGMT
        self._grp.setValue(0x00)
        self._obj.setValue(0x05)
        self._sub.setValue(0x00)
        self._dir.setCurrentIndex(0)
        self._payload_input.setPlainText("01 4C 54 4F")  # client_epoch 0x4F544C01 LE

    def _preset_telemetry_off(self) -> None:
        """MGMT subscribe：关闭遥测页 1（page=1, period_ms=0, ttl_s=0）。"""
        self._svc.setCurrentIndex(0)  # MGMT
        self._grp.setValue(0x00)
        self._obj.setValue(0x04)      # subscribe
        self._sub.setValue(0x00)
        self._dir.setCurrentIndex(0)
        self._payload_input.setPlainText("01 00 00 00 00")

    def _build_message(self) -> tuple[list[bytes], int, bytes]:
        """返回 (线帧列表, 帧 ID, 消息字节)。"""
        try:
            args = parse_hex(self._payload_input.toPlainText())
        except ValueError as error:
            raise ValueError(f"负载：{error}") from error
        svc = self._svc.currentData()
        grp = self._grp.value()
        obj = self._obj.value()
        sub = self._sub.value()
        node = self._node.value()
        direction = self._dir.currentData()
        pri = self._pri.value()
        tid = self._tid_spin.value()
        message = bytes([tid & 0xFF, (tid >> 8) & 0xFF, sub]) + args
        frame_id = p.make_id(pri, direction, svc, grp, obj, node)
        frames = [p.encode_frame(frame_id, segment) for segment in p.segment_message(message)]
        return frames, frame_id, message

    def _preview_text(self, frames: list[bytes], frame_id: int, message: bytes) -> str:
        lines = [
            f"消息 ({len(message)} 字节): {message.hex(' ').upper()}",
            f"帧 ID: 0x{frame_id:08X}  "
            f"(PRI={p.id_pri(frame_id)} DIR={p.id_dir(frame_id)} "
            f"SVC={p.SVC_NAMES.get(p.id_svc(frame_id), '?')} GRP={p.id_grp(frame_id)} "
            f"OBJ={p.id_obj(frame_id)} NODE={p.id_node(frame_id)})",
        ]
        for i, frame in enumerate(frames):
            tp = frame[8:8 + frame[7]]
            tp_info = p.parse_tp(tp)
            tp_name = p.TP_TYPE_NAMES.get(tp_info.type if tp_info else p.TP_INVALID, "?")
            lines.append(f"[{i + 1}] {tp_name}  {frame.hex(' ').upper()}")
        return "\n".join(lines)

    def _on_build_preview(self) -> None:
        try:
            frames, frame_id, message = self._build_message()
        except (ValueError, OverflowError) as error:
            self._preview.setPlainText(f"组帧失败：{error}")
            return
        self._preview.setPlainText(self._preview_text(frames, frame_id, message))

    def _on_send_message(self) -> None:
        try:
            frames, frame_id, message = self._build_message()
        except (ValueError, OverflowError) as error:
            self._preview.setPlainText(f"组帧失败：{error}")
            return
        self._preview.setPlainText(self._preview_text(frames, frame_id, message))
        svc = p.SVC_NAMES.get(p.id_svc(frame_id), f"0x{p.id_svc(frame_id):02X}")
        count = len(frames)
        self._tid_spin.setValue((self._tid_spin.value() + 1) & 0xFFFF)  # 与 Client 一样自增
        self.send_frames.emit(frames, f"{svc}" + (f" ×{count}帧" if count > 1 else ""))
