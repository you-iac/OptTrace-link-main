# CAJS 高光谱载荷 SDK 开发指南

适用设备：CAJS 高光谱载荷  
适用 SDK：OTL SDK v0.8.0  
设备协议：OTL/1 v0.7  
设备固件：1.0.0（设备类型 `0x0002`，产品名称以 `identify` 返回为准）

本文按 CAJS 固件实际提供的对象、动作和事件编写，用于上位机、机载计算机和地面站完成设备接入、参数配置、预览、采集、存储和数据取回。

---

## 1. 设备能力

### 1.1 连接参数

| 项 | 值 |
| --- | --- |
| CP 控制通道 | TCP `9100`（以太网） |
| UDP 发现 | `9100`（`identify` 广播/单播） |
| 视频预览 | RTSP over TCP `8554`，路径 `/OptTrace` |
| 同时连接的 CP 客户端 | 1 个 |
| 节点号 | 1 |

### 1.2 能力位图

设备 `0x1:0x01` 返回：

```text
0x02227EFF
```

置位的能力：

| 位 | 能力 | 本设备 |
| --- | --- | --- |
| 0 | 参数读写 | 是 |
| 1 | 采集 start/stop | 是 |
| 2 | 采集中断 | 是 |
| 3 | 存储信息 | 是 |
| 4 | 空间估算 | 是 |
| 5 | 格式化 | 是 |
| 6 | 标定 | 是 |
| 7 | 会话/文件访问 | 是 |
| 9 | 预览：高光谱主相机 | 是 |
| 10 | 预览：RGB 副相机 | 是 |
| 11 | 预览：瀑布图 | 是 |
| 12 | 预览源切换 | 是 |
| 13 | GPS/姿态注入 | 是 |
| 14 | 时间同步 | 是 |
| 17 | 日志等级 | 是 |
| 21 | 故障清除 | 是 |
| 25 | 授权状态查询 | 是 |

其它位为 0。上位机按能力位显示入口；能力位为 0 的功能不发送请求。

一致性等级 `0x1:0x02` 返回 `3`（L3，含会话/文件访问）。

### 1.3 功能与接口对照

| 功能 | 接口 |
| --- | --- |
| 身份/授权 | `identify`、`0x0:0x30/0x31`、`get_license_status` |
| 参数 | `0x2:0x20` 原子光学配置；`0x2:0x01/0x04/0x0F` 单项 |
| 预览 | `0x7:0x01/02/03/04/05/06/07` |
| 采集 | `0x3:0x01/02/03`，状态 `0x3:0x10` |
| 存储 | `0x5:0x01..0x06` |
| 标定 | `0x3:0x05` |
| 会话/文件 | `0x8:0x01..0x04` |
| 时间/GPS | `0x0:0x02/0x09`、`0x6:0x01/0x03/0x04` |
| 遥测 | `MGMT 0x04 page=1`、`0x4:0x10` |
| 日志/故障 | `0xA:0x01`、`MGMT 0x08` |

---

## 2. 开发环境

### 2.1 SDK 包内容

```text
otl-sdk-0.8.0/
├─ bin/otl_sdk.dll              Windows 运行库
├─ lib/                         导入库 / 静态库
├─ include/otl/                 C/C++ 头文件
├─ python/otl_sdk/              Python 包
├─ examples/                    C/C++/Python 示例
└─ share/otl-sdk/docs/          文档
```

### 2.2 C/C++ 编译

```bash
gcc -std=c11 -Iinclude app.c -Llib -lotl_sdk -o app
g++ -std=c++17 -Iinclude app.cpp -Llib -lotl_sdk -o app
```

Windows 运行时把 `bin/otl_sdk.dll` 放到可执行文件同目录。

### 2.3 Python 使用

```bash
set PYTHONPATH=python
python app.py
```

### 2.4 前置条件

