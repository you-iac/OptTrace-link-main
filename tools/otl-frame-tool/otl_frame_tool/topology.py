"""紧凑的链路视图，展示两端地址以及收发方向。"""
from __future__ import annotations

import time
from dataclasses import dataclass

from PySide6.QtCore import QRectF, Qt, QTimer
from PySide6.QtGui import QColor, QFont, QPainter, QPen
from PySide6.QtWidgets import QWidget

TX_COLOR = QColor("#b95a1c")
RX_COLOR = QColor("#247aac")
ANIMATION_SECONDS = 0.8


@dataclass
class _Envelope:
    tx: bool
    start: float

    def progress(self, now: float) -> float:
        return max(0.0, (now - self.start) / ANIMATION_SECONDS)


class TopologyView(QWidget):
    """只在收发时绘制动画，空闲时保留连接端点。"""

    def __init__(self, parent: QWidget | None = None) -> None:
        super().__init__(parent)
        self.setFixedHeight(62)
        self._envelopes: list[_Envelope] = []
        self._local = "未连接"
        self._remote = "—"
        self._transport = "TCP"
        self._label = ""
        self._connected = False
        self._timer = QTimer(self)
        self._timer.setInterval(33)
        self._timer.timeout.connect(self._tick)

    def animate_tx(self, label: str, frame_count: int = 1) -> None:
        self._animate(True, label, min(frame_count, 3))

    def animate_rx(self, label: str) -> None:
        self._animate(False, label, 1)

    def _animate(self, tx: bool, label: str, count: int) -> None:
        if not self._connected:
            return
        now = time.monotonic()
        self._label = label
        self._envelopes.extend(_Envelope(tx, now + index * 0.1) for index in range(count))
        if not self._timer.isActive():
            self._timer.start()
        self.update()

    def _tick(self) -> None:
        now = time.monotonic()
        self._envelopes = [packet for packet in self._envelopes if packet.progress(now) < 1.0]
        if not self._envelopes:
            self._timer.stop()
        self.update()

    def set_endpoints(self, local: str, remote: str, transport: str, connected: bool) -> None:
        self._local, self._remote = local, remote
        self._transport, self._connected = transport, connected
        if not connected:
            self._envelopes.clear()
            self._timer.stop()
        self.setToolTip(f"{transport}  {local} → {remote}")
        self.update()

    def paintEvent(self, _event) -> None:  # noqa: N802
        painter = QPainter(self)
        painter.setRenderHint(QPainter.Antialiasing)
        painter.fillRect(self.rect(), self.palette().base())
        fg = self.palette().text().color()
        painter.setPen(QPen(fg))
        width = self.width()
        node_width = min(190, width * 0.30)
        left = QRectF(6, 5, node_width, 52)
        right = QRectF(width - node_width - 6, 5, node_width, 52)
        self._draw_node(painter, left, "本机", self._local)
        self._draw_node(painter, right, "目标", self._remote)

        start = left.right() + 8
        end = right.left() - 8
        y = 37
        painter.setPen(QPen(self.palette().mid().color(), 1, Qt.DashLine))
        painter.drawLine(int(start), y, int(end), y)
        painter.setPen(QPen(fg))
        link_label = self._transport
        if self._envelopes:
            link_label += f" · {self._label}"
        clipped = self.fontMetrics().elidedText(link_label, Qt.ElideRight, int(end - start))
        painter.drawText(QRectF(start, 9, end - start, 20), Qt.AlignCenter, clipped)
        now = time.monotonic()
        for packet in self._envelopes:
            if packet.start > now:
                continue
            progress = min(1.0, packet.progress(now))
            distance = progress if packet.tx else 1 - progress
            x = start + (end - start) * distance
            color = TX_COLOR if packet.tx else RX_COLOR
            painter.setPen(Qt.NoPen)
            painter.setBrush(color)
            painter.drawRoundedRect(QRectF(x - 5, y - 3, 10, 6), 2, 2)
        painter.end()

    def _draw_node(self, painter: QPainter, rect: QRectF, label: str, endpoint: str) -> None:
        painter.setPen(Qt.NoPen)
        painter.setBrush(self.palette().alternateBase())
        painter.drawRoundedRect(rect, 4, 4)
        painter.setBrush(QColor("#238653") if self._connected else self.palette().mid())
        painter.drawEllipse(QRectF(rect.right() - 16, rect.top() + 10, 7, 7))

        painter.setPen(QPen(self.palette().text().color()))
        title = QFont(self.font())
        title.setBold(True)
        painter.setFont(title)
        painter.drawText(rect.adjusted(8, 1, -20, -25), Qt.AlignVCenter, label)
        painter.setFont(self.font())
        clipped = self.fontMetrics().elidedText(endpoint, Qt.ElideRight, int(rect.width()) - 16)
        painter.drawText(rect.adjusted(8, 23, -8, -3), Qt.AlignVCenter, clipped)
