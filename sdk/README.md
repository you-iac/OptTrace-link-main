# OTL SDK

本目录提供 OTL/1 协议的 C++17 SDK（SDK v0.8.0，协议 v0.7；保持 v0.6 基线兼容），用于
设备联调、上位机集成与协议验证。

用户指南：[sdk/docs/用户指南.md](docs/用户指南.md)；**上位机能力位/不支持处理：[上位机能力适配.md](docs/上位机能力适配.md)；枚举/状态表：[枚举与状态.md](docs/枚举与状态.md)（配套 `include/otl/enums.hpp` 与 `examples/host`）**；完整业务接口速查：[API速查.md](docs/API速查.md)；
v0.7 扩展对象 API：[扩展对象API.md](docs/扩展对象API.md)；分发与链接：[分发与链接.md](docs/分发与链接.md)；原始帧抓包：[原始帧抓包.md](docs/原始帧抓包.md)；授权模型：[授权模型.md](docs/授权模型.md)；
指令/API 映射：[指令表.md](docs/指令表.md)；示例：[C](examples/c/otl_demo.c)、
[C++](examples/cpp/otl_demo.cpp)、[Python](examples/python/otl_demo.py)、
[华飞 C](examples/c/huafei_demo.c)、[华飞 C++](examples/cpp/huafei_demo.cpp)、
[华飞 Python](examples/python/huafei_demo.py)。

## 范围

已实现：

- CP 帧编解码（`A5 5A`、29 位 ID、CRC-16/CCITT-FALSE）。
- OTL-TP：SF/FF/CF，接收方按 `BS/STmin` 回 FC，发送方按 FC 的 `BS/STmin` 节流；FC 超时整条
  消息重试；不同 ID 的发送/接收可并行。
- TCP CP 长连接（按 `SOF+LEN` 分帧、`TCP_NODELAY`）；显式重连，非 ACTION 请求失败时自动重连并重新 `hello`。
- 串口 CP：Windows `COMx`、Linux `/dev/tty*`、软件/虚拟串口（PTY/com0com），可配波特率、数据位、
  校验、停止位和 RTS/CTS；`Client.virtual_serial()` 提供进程内虚拟串口测试链路。
- `MGMT hello`/`subscribe`、页 1 遥测、事件门控、TID 去重和链路级隔离。
- 目标平台：amd64、arm64（必须），x86、armhf（可选）；`architecture()`/`pointer_bits()` 返回实际构建目标。
- 真实描述符字典（`0x1:0x04`，含 count/revision/CRC-32C 和 32 字节描述符）；`0x1:0x05` 可按 `addr+sub` 取单条。
- BP：独立 TCP 连接、只读 `OPEN/OPEN_ACK/DATA/CLOSE/CLOSE_ACK`、整条 CRC-32C。
- UDP `identify` 发现（客户端 `discover` + 测试响应器）。
- 华飞 TCP 9001 协议栈：帧编解码、START/STOP/中断/格式化/空间估算/视频类型/GPS/心跳，
  与 OTL/1 双栈并存。
- 最小 RTSP over TCP 服务端：OPTIONS/DESCRIBE/SETUP/PLAY/TEARDOWN。
- v0.7 扩展对象：相机时序/自动曝光/自动对焦、采集配置、位置/姿态/飞行/时间、云台、工程复制、电源/CPU、
  `GRP=0xB` 通用设备控制（发现/描述符/电机/编码器/电气/传感器/周期控制）。
- 授权状态读取：`get_license_status` / `is_authorized`，事件 `0x0A01`；授权文件格式由设备定义。
- 对象字典 typed：`get_dictionary()` / `get_descriptor(addr,sub)`（C ABI 同名）；`Dictionary` 含 CRC 校验。
- L3 数据访问：会话列表/描述（`0x8:0x01/02`）、文件列表（`0x8:0x03`）、范围读取（`0x8:0x04`，大文件可走 BP）；C/C++/Python 均有 typed API。
- 预览源/状态/档位（`0x7:0x01/03/04`）typed API。
- Loopback 传输、C ABI 和 Python `ctypes` 封装。

## 目录

```text
sdk/
  CMakeLists.txt
  include/otl/          C++ 头文件和 C ABI
  src/                  C++ 实现
  python/otl_sdk/       Python ctypes 封装
  examples/             C/C++/Python 接入示例（OTL + 华飞）
  docs/                 用户指南、指令表、扩展对象
  tests/                C++ 并发 TP 测试
tests/
  test_smoke.py         Python 冒烟测试
scripts/
  build.ps1 / build.sh
  test.ps1 / test.sh
```

## 目标平台

| 目标 | 状态 | 说明 |
| --- | --- | --- |
| `x86` | 可选 | 32 位 x86；Windows 需 32 位 MinGW/Python，Linux 需 i686 工具链 |
| `amd64` | 必须 | x86_64 Windows/Linux；当前构建和冒烟测试环境 |
| `arm64` | 必须 | ARM64 Linux（如 Radxa）；串口为 `/dev/tty*`/`/dev/ttyUSB*` |
| `armhf` | 可选 | ARMv7 32 位 Linux；需 armhf 工具链和 32 位 Python |