- 设备已写入有效授权文件 `identity.bin`；
- 上位机与设备在同一网段，设备 IP 可访问；
- CP 只允许一个客户端连接；切换上位机前先断开旧连接；
- 需要视频时，RTSP 端口 `8554` 可访问。

---

## 3. 连接与身份

### 3.1 连接、hello、订阅

Python：

```python
from otl_sdk import Client

with Client.tcp("<device-ip>", 9100, node_id=1) as camera:
    ident = camera.identify()
    print(ident.vendor, ident.product)
    print("fw", ident.fw, "proto", ident.proto, "dict", ident.dict_rev)

    camera.hello(0x43414A53)          # 控制 epoch，可自定义
    camera.subscribe(1, 1000)         # 遥测页 1，1000 ms
```

C：

```c
otl_client_t* c = otl_client_new_tcp("<device-ip>", 9100, 1);
otl_identity_v2_t id;
otl_client_identify_v2(c, &id);
otl_client_hello(c, 0x43414A53u);
uint16_t granted = 0;
otl_client_subscribe(c, 1, 1000, 0, &granted);
```

C++：

```cpp
auto link = otl::TcpLink::connect("<device-ip>", 9100, err);
otl::Client camera(link, 1);
auto ident = camera.identify();
camera.hello(0x43414A53);
camera.subscribe(1, 1000);
```

### 3.2 身份字段

`identify` v2 返回 113 B：

| 偏移 | 长度 | 字段 | 本设备值 |
| --- | --- | --- | --- |
| 0 | 1 | node | `1` |
| 1 | 2 | vendor_id | `0x4F54`（`OPT`） |
| 3 | 2 | product_id | `0x3250`（`2P`） |
| 5 | 4 | serial_number | 设备序列号的 CRC32 |
| 9 | 4 | fw_version | `0x00000001`（1.0.0） |
| 13 | 2 | protocol_version | `0x0007`（v0.7） |
| 15 | 2 | dictionary_revision | `2` |
| 17 | 16 | vendor_name | `OPT` |
| 33 | 16 | product_name | `HSG-2GE`（设备返回值） |
| 49 | 64 | serial_string | 设备序列号 |

授权文件按设备序列号绑定。

### 3.3 授权

```python
lic = camera.get_license_status()
if lic.state != 0:
    raise RuntimeError("设备未授权: state=%d detail=%d" % (lic.state, lic.detail))
```

授权状态 `0x0:0x30` 为 8 B：

| 字段 | 类型 | 说明 |
| --- | --- | --- |
| state | u8 | 0 已授权，1 文件缺失，2 校验失败，3 过期，4 绑定不符 |
| flags | u8 | 保留，当前为 0 |
| detail | u16 | 设备定义的明细码 |
| expiry_utc | u32 | 到期时间，0 表示不限期 |

未授权时设备只响应 `identify`、`hello` 和授权查询，其它请求返回 `DENIED`，并通过事件 `0x0A01` 上报 `state(u8)`、`detail(u16)`。

---

## 4. 对象访问基础

### 4.1 读、写、动作

```text
READ   SVC=0x02  请求：TID | SUB | [参数]      应答：TID | SUB | RESULT | 值
WRITE  SVC=0x03  请求：TID | SUB | 值           应答：TID | SUB | RESULT
ACTION SVC=0x04  请求：TID | SUB | 参数         应答：TID | SUB | RESULT | [数据]
```

多字节字段小端。`RESULT`：

| 值 | 含义 |
| --- | --- |
| 0 | OK |
| 1 | ACCEPTED（已受理，完成看事件） |
| 2 | INVALID（参数/长度/范围错误） |
| 3 | STATE（当前状态不允许） |
| 4 | UNSUPPORTED（对象或能力未声明） |
| 5 | BUSY |
| 6 | DENIED（权限/授权） |
| 7 | FAILED（执行失败） |

### 4.2 对象字典

设备提供 62 条描述符，字典版本 `4`。

Python：

