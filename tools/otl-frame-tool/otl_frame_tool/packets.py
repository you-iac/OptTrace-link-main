"""紧凑的数据包列表及分层详情。"""
from __future__ import annotations

from PySide6.QtCore import Qt, Signal
from PySide6.QtGui import QColor, QFont, QFontDatabase, QTextCursor
from PySide6.QtWidgets import (
    QAbstractItemView, QCheckBox, QComboBox, QHBoxLayout, QLabel, QPlainTextEdit,
    QPushButton, QTabWidget, QTableWidget, QTableWidgetItem, QTreeWidget,
    QTreeWidgetItem, QVBoxLayout, QWidget,
)

from .models import DetailField, PacketRecord, endpoint_text

TX_COLOR = QColor("#a64b0c")
RX_COLOR = QColor("#146698")
ERR_COLOR = QColor("#b72c2c")
_COLUMNS = ["#", "时间", "收发", "源 IP:端口", "目的 IP:端口", "字节 / CRC", "帧摘要"]


def fixed_font() -> QFont:
    return QFontDatabase.systemFont(QFontDatabase.SystemFont.FixedFont)


def format_hex(data: bytes, offset: int = 0, per_row: int = 16) -> str:
    lines: list[str] = []
    for i in range(0, len(data), per_row):
        chunk = data[i:i + per_row]
        hex_part = " ".join(f"{b:02X}" for b in chunk)
        ascii_part = "".join(chr(b) if 32 <= b < 127 else "." for b in chunk)
        lines.append(f"{offset + i:08X}  {hex_part:<{per_row * 3}}  |{ascii_part}|")
    return "\n".join(lines)


class HexView(QPlainTextEdit):
    """只读十六进制及 ASCII 视图。"""

    def __init__(self) -> None:
        super().__init__()
        self.setReadOnly(True)
        self.setFont(fixed_font())
        self.setLineWrapMode(QPlainTextEdit.NoWrap)

    def set_bytes(self, data: bytes) -> None:
        self.setPlainText(format_hex(data))
        self.moveCursor(QTextCursor.Start)


class PacketListView(QWidget):
    packet_selected = Signal(object)
    cleared = Signal()

    def __init__(self, parent: QWidget | None = None) -> None:
        super().__init__(parent)
        self._records: list[PacketRecord] = []
        self._visible_count = 0
        self._table = QTableWidget(0, len(_COLUMNS))
        self._table.setHorizontalHeaderLabels(_COLUMNS)
        self._table.setEditTriggers(QAbstractItemView.NoEditTriggers)
        self._table.setSelectionBehavior(QAbstractItemView.SelectRows)
        self._table.setSelectionMode(QAbstractItemView.SingleSelection)
        self._table.setAlternatingRowColors(True)
        self._table.setShowGrid(False)
        self._table.verticalHeader().hide()
        self._table.verticalHeader().setDefaultSectionSize(self.fontMetrics().height() + 7)
        self._table.horizontalHeader().setStretchLastSection(True)
        endpoint_width = self.fontMetrics().horizontalAdvance("255.255.255.255:65535") + 18
        for column, width in enumerate((39, 91, 80, endpoint_width, endpoint_width, 76)):
            self._table.setColumnWidth(column, width)
        self._table.itemSelectionChanged.connect(self._on_selection)

        self._direction = QComboBox()
        self._direction.addItem("全部", None)
        self._direction.addItem("发送", "TX")
        self._direction.addItem("接收", "RX")
        self._direction.currentIndexChanged.connect(self._apply_filter)
        self._follow = QCheckBox("跟随末行")
        self._follow.setChecked(True)
        self._count_label = QLabel("0 帧")
        clear_btn = QPushButton("清空")
        clear_btn.clicked.connect(self.clear)

        bar = QHBoxLayout()
        bar.setSpacing(6)
        title = QLabel("数据包")
        title.setStyleSheet("font-weight: bold;")
        bar.addWidget(title)
        bar.addWidget(self._count_label)
        bar.addStretch(1)
        bar.addWidget(self._direction)
        bar.addWidget(self._follow)
        bar.addWidget(clear_btn)

        layout = QVBoxLayout(self)
        layout.setContentsMargins(0, 0, 0, 0)
        layout.setSpacing(4)
        layout.addLayout(bar)
        layout.addWidget(self._table)

    def add_record(self, record: PacketRecord) -> None:
        row = len(self._records)
        self._records.append(record)
        self._table.insertRow(row)
        direction = "发送" if record.direction == "TX" else "接收"
        crc = "OK" if record.crc_ok else ("失败" if record.crc_expected or record.crc_actual else "—")
        summary = record.summary
        if record.kind == "CP帧":
            summary = f"{record.svc_name} {record.grp:X}/{record.obj:02X} · N{record.node} · {record.tp_type}"
        values = (
            str(record.index), record.timestamp, f"{direction} · {record.transport}",
            endpoint_text(record.source), endpoint_text(record.destination),
            f"{len(record.raw)} · {crc}", summary,
        )
        for column, value in enumerate(values):
            item = QTableWidgetItem(value)
            detail = value
            if column == 2:
                item.setForeground(TX_COLOR if record.direction == "TX" else RX_COLOR)
            if column == 5 and crc == "失败":
                item.setForeground(ERR_COLOR)
            if column == 6 and record.kind == "CP帧":
                detail = f"{record.summary} · ID 0x{record.frame_id:08X}"
            item.setToolTip(detail)
            self._table.setItem(row, column, item)
        visible = self._direction.currentData() in (None, record.direction)
        self._table.setRowHidden(row, not visible)
        if visible:
            self._visible_count += 1
            if self._follow.isChecked():
                self._table.scrollToBottom()
        self._update_count()

    def clear(self) -> None:
        self._table.clearSelection()
        self._table.setRowCount(0)
        self._records.clear()
        self._visible_count = 0
        self._update_count()
        self.cleared.emit()

    def _apply_filter(self) -> None:
        selected = self._direction.currentData()
        self._table.clearSelection()
        self._visible_count = 0
        for row, record in enumerate(self._records):
            visible = selected in (None, record.direction)
            self._table.setRowHidden(row, not visible)
            self._visible_count += int(visible)
        self._update_count()

    def _update_count(self) -> None:
        total = len(self._records)
        self._count_label.setText(f"{total} 帧" if self._visible_count == total
                                  else f"{self._visible_count}/{total} 帧")

    def _on_selection(self) -> None:
        rows = self._table.selectionModel().selectedRows()
        record = self._records[rows[0].row()] if rows else None
        self.packet_selected.emit(record)


