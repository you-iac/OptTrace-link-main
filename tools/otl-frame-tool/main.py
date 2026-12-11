"""OTL/1 组帧发送与数据包跟踪工具入口。

用法（在仓库任意目录）：
    python tools/otl-frame-tool/main.py
"""
import os
import sys

# 保证从仓库任意目录运行都能 import otl_frame_tool
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from PySide6.QtWidgets import QApplication  # noqa: E402

from otl_frame_tool.main_window import MainWindow  # noqa: E402


def main() -> int:
    app = QApplication(sys.argv)
    app.setApplicationName("OTL/1 组帧发送与数据包跟踪工具")
    window = MainWindow()
    window.show()
    return app.exec()


if __name__ == "__main__":
    sys.exit(main())