```python
dictionary = camera.get_dictionary()
print(dictionary.count, dictionary.revision, dictionary.crc_valid)

for item in dictionary.descriptors:
    print("0x%02X:0x%02X type=%d access=0x%02X"
          % (item.addr >> 8, item.addr & 0xFF, item.type, item.access))

optics_desc = camera.get_descriptor(0x0220)
```

C：

```c
otl_descriptor_t items[64];
otl_dictionary_info_t info;
otl_client_get_dictionary(c, items, 64, &info);

otl_descriptor_t desc;
otl_client_get_descriptor(c, 0x0220, 0, &desc);
```

C++：

```cpp
auto dict = camera.get_dictionary();
auto desc = camera.get_descriptor(0x0220, 0);
```

`crc_valid=true` 表示描述符区 CRC-32C 校验通过。

### 4.3 采集时长

采集前先设置 `0x3:0x12 capture_profile` 的 `duration_s`：

```python
from dataclasses import replace
profile = replace(camera.get_capture_profile(), duration_s=1800)  # 0 表示不限时
camera.set_capture_profile(profile)
```

- 未设置时默认 **1800 秒**；`flags.bit2=0` 表示设备默认值，`1` 表示已显式设定；
- `duration_s=0` 表示不限时，直到外部存储剩余 **128 MiB**、相机停止、错误或主机 stop；
- 采集进行中不能修改该对象，返回 `STATE`；
- 启动/停止仍使用 `start_acquisition` / `stop_acquisition`，不带额外时长参数。

### 4.4 设备上限

| 项 | 值 |
| --- | --- |
| 单条 TP 消息 | 1 MiB |
| 单次 READ 数据 | 2048 B |
| 订阅数 | 1 |
| TID 去重窗口 | 2000 ms |
| TP 分段大小 | 64 B |

字典 `0x1:0x04` 总长 1992 B，一次 READ 可完整返回。

---

## 5. 光学配置

### 5.1 原子光学配置 `0x2:0x20`

12 B：

| 偏移 | 类型 | 字段 | 说明 |
| --- | --- | --- | --- |
| 0 | u32 | exposure_us | 曝光，单位 us |
| 4 | u32 | frame_rate_x100 | 帧率 ×100 |
| 8 | u16 | gain_x100 | 增益 ×100 |
| 10 | u8 | binning_x | 横向合并档位 |
| 11 | u8 | binning_y | 纵向合并档位 |

写入为原子操作：五项一起校验、一起生效。字段取值由项目标定配置提供；读回值是设备实际生效值，曝光值可能按帧长微调。

Python：

```python
import struct
optics = struct.pack("<IIHBB", exposure_us, fps_x100, gain_x100, bin_x, bin_y)
camera.write(0x02, 0x20, 0, optics)
print(camera.read(0x02, 0x20).data.hex())
```

C：

```c
uint8_t optics[12] = {0};   /* 按上表布局填入项目标定值 */
uint8_t result = 0;
otl_client_write(c, 0x02, 0x20, 0, optics, sizeof(optics), &result);
```

C++：

```cpp
std::vector<std::uint8_t> optics(12);   // 按上表布局填入项目标定值
camera.write(0x02, 0x20, 0, optics);
```

`exposure_us`、`fps_x100`、`gain_x100`、`bin_x`、`bin_y` 由项目标定配置提供。

### 5.2 单项参数

| 对象 | 类型 | 说明 |
| --- | --- | --- |
| `0x2:0x01` exposure_us | u32 | 只改曝光，其它字段保持 |
| `0x2:0x04` binning | u8×2 | `x`, `y` |
| `0x2:0x0F` frame_rate_x100 | u32 | 帧率 ×100 |

单项写入与 `0x2:0x20` 使用同一套校验规则。

### 5.3 状态规则

- 采集或预览进行中修改合并（binning）返回 `STATE`；
- 采集或预览进行中可修改曝光/帧率/增益；
- 超出设备标定范围返回 `INVALID`；
- 设备执行失败返回 `FAILED`；
- 写入后应读回 `0x2:0x20` 确认实际生效值。
---