class PduDetailPanel(QWidget):
    """选中帧的端点、协议字段和原始字节。"""

    def __init__(self, parent: QWidget | None = None) -> None:
        super().__init__(parent)
        self._tree = QTreeWidget()
        self._tree.setHeaderLabels(["字段", "值", "说明"])
        self._tree.setUniformRowHeights(True)
        self._tree.setAlternatingRowColors(True)
        self._tree.setIndentation(16)
        self._tree.setColumnWidth(0, 230)
        self._tree.setColumnWidth(1, 210)
        self._hex = HexView()
        self._title = QLabel()
        self._title.setTextInteractionFlags(Qt.TextSelectableByMouse)
        self._title.setWordWrap(True)
        self._tabs = QTabWidget()
        self._tabs.addTab(self._tree, "协议字段")
        self._tabs.addTab(self._hex, "原始字节")

        layout = QVBoxLayout(self)
        layout.setContentsMargins(0, 0, 0, 0)
        layout.setSpacing(4)
        layout.addWidget(self._title)
        layout.addWidget(self._tabs)
        self.clear()

    def clear(self) -> None:
        self._title.setText("选择数据包查看详情")
        self._tree.clear()
        self._hex.clear()

    def show_record(self, record: PacketRecord | None) -> None:
        if record is None:
            self.clear()
            return
        self._tree.clear()
        direction = "发送" if record.direction == "TX" else "接收"
        self._title.setText(
            f"#{record.index} · {direction} · {record.transport} · "
            f"{endpoint_text(record.source)} → {endpoint_text(record.destination)} · {record.kind}"
        )
        if record.detail is not None:
            self._add_field(self._tree, record.detail)
        self._hex.set_bytes(record.raw)

    def _add_field(self, parent: QTreeWidget | QTreeWidgetItem, detail: DetailField) -> None:
        item = QTreeWidgetItem(parent, [detail.name, detail.value, detail.meaning])
        if detail.value:
            item.setToolTip(1, detail.value)
        for child in detail.children:
            self._add_field(item, child)
        if detail.children:
            item.setExpanded(detail.name != "ID")