C ABI 使用定长 POD，`otl_arch()` 返回 `x86`/`amd64`/`arm64`/`armhf`/`unknown`，
`otl_pointer_bits()` 返回 32/64。Python `ctypes` 的位数必须与 DLL 一致：32 位 Python 只能加载
32 位 DLL，amd64 Python 只能加载 amd64 DLL。

### Windows

```powershell
# amd64（默认）
powershell -NoProfile -ExecutionPolicy Bypass -File scripts/build.ps1

# x86（可选，需要 i686-w64-mingw32-g++）
powershell -NoProfile -ExecutionPolicy Bypass -File scripts/build.ps1 -Arch x86
```

### Linux

```bash
# 在本机架构上原生构建（amd64/arm64/aarch64/armhf 均可）
bash scripts/build.sh native
```

arm64/aarch64 原生构建要求 CMake >= 3.7、GCC >= 6.3；输出在 `sdk/build/bin/otl_sdk.so`。
Python 使用要求 Python >= 3.8，且解释器位数与目标一致。

当前不提供 arm64 预编译包，需在目标机或同架构构建机上从源码构建。

### 运行测试

```bash
bash scripts/test.sh        # Linux 本机构建 + C++ 并发测试 + Python 冒烟测试
```

## 构建

Windows（MSYS2 UCRT64 工具链）：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File scripts/build.ps1
```

手动构建：

```bash
mkdir -p sdk/build
cmake -DCMAKE_BUILD_TYPE=Release sdk
cmake --build sdk/build
```

CMake 3.13 及以上也可以使用 `cmake -S sdk -B sdk/build`。

共享库输出到 `sdk/build/bin/otl_sdk.dll`（Linux 为 `otl_sdk.so`）。Python 封装会搜索
该目录，也支持通过 `OTL_SDK_LIB` 指定完整路径。

## 运行冒烟测试

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File scripts/test.ps1
```

`test.ps1` 先运行 C++ 并发 TP 测试、华飞帧测试和 C/C++/Python 示例，再运行 Python 冒烟测试（31 项）。也可以只运行 Python：

```powershell
$env:PYTHONPATH = "sdk/python"
python -m unittest discover -s tests -v
```

## Python 用法

```python
from otl_sdk import Client

with Client.loopback() as camera:
    print(camera.identify())
    print(camera.get_exposure_us())
    camera.set_exposure_us(1234)
    print(camera.get_exposure_us())

    camera.hello()
    camera.subscribe(1, 100, 0)
    started = camera.start_acquisition(0, "demo")
    print(started.task_id, started.session_id)
    print(camera.stop_acquisition().result)
    print(camera.poll_event(1000))
```

连接真实 TCP CP 端点（生产默认 TCP 9100）：

```python
with Client.tcp("192.168.1.10", 9100) as camera:
    camera.hello()
    print(camera.identify())
    print(camera.poll_telemetry(1000))
```

串口 CP（硬件或虚拟串口）：

```python
with Client.serial("/dev/ttyUSB0", baud=115200, data_bits=8, parity=0, stop_bits=1, flow=0) as camera:
    camera.hello()
    print(camera.identify())

# 单元测试/无硬件：进程内虚拟串口
with Client.virtual_serial() as camera:
    print(camera.identify())
```

## 集成说明

- RTSP 服务端提供控制握手与测试 SDP；实际视频帧由设备的编码/推流服务提供。
- BP 提供只读文件访问（OPEN/DATA/CLOSE，整条 CRC-32C）；每次读取使用独立 TCP 连接。
- `MockDevice` 用于协议测试：单条 CP 连接、内存文件系统。
- ACTION 请求失败不自动重放（避免重复执行）；需要时显式 `reconnect()` 后读取状态确认。
- 华飞双栈使用 TCP 9001；命令/心跳/视频类型/GPS 与 OTL/1 并存。
- 虚拟串口用于进程内链路测试；硬件串口按目标板的 UART/USB CDC 配置使用。
- TLS/DTLS、认证、持久化与相机驱动由设备侧和部署环境提供。

## 说明

- CP 传输可为 TCP 或串口：TCP 测试使用系统分配的 loopback 端口，生产默认 TCP 9100；串口用
  `Client.serial()` 或 `Client.virtual_serial()`。UDP 发现端口由 `MockDevice.udp_port` 暴露，
  生产默认 UDP 9100。BP 使用独立 TCP 9101，RTSP 使用 8554。
- `MockDevice` 是测试设备（loopback 为进程内，TCP 服务端用于传输测试），一次只服务一条 CP
  连接；BP 和 RTSP 也由测试设备启动，端口自动分配。
- C ABI 只使用定长 POD 结构；Python 通过 `ctypes` 加载 DLL。