## 6. 预览

### 6.1 预览源

`0x7:0x01` 返回 3 条：

| source | 名称 | 含义 |
| --- | --- | --- |
| 0 | `hyperspectral` | 高光谱主相机 |
| 1 | `rgb` | RGB 副相机 |
| 2 | `waterfall` | 瀑布图 |

每条记录：`source(1) state(1) name_len(1) name`。`state`：0 可用、1 使用中、2 忙、3 不可用。

### 6.2 切换视频类型

写 `0x7:0x02`：

| 值 | 视频 |
| --- | --- |
| 0 | 高光谱 |
| 1 | RGB |
| 2 | 瀑布图 |

```python
camera.write(0x07, 0x02, 0, b"\x01")   # 切到 RGB
print(camera.read(0x07, 0x02).data[0])
```

设备收到写入后立即切换实际视频源。

### 6.3 预览状态与档位

`0x7:0x03` 10 B：

| 偏移 | 类型 | 字段 |
| --- | --- | --- |
| 0 | u32 | stream_id |
| 4 | u8 | state（0 空闲，1 推流） |
| 5 | u8 | source（0/1/2） |
| 6 | u16 | fps_x10 |
| 8 | u16 | last_frame_age_ms |

`0x7:0x04` 每条 12 B：

| 偏移 | 类型 | 字段 | 说明 |
| --- | --- | --- | --- |
| 0 | u8 | profile_id | 设备分配 |
| 1 | u8 | codec | 编码格式（H.264） |
| 2 | u16 | width | 当前视频宽度 |
| 4 | u16 | height | 当前视频高度 |
| 6 | u16 | fps_x10 | 当前帧率 ×10 |
| 8 | u32 | bitrate_kbps | 设备返回当前码率 |

### 6.4 启动与停止

```python
stream_id = camera.preview_start(0, 0, 0)
print("stream", stream_id)
camera.preview_stop(stream_id)
```

- `preview_start` 参数：`source(1) profile(1) transport(1)`，`transport=0` 表示 RTSP；
- 设备以 `0x7:0x02` 当前视频类型为准，返回 `stream_id`；
- 完成事件 `0x0030`（启动）、`0x0031`（停止），公共完成头 `job_kind=4`，`job_id=stream_id`；
- RTSP 地址读 `0x7:0x07`，为 `rtsp://<设备IP>:8554/OptTrace`。

```python
uri = camera.get_preview_uri()
```

---

## 7. 采集

### 7.1 启动

ACTION `0x3:0x01`：

```text
请求：mode(u8) | name_len(u8) | name(name_len B, ≤32)
应答：task_id(u32) | session_id(u32) | params_hash(u32)，RESULT=ACCEPTED
```

```python
start = camera.start_acquisition(0, "demo_001")
print(start.task_id, hex(start.session_id), hex(start.params_hash))
```

- `mode` 填 0（立即开始）；
- `name` 为会话名，≤32 B；留空时设备按 UTC 时间生成；
- `session_id` 等于会话目录名的 CRC32C，可直接用于 `0x8` 文件接口；
- `params_hash` 是本次采集使用的光学配置 CRC32C；
- 设备已在采集时返回 `STATE`。

### 7.2 启动完成与失败

| 事件 | 含义 |
| --- | --- |
| `0x0010` | 启动完成，`result=0`，开始写入数据；此事件的统计字段为 0 |
| `0x0401` | 启动失败，`result=1`，记录失败原因 |

收到 `0x0010` 后读 `0x3:0x10` 确认 `state=2`（RUNNING）。

### 7.3 停止与中断

```python
camera.stop_acquisition(0)     # 正常停止：0x0011 + 0x0013(reason=0)
camera.abort_acquisition(1)    # 中断，完成事件 0x0012
```

