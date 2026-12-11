# OTL/1 组帧发送与数据包跟踪工具

PySide6 桌面工具：手动/自动组 OTL/1 帧，经 TCP/UDP 发送到设备，接收并分层展示数据包。
展示方式参考 Cisco Packet Tracer 的数据包跟踪：拓扑信封动画 + 事件列表 + 分层 PDU 详情。

## 运行

```powershell
cd tools\otl-frame-tool
py -3.14 -m venv .venv        # 首次：创建虚拟环境
.\.venv\Scripts\pip install -r requirements.txt
.\.venv\Scripts\python main.py
```

或直接双击 / 执行 `run.ps1`（自动创建 venv 并启动）。

> 注意：msys64 自带 Python 受 PEP 668 管理，不能直接 pip 安装，因此工具使用独立 venv。
> 仅运行自检不需要任何依赖：`python selftest.py`（纯标准库）。
> 无窗口冒烟测试（模拟设备回环全链路）：`.\.venv\Scripts\python gui_smoke.py`。

## 功能

- **手动组帧**：粘贴完整帧十六进制，原样发送（可故意发坏帧）；解析预览校验 SOF/VER/长度/CRC。
- **消息组帧**：选 SVC/GRP/OBJ/SUB/NODE/DIR/PRI + 负载 → 自动生成 ID、tid+sub 头、TP 分段、CRC，
  预览每段帧字节后发送（tid 发送后自动 +1，与 SDK `Client::next_tid_` 行为一致）。
- **UDP 网卡与广播**：可选择本地 IPv4，或用「网卡：自动」绑定系统为目标选出的源地址。每次打开 UDP
  使用一个本地地址及临时端口。「子网广播」把所选网卡的广播地址填到目标栏，UDP 的 identify 模板使用 NODE=0。
- **链路与事件列表**：链路栏显示本机和目标端点。每帧记录源、目的 IP 和端口，支持按收发筛选和暂停末行跟随。
  UDP 应答显示数据报的真实来源，模拟设备的收包和回包也有各自的端点。
- **PDU 详情**：选择一行后在「协议字段」和「原始字节」之间切换。ID 位域展开在 ID 下，消息展开在 TP 段下。
  identify 身份字段和遥测页 1 的状态、存储、温度等字段展开在各自的 data 下。
- **模拟设备**：一键启动本机 TCP 模拟设备（默认端口 19000），行为对齐 SDK C++ 模拟设备
  （[mock_device.cpp](../../sdk/src/mock_device.cpp)）：identify 返回固定身份；**hello 后按协议默认
  每秒发送遥测页 1**（TELEMETRY GRP=4 OBJ=0x10），`subscribe(page=1, period=0)` 可关闭；
  无硬件即可演示完整收发、遥测与动画。

## 与 SDK 的关系

- 协议原语（帧格式、CRC16/CRC32C、TP 分段）是 [sdk/src/protocol.cpp](../../sdk/src/protocol.cpp) 与
  [sdk/src/crc.cpp](../../sdk/src/crc.cpp) 的纯 Python 镜像，字节序与字段一致；权威实现是 C++ SDK。
- 本工具不依赖 `otl_sdk.dll`；若需驱动真实 SDK 高层接口（自动重连/TP 流控等），
  后续可在传输层替换为 `sdk/python/otl_sdk` 包的 `Client`（见扩展点）。
- 自检脚本 `selftest.py` 验证 CRC 标准向量、帧字节序列、分段重组、流式拆帧与模拟设备回环。

## 扩展点

- 串口传输（当前仅 TCP/UDP）
- 接收侧 TP 重组（FF/CF → 完整消息）与 FC 自动应答
- 接入 `otl_sdk.Client` 做高层请求/应答模式
- 数据包记录导出、按 SVC 或节点筛选