- `stop` 参数 `mode(u8)` 填 0；
- `abort` 参数 `reason(u8)`，1 表示用户中断；
- 两者都返回 `ACCEPTED` 和 `task_id`，最终结果以完成事件为准。

### 7.4 完成事件与统计

完成事件公共头 18 B：

| 偏移 | 类型 | 字段 |
| --- | --- | --- |
| 0 | u8 | job_kind（1 任务，2 会话，3 维护，4 预览） |
| 1 | u32 | job_id |
| 5 | u32 | task_id |
| 9 | u32 | session_id |
| 13 | u8 | result（0 成功，1 失败，2 中止） |
| 14 | u32 | detail |

采集类完成事件在公共头后追加 20 B：

| 偏移 | 类型 | 字段 |
| --- | --- | --- |
| 18 | u32 | frames |
| 22 | u32 | dropped |
| 26 | u64 | bytes |
| 34 | u32 | duration_ms |

`0x0011`（停止）、`0x0012`（中断）和 `0x0013`（采集结束）携带实际统计；`0x0010` 的统计为 0；`0x0401` 的统计为 0。

### 7.5 活动任务

`0x3:0x10` 21 B：

| 偏移 | 类型 | 字段 |
| --- | --- | --- |
| 0 | u32 | task_id |
| 4 | u32 | session_id |
| 8 | u8 | task_state |
| 9 | u64 | start_utc_ns |
| 17 | u32 | params_hash |

`task_state`：

| 值 | 状态 |
| --- | --- |
| 0 | NONE |
| 1 | STARTING |
| 2 | RUNNING |
| 3 | STOPPING |
| 4 | COMPLETED |
| 5 | FAILED |
| 6 | ABORTED |

---

## 8. 存储

| 对象 | 类型 | 说明 |
| --- | --- | --- |
| `0x5:0x01` total_bytes | u64 | 存储总容量（字节） |
| `0x5:0x02` free_bytes | u64 | 剩余容量（字节） |
| `0x5:0x03` storage_status | u8 | 0 已挂载，5 无介质 |
| `0x5:0x04` estimate_space | u64 | 参数 `runtime_s(u32) mode(u8)`，返回所需字节 |
| `0x5:0x05` storage.format | action | 参数 `target(u8) quick(u8) confirm(u32)` |
| `0x5:0x06` format_progress | struct | `percent(u8) eta_s(u32)` |

空间估算：

```python
need = camera.estimate_space(1800, 0)
```

格式化：

```python
camera.format_storage(0, 0)     # target=0 内置，quick=0 完整
```

确认令牌 `confirm = 0x4F544C46` 由 SDK 填入。格式化事件：

| 事件 | 含义 |
| --- | --- |
| `0x0024` | 开始格式化，无数据 |
| `0x0022` | 格式化完成，公共完成头 `job_kind=3` |

格式化期间 `device_state=6`（MAINTENANCE），采集请求返回 `STATE`。格式化会清空存储数据。

格式化进度读 `0x5:0x06`，或 `camera.get_format_progress()`。

---

## 9. 标定

```python
camera.calibrate(0, 0)          # type=0, mode=0
```

ACTION `0x3:0x05`，返回 `job_id`，`RESULT=ACCEPTED`。完成事件 `0x0021`（公共完成头 `job_kind=3`），`result=0` 成功。标定期间设备保持可连接，采集请求返回 `STATE`。

---

## 10. 时间、GPS 与遥测

### 10.1 时间同步

`MGMT 0x02 time.set`：

```text
请求：utc_ns(u64) | uncertainty_ns(u32)     （12 B）
应答：applied_utc_ns(u64)
```

```python
import time
camera.time_set(time.time_ns())
print(camera.get_time_now())
```

`MGMT 0x09 time.probe` 返回：`mono_ns(u64) | mono_ns(u64) | uncertainty_ns(u32)`。

`0x6:0x01 time_now` 21 B：

| 偏移 | 类型 | 字段 |
| --- | --- | --- |
| 0 | u64 | utc_ns |
| 8 | u64 | mono_ns |
| 16 | u8 | gps_valid |
| 17 | u32 | accuracy_ns |

### 10.2 GPS/姿态注入

写 `0x6:0x03`，50 B：

| 偏移 | 类型 | 字段 |
| --- | --- | --- |
| 0 | u64 | utc_ns |
| 8 | f64 | longitude_deg |
| 16 | f64 | latitude_deg |
| 24 | f32 | altitude_m |
| 28 | f32 | yaw_deg |
| 32 | f32 | roll_deg |
| 36 | f32 | pitch_deg |
| 40 | f32 | position_accuracy_m |
| 44 | f32 | attitude_accuracy_deg |
| 48 | u8 | flags |
| 49 | u8 | source |

设备使用 UTC、经纬度、高度、偏航/横滚/俯仰写入采集元数据。

```python
import struct
gps = struct.pack("<QddffffffBB", utc_ns, lon, lat, alt, yaw, roll, pitch, 0.0, 0.0, 0x0F, 0)
camera.write(0x06, 0x03, 0, gps)
```

高度基准 `0x6:0x04` 为 f32（米），可读写。

### 10.3 遥测

订阅：

```python
camera.subscribe(1, 1000)
while True:
    tm = camera.poll_telemetry(1000)
    if tm:
        print(tm.device_state, tm.task_state, tm.free_bytes, tm.temp_dc / 10.0)
```

遥测页 1 字段：

| 字段 | 说明 |
| --- | --- |
| seq | 递增序号 |
| flags | bit0 有任务，bit1 有错误 |
| device_state | 2 IDLE / 3 ACQUIRING / 4 STOPPING / 5 FAULT / 6 MAINTENANCE |
| task_state | 0..6，同 `0x3:0x10` |
| task_id | 当前任务号 |
| total_bytes / free_bytes | 存储容量/剩余 |
| temp_dc | 温度 ×10 |
| error_count | 错误计数 |
| uptime_ms | 运行时间 |

也可以直接读 `0x4:0x10`，返回 33 B，字段顺序与上表一致（`seq(u16) flags(u8) device_state(u8) task_state(u8) task_id(u32) total(u64) free(u64) temp(i16) error_count(u16) uptime(u32)`）。

---

## 11. 会话与文件

### 11.1 会话列表

```python
sessions = camera.list_sessions()
for s in sessions:
    print(hex(s.session_id), s.state, s.created_utc_ns)
```

每条 17 B：

| 偏移 | 类型 | 字段 |
| --- | --- | --- |
| 0 | u32 | session_id（会话目录名 CRC32C） |
| 4 | u8 | state（2 运行中，4 已完成） |
| 5 | u32 | task_id（当前为 0） |
| 9 | u64 | created_utc_ns |

`0x8:0x02 session_describe`：参数 `session_id(u32)`，返回同结构 17 B。

### 11.2 文件列表

```python
files = camera.list_files(session.session_id)
for f in files:
    print(f.file_id, f.kind, f.size, f.name)
```

每条 `17 + name_len` B：

| 偏移 | 类型 | 字段 |
| --- | --- | --- |
| 0 | u16 | file_id（按名称排序，1 开始） |
| 2 | u8 | kind（0 原始，1 元数据，2 预览图，3 标定） |
| 3 | u8 | flags（bit0 完整，bit1 可读） |
| 4 | u64 | size |
| 12 | u32 | crc32c |
| 16 | u8 | name_len |
| 17 | bytes | name（会话目录内相对路径，≤64 B） |

文件 ≤256 KiB 时设备计算 CRC32C 并置 flags bit0；更大的文件 flags bit0 为 0，CRC 为 0。

### 11.3 范围读取

```python
data = camera.read_file(session.session_id, file.file_id, 0, 65536)
```

参数 18 B：`session_id(u32) file_id(u16) offset(u64) length(u32)`。单次最多返回 64 KiB；大文件按 offset 分片读取。

### 11.4 删除会话

```python
camera.delete_session(session.session_id)
```

ACTION `0x3:0x04`：参数 `session_id(u32) confirm(u32)`，确认令牌 `0x4F544C21` 由 SDK 填入。完成事件 `0x0020`（公共完成头 `job_kind=2`）。采集进行中删除返回 `STATE`。

---

## 12. 日志与故障

| 功能 | 接口 |
| --- | --- |
| 日志等级 | `0xA:0x01`，u8，0..3，读写 |
| 故障清除 | `MGMT 0x08 fault.clear`，返回 OK |
| 最近错误 | `0x4:0x03`，20 B（本设备为 0 值） |
| 错误计数 | 遥测页 1 的 `error_count` |

```python
camera.write(0x0A, 0x01, 0, b"\x02")
camera.request_tid(0x01, 0x00, 0x08, 0x00, 0, b"")
```

---

## 13. 事件与错误处理

### 13.1 事件表

| 事件 | 含义 | 数据 |
| --- | --- | --- |
| `0x0010` | 采集启动完成 | 公共头 + 统计（0） |
| `0x0011` | 采集停止完成 | 公共头 + 统计 |
| `0x0012` | 采集中断完成 | 公共头 + 统计 |
| `0x0013` | 采集结束（所有结束方式） | 公共头 + 统计 + `finish_reason(1)` |
| `0x0401` | 采集启动失败 | 公共头 + 统计（0） |
| `0x0020` | 会话删除完成 | 公共头 |
| `0x0021` | 标定完成 | 公共头 |
| `0x0022` | 格式化完成 | 公共头 |
| `0x0024` | 格式化开始 | 无数据 |
| `0x0030` | 预览启动完成 | 公共头，`job_kind=4` |
| `0x0031` | 预览停止完成 | 公共头，`job_kind=4` |
| `0x0A01` | 授权状态 | `state(u8) detail(u16)` |

事件等级：0 信息、2 错误、3 严重。

### 13.2 事件循环

```python
while True:
    ev = camera.poll_event(500)
    if ev is None:
        continue
    if ev.code in (0x0010, 0x0011, 0x0012, 0x0013, 0x0401):
        kind = ev.data[0]
        job_id = int.from_bytes(ev.data[1:5], "little")
        task_id = int.from_bytes(ev.data[5:9], "little")
        session_id = int.from_bytes(ev.data[9:13], "little")
        result = ev.data[13]
        detail = int.from_bytes(ev.data[14:18], "little")
        print(hex(ev.code), kind, job_id, task_id, session_id, result, detail)
```

`poll_event` 的 timeout 必须大于 0；`timeout=0` 不读取链路。

### 13.3 命令与事件的关系

- `RESULT=0` 是完成；`RESULT=1` 只是受理；
- 采集/标定/格式化/删除的最终结果看对应完成事件；
- `0x0010` 是采集启动完成，不是采集结束；
- 采集结束看 `0x0013`（所有结束方式），`0x0011`/`0x0012` 只表示对应动作完成；

`0x0013` 的 `finish_reason`：0 `host-stop`、1 `duration`、2 `camera-stop`、3 `storage-low`、4 `error`、5 `abort`；未定义值按原始数字显示。
- 完成事件中的 `result` 与普通 `RESULT` 是两套编码，不能混用。

### 13.4 重连与幂等

- ACTION 失败不自动重放；重连后读 `0x3:0x10` 确认状态；
- 同一条 ACTION 在 2000 ms 内用同一 TID 重发，设备返回上次结果，不重复执行；
- 更换 TID 会被当作新请求。

### 13.5 错误处理

```python
from otl_sdk import OtlError, Response

try:
    response = camera.set_preview_source(1)
except OtlError as exc:
    print("链路/超时:", exc)
else:
    if response.result == 4:
        print("设备未声明该能力")
    elif response.result == 6:
        print("未授权")
```

- 传输失败/超时：SDK 抛异常（Python/C++）或返回 -1（C），`otl_last_error()` 给出原因；
- `UNSUPPORTED(4)`：按能力位隐藏入口；
- `DENIED(6)`：检查授权；
- `STATE(3)`：读 `0x3:0x10` 或遥测，按当前状态重试。

---

## 14. 完整流程示例（Python）

```python
import struct
import time
from otl_sdk import Client

with Client.tcp("<device-ip>", 9100, node_id=1) as camera:
    ident = camera.identify()
    caps = camera.get_capability_bitmap()
    assert caps & (1 << 1), "设备未声明采集能力"

    camera.hello(0x43414A53)
    camera.subscribe(1, 1000)

    # 1. 光学配置
    camera.write(0x02, 0x20, 0, struct.pack("<IIHBB", exposure_us, fps_x100, gain_x100, bin_x, bin_y))
    actual = camera.read(0x02, 0x20).data
    print("optics:", actual.hex())

    # 2. 预览
    camera.write(0x07, 0x02, 0, b"\x00")
    stream = camera.preview_start(0, 0, 0)
    print("preview:", camera.get_preview_uri(), stream)

    # 3. 采集
    start = camera.start_acquisition(0, "demo_001")
    while True:
        ev = camera.poll_event(500)
        if ev and ev.code in (0x0010, 0x0401):
            print("start event", hex(ev.code), "result", ev.data[13])
            break

    time.sleep(10)

    # 4. 停止并等待完成
    camera.stop_acquisition(0)
    while True:
        ev = camera.poll_event(500)
        if ev and ev.code == 0x0011:
            frames = int.from_bytes(ev.data[18:22], "little")
            dropped = int.from_bytes(ev.data[22:26], "little")
            nbytes = int.from_bytes(ev.data[26:34], "little")
            duration = int.from_bytes(ev.data[34:38], "little")
            print("stop:", frames, dropped, nbytes, duration)
            break

    # 5. 取文件
    sessions = camera.list_sessions()
    target = next(s for s in sessions if s.session_id == start.session_id)
    files = camera.list_files(target.session_id)
    raw = next(f for f in files if f.kind == 0)
    chunk = camera.read_file(target.session_id, raw.file_id, 0, 65536)
    print("file:", raw.name, len(chunk))

    camera.preview_stop(stream)
```

---

## 15. 运行检查表

| 检查项 | 正确值/操作 |
| --- | --- |
| TCP 9100 可连接 | 是 |
| `identify` 序列号 | 非空 |
| 授权 `state` | 0 |
| 能力位 | `0x02227EFF` |
| 字典 | 59 条，rev=2，CRC 有效 |
| 光学配置读回 | 与写入一致或为设备实际值 |
| 预览源 | 高光谱/RGB/瀑布 3 条 |
| 采集启动 | `0x0010`，`active_task.state=2` |
| 采集停止 | `0x0011`，统计字段有值 |
| 会话列表 | 包含本次 `session_id` |
| 文件列表 | `file_id`、`size`、`name` 正常 |
| 范围读取 | 单次 ≤64 KiB |

---

## 16. 常见问题

**连接被拒绝/超时**  
确认设备 IP、`9100` 端口和网线；设备只接受一个 CP 客户端，先断开旧连接。

**所有请求返回 DENIED**  
检查授权：`0x0:0x30 state` 应为 0；授权文件按设备序列号绑定，序列号未就绪时业务不启用。

**`identify` 序列号为空**  
设备未授权或序列号未就绪；检查设备连接与供电。

**写入光学配置返回 STATE**  
采集中修改了 binning；停止采集或预览后再写。

**`0x0010` 收到后以为采集结束**  
`0x0010` 是启动完成；采集结束看 `0x0011`/`0x0012`。

**文件读取被截断**  
单次最多 64 KiB；按 offset 分片读取。

**保存的会话 ID 与启动返回不一致**  
设备固件 1.0.0 中两者一致（均为会话目录名 CRC32C）。
