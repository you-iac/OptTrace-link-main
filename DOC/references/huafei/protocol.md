# huafei 以太网调试上位机 —— 设备通信协议规范

> 本文档描述上位机（`huafei_gui.py` / `huafei_gui` C++ 版）与设备端 `simple_server.c`
> 之间的 TCP 应用层协议。内容依据 Python 版 `huafei_gui.py`、C++ 版
> `src/protocol/protocol.cpp`、`src/app.cpp`，以及用模拟设备（`scripts/mock_device.py`）
> 抓到的真实收发字节整理。
>
> - 协议版本：v2.0（与上位机 v2.0 对应）
> - 传输层：TCP，默认端口 **9001**
> - 端序：**全部小端（little-endian）**
> - 参考实现：`src/protocol/protocol.{hpp,cpp}`（C++）、`huafei_gui.py` 第 48~107、374~482 行（Python）

---

## 目录

1. [通信模型](#1-通信模型)
2. [帧格式](#2-帧格式)（[长度范围](#21-长度与合法范围) / [补齐](#22-载荷补齐padding) / [校验和示例](#23-校验和示例)）
3. [命令字一览](#3-命令字一览)
4. [应答约定](#4-应答约定)
5. [命令详解](#5-命令详解)（[项目控制](#51-项目控制) / [存储](#52-存储) / [相机 / 视频](#53-相机--视频) / [GPS](#54-gps--姿态注入0x08)）
6. [设备主动上报：心跳](#6-设备主动上报心跳0x09)
7. [解析规则（粘包/半包/重同步）](#7-解析规则粘包--半包--重同步)
8. [一次完整会话示例](#8-一次完整会话示例)
9. [参考实现](#9-参考实现)
10. [待确认 / 设备端注意项](#10-待确认--设备端注意项)
11. [设备端实现检查清单](#11-设备端实现检查清单)
12. [媒体流（RTSP）](#12-媒体流rtsp非本文协议的一部分)
13. [附录](#附录-a常量速查)

---

## 1. 通信模型

```
          上位机（TCP 客户端，单连接）                    设备（TCP 服务端，9001）
   ┌──────────────────────────────────┐         ┌──────────────────────────────────┐
   │  用户操作 → 组帧 → sendall()      │ ──────► │  解帧 → 执行命令 → 回一帧应答      │
   │                                  │         │                                  │
   │  RX 线程 recv() → 解帧 → 分发      │ ◄────── │  应答帧 + 周期性心跳帧（0x09）     │
   └──────────────────────────────────┘         └──────────────────────────────────┘
```

- **单连接**：一个上位机进程只保持一条 TCP 连接；不做多路复用、无会话/握手/鉴权。
- **命令-应答**：上位机每发一条命令，设备回**一帧**应答；**没有请求 ID**，
  应答靠 `payload[0]` 的命令字与请求匹配（同一条命令连续发送时无法区分先后）。
- **设备主动上报**：设备周期推送心跳帧（`0x09`），上位机据此刷新底部状态栏。
  上位机**不发送**心跳，也不做应用层保活。
- 上位机侧参数：连接超时 4 s、`TCP_NODELAY` 打开、`recv` 超时 1 s
  （超时仅表示本周期无数据，**不视为断线**）；断线后不自动重连，需用户手动重连。

---

## 2. 帧格式

```
        +----+----+----+----+------+------+---------------------+-------+
        | FF | 5A | 5B | 5C |len_L |len_H |   payload (N-1 B)   |  sum  |
        +----+----+----+----+------+------+---------------------+-------+
```

即：4 字节帧头 + 2 字节长度（小端）+ `N-1` 字节载荷 + 1 字节校验和，共 `6 + N` 字节。

| 字段 | 长度 | 说明 |
| ---- | ---- | ---- |
| 帧头 | 4 B | 固定 `FF 5A 5B 5C`（`FRAME_HEAD`） |
| 长度 | 2 B | **无符号 16 位小端**，值 `N = payload 长度 + 1`（1 是末尾校验和字节本身） |
| 载荷 payload | `N-1` B | 第 1 字节为命令字（`func`），其后为参数 |
| 校验和 | 1 B | `sum(payload) & 0xFF`，**只累加 payload，不含帧头与长度字段** |

- 整帧长度 = `6 + N`，其中 `N = len(payload) + 1`。
- 因此仅看长度字段即可算出整帧长度：`总长 = 7 + len(payload)`。

### 2.1 长度与合法范围

| 约束 | 值 | 说明 |
| ---- | -- | ---- |
| payload 最小长度 | **5 B** | 上位机发送前会补 0，见 2.2 |
| 长度字段合法范围 | `6 ≤ N ≤ 8192` | 超出即判为非法长度，触发字节级重同步（§7） |
| 对应 payload 范围 | `5 ≤ len(payload) ≤ 8191` | 理论最大帧长 8198 字节 |

> 注意：`N < 6` 会被接收端判为**非法长度**并丢弃。也就是说，即使命令只有 1 个字节，
> 也**必须**补齐到 5 字节 payload（`N = 6`）才能被正确接收。

### 2.2 载荷补齐（padding）

上位机组帧前会把 payload 补到至少 5 字节，用 `0x00` 填充，例如：

| 命令 | 真实载荷 | 补齐后 payload |
| ---- | -------- | -------------- |
| `START_PROJ` (0x11) | `11` | `11 00 00 00 00` |
| `GET_VIDEO_TYPE` (0x18) | `18` | `18 00 00 00 00` |

设备侧解析时应**按命令字决定实际使用多少字节**，多余补零忽略。

### 2.3 校验和示例

`START_PROJ`：payload = `11 00 00 00 00`，`sum = 0x11`，故：

```
FF 5A 5B 5C 06 00 11 00 00 00 00 11
└──帧头───┘ └len┘ └── payload ──┘ └sum┘
```

`GET_NEED_SPACE(runtime=1800s)`：payload = `15 08 07 00 00`，`0x15+0x08+0x07 = 0x24`：

```
FF 5A 5B 5C 06 00 15 08 07 00 00 24
```

---

## 3. 命令字一览

方向：`H→D` 上位机发往设备，`D→H` 设备发往上位机。

| 命令字 | 名称 | 方向 | 说明 | 请求参数 | 应答载荷 |
| ------ | ---- | ---- | ---- | -------- | -------- |
| `0x08` | `GPS_DATA` | H→D | 注入 GPS/姿态数据 | `<Qddffff`（40 B） | `[08][err][pad…]` |
| `0x09` | `HEARTBEAT` | D→H | 周期性状态上报 | — | `[09][total u32][free u32][state u8]` |
| `0x10` | `STOP_PROJ` | H→D | 停止项目 | 无 | `[10][err][pad…]` |
| `0x11` | `START_PROJ` | H→D | 开始项目 | 无 | `[11][err][pad…]` |
| `0x12` | `AUTO_CALIBRATION` | H→D | 自动标定（日光传感器） | 无 | `[12][err][pad…]` |
| `0x13` | `PROJ_INTERRUPT` | H→D | 中断项目并删除已采集目录 | 无 | `[13][err][pad…]` |
| `0x14` | `FORMAT_SSD` | H→D | 格式化 SSD（危险） | 无 | `[14][err][pad…]` |
| `0x15` | `GET_NEED_SPACE` | H→D | 查询指定时长所需空间 | `u32 runtime_s` | `[15][u32 need_mb][pad…]` |
| `0x16` | `SET_FLIGHT_HEIGHT` | H→D | 设置飞行高度 | `u32 height` | `[16][err][pad…]` |
| `0x17` | `SET_VIDEO_TYPE` | H→D | 设置视频类型 | `u32 type` | `[17][err][pad…]` |
| `0x18` | `GET_VIDEO_TYPE` | H→D | 读取当前视频类型 | 无 | `[18][u32 type][pad…]` |

`err`：`0x00` = 成功，非 0 = 失败（具体错误码含义未在协议中约定，上位机只打印十六进制值）。

上位机对未知命令字的显示为 `0xNN`（如 `0x0A`），不会被当成错误。

---

## 4. 应答约定

### 4.1 普通命令应答

```
payload[0] = 命令字（回显请求的 func）
payload[1] = err（0=OK，非 0=失败）
payload[2..] = 0x00 补齐
```

示例（`START_PROJ` 成功 / 失败）：

```
FF 5A 5B 5C 06 00 11 00 00 00 00 11      ← 成功（err=0）
FF 5A 5B 5C 06 00 11 05 00 00 00 16      ← 失败（err=0x05）
```

> 上位机判定：`err = (len(payload) > 1) ? payload[1] : 0`。
> 即**应答至少要 2 字节**，否则被当作成功。

### 4.2 带返回值的帧

`GET_NEED_SPACE`、`GET_VIDEO_TYPE` 的应答以及心跳帧（`HEARTBEAT`）**不带 `err` 字段**，
而是直接携带数据（见 §5、§6）；上位机按 payload 长度判断：
`len(payload) ≥ 5` 才读 `payload[1..4]` 的小端 u32。

---

## 5. 命令详解

### 5.1 项目控制

| 命令 | 请求载荷 | 成功应答 | 备注 |
| ---- | -------- | -------- | ---- |
| `START_PROJ` | `11 00 00 00 00` | `11 00 00 00 00` | 开始采集 |
| `STOP_PROJ` | `10 00 00 00 00` | `10 00 00 00 00` | 正常停止（保留数据） |
| `PROJ_INTERRUPT` | `13 00 00 00 00` | `13 00 00 00 00` | **中断并删除已采集目录**，上位机会二次确认 |

### 5.2 存储

**`GET_NEED_SPACE`（0x15）** —— 查询按指定时长录制所需空间

```
请求 payload：15 | runtime_s (u32, 秒)
应答 payload：15 | need_mb  (u32, MB)
```

- 请求示例：`runtime_s = 1800` → `15 08 07 00 00`（1800 = 0x708）
- 应答示例：`need_mb = 12345` → `15 39 30 00 00`；上位机显示
  `需要空间 12345 MB (12.06 GB)`（GB = MB / 1024）。
- ⚠️ 该应答的第 2 字节起**是数据而不是 err**：若设备按普通应答回 `15 [err] 00 00 00`，
  上位机会把 err 当成 MB 数显示（如 err=0 时显示"需要空间 0 MB"）。

**`FORMAT_SSD`（0x14）** —— 格式化设备 SSD（不可恢复，上位机会弹危险确认框）

```
请求：14 00 00 00 00        应答：14 [err] 00 00 00
```

### 5.3 相机 / 视频

**`SET_FLIGHT_HEIGHT`（0x16）**

```
请求：16 | height (u32)     应答：16 [err] 00 00 00
```

- 示例：`height = 100` → `16 64 00 00 00`（校验和 `0x7A`）
- 单位由设备端定义（上位机只做整数透传与合法性检查 `height ≥ 0`）。

**视频类型取值**（`0x17` / `0x18`）：

| 值 | 含义 | 上位机显示 |
| -- | ---- | ---------- |
| `0` | 高光谱 | `高光谱 HS` |
| `1` | 可见光 | `可见光 RGB` |
| `2` | 瀑布图 | `瀑布图 WF` |
| 其它 | 未知 | `未知` |

**`SET_VIDEO_TYPE`（0x17）**

```
请求：17 | type (u32)       应答：17 [err] 00 00 00
```

示例：`type = 2` → `17 02 00 00 00`（校验和 `0x19`）

**`GET_VIDEO_TYPE`（0x18）**

```
请求：18 00 00 00 00        应答：18 | type (u32)
```

应答示例：`type = 2` → payload `18 02 00 00 00`；上位机读到后会把界面上的单选框切到 `瀑布`。

**`AUTO_CALIBRATION`（0x12）** —— 自动标定（日光传感器）

```
请求：12 00 00 00 00        应答：12 [err] 00 00 00
```

### 5.4 GPS / 姿态注入（0x08）

请求载荷为 41 字节：命令字 + `struct.pack('<Qddffff')`（等价于 C 结构体
`uint64_t + double×2 + float×4`，**按小端逐字段序列化，无对齐填充**）。

| 偏移 | 类型 | 长度 | 字段 | 说明 |
| ---- | ---- | ---- | ---- | ---- |
| 0 | `uint8` | 1 | 命令字 | 固定 `0x08` |
| 1 | `uint64` | 8 | `utc` | Unix 时间戳（秒） |
| 9 | `double` | 8 | `lon` | 经度（十进制度，如 `116.397128`） |
| 17 | `double` | 8 | `lat` | 纬度（十进制度，如 `39.916527`） |
| 25 | `float` | 4 | `alt` | 高度（m） |
| 29 | `float` | 4 | `yaw` | 偏航角 |
| 33 | `float` | 4 | `roll` | 横滚角 |
| 37 | `float` | 4 | `pitch` | 俯仰角 |
| 41 | — | — | — | payload 结束（`N = 42 = 0x2A`） |

完整示例（`utc=1794363258, lon=116.397128, lat=39.916527, alt=50.0, yaw=roll=pitch=0`）：

```
FF 5A 5B 5C 2A 00 08
   7A CF F3 6A 00 00 00 00        utc   = 0x6AF3CF7A = 1794363258
   DB 14 8F 8B 6A 19 5D 40        lon   = 116.397128
   54 73 B9 C1 50 F5 43 40        lat   = 39.916527
   00 00 48 42                    alt   = 50.0
   00 00 00 00                    yaw   = 0
   00 00 00 00                    roll  = 0
   00 00 00 00                    pitch = 0
6A                                 sum
```

应答：`08 [err] 00 00 00`（上位机日志显示 `← GPS_DATA: OK`）。

> 说明：`utc` 取自界面「UTC(s)」，初始由「用当前时间填充」写入 `int(time.time())`；
> 经纬度/高度/姿态来自界面输入框，**点击发送时会先把这些数值写回配置文件，再发帧**。

---

## 6. 设备主动上报：心跳（0x09）

```
payload：09 | total_mb (u32) | free_mb (u32) | state (u8)      共 10 字节
帧    ：FF 5A 5B 5C 0B 00 09 A0 86 01 00 50 C3 00 00 01 44
```

| 偏移 | 类型 | 字段 | 说明 |
| ---- | ---- | ---- | ---- |
| 0 | `uint8` | 命令字 | `0x09` |
| 1 | `uint32` | `total_mb` | 磁盘总容量（MB） |
| 5 | `uint32` | `free_mb` | 剩余容量（MB） |
| 9 | `uint8` | `state` | `0` = 空闲，非 0 = 运行中 |

上位机处理：

- 状态栏显示 `总容量 / 剩余 / 已用% / 项目状态 / 更新时间`：
  `used = max(total - free, 0)`，`pct = used / total * 100`，
  容量同时换算 GB（`MB / 1024`，保留 1 位小数）。
- 日志限频：**状态变化时立即记录**，否则每 10 秒最多一条
  （`← 心跳: 总 100000 MB, 剩 50000 MB (50.0% 已用), 运行中`）。
- `len(payload) < 10` 时记 `WARN 心跳帧长度异常 (n)`，不更新状态栏。
- 心跳帧不会回 `err`，也不要求上位机应答。

---

## 7. 解析规则（粘包 / 半包 / 重同步）

接收端把 `recv()` 收到的字节流追加到缓冲区，然后循环：

```
while (缓冲区长度 >= 6) {
    pos = 缓冲区中查找帧头 FF 5A 5B 5C
    if (pos < 0) {                  // 没有帧头：丢垃圾，但保留最后 3 字节
        若长度 > 3: 丢弃 [0, len-3)
        break
    }
    if (pos > 0) { 丢弃 [0, pos); continue; }   // 帧头前面的垃圾

    n = u16_le(缓冲区[4..5])
    if (n < 6 || n > 8192) {        // 非法长度：字节级重同步
        记 WARN "非法长度 n，重同步"
        丢弃 1 字节; continue        // 只丢 1 字节，以便在脏数据里重新找到帧头
    }
    if (缓冲区长度 < 6 + n) break    // 半包：等更多数据

    raw = 缓冲区[6 .. 6+n)           // payload + 校验字节
    if (sum(raw[0..n-2]) != raw[n-1]) {
        记 ERROR "校验错误: <整帧 HEX>"
        丢弃整帧; continue           // 不重传、不请求重发
    }
    交给上层：payload = raw[0 .. n-2]
    丢弃整帧
}
```

要点：

1. **帧头可能跨包**：找不到帧头时只保留最后 3 字节（`FF 5A 5B` 可能被切在两次 `recv` 之间）。
2. **非法长度只丢 1 字节**，而不是丢掉整个"看起来的帧"，这样能在脏数据中逐字节重新同步。
3. **校验失败丢弃整帧**，不重传；协议没有 ACK/重发机制，可靠性由 TCP 保证，
   校验只用于发现设备端组帧错误。
4. 缓冲区是流式的，**不假设一次 `recv` 等于一帧**：TCP 是字节流，设备可能把多条命令的
   应答（或应答+心跳）合并发送，也可能被拆成多个 TCP 段。

---

## 8. 一次完整会话示例

```
H→D  FF 5A 5B 5C 06 00 11 00 00 00 00 11        START_PROJ
D→H  FF 5A 5B 5C 06 00 11 00 00 00 00 11        START_PROJ: OK
D→H  FF 5A 5B 5C 0B 00 09 A0 86 01 00 50 C3 00 00 01 44   ← 心跳（total=100000, free=50000, state=1）

H→D  FF 5A 5B 5C 06 00 15 08 07 00 00 24        GET_NEED_SPACE(1800s)
D→H  FF 5A 5B 5C 06 00 15 39 30 00 00 7E        need = 12345 MB

H→D  FF 5A 5B 5C 06 00 18 00 00 00 00 18        GET_VIDEO_TYPE
D→H  FF 5A 5B 5C 06 00 18 02 00 00 00 1A        type = 2（瀑布图）

H→D  FF 5A 5B 5C 2A 00 08 7A CF F3 6A 00 00 00 00 DB 14 8F 8B 6A 19 5D 40
     54 73 B9 C1 50 F5 43 40 00 00 48 42 00 00 00 00 00 00 00 00 00 00 00 00 6A
D→H  FF 5A 5B 5C 06 00 08 00 00 00 00 08        GPS_DATA: OK
```

上位机对应的日志输出：

```
[SEND] → START_PROJ（补齐 1→5）
      payload[5]: 11 00 00 00 00
      帧: FF 5A 5B 5C 06 00 11 00 00 00 00 11
[RECV] ← START_PROJ: OK
[RECV] ← 心跳: 总 100000 MB, 剩 50000 MB (50.0% 已用), 运行中
```

---

## 9. 参考实现

### 9.1 组帧（Python）

```python
FRAME_HEAD = b'\xff\x5a\x5b\x5c'
MIN_PAYLOAD_LEN = 5

def checksum(data: bytes) -> int:
    return sum(data) & 0xFF

def pad_payload(payload: bytes) -> bytes:
    if len(payload) < MIN_PAYLOAD_LEN:
        payload += b'\x00' * (MIN_PAYLOAD_LEN - len(payload))
    return payload

def pack_frame(payload: bytes) -> bytes:
    return (FRAME_HEAD
            + struct.pack('<H', len(payload) + 1)     # 长度 = payload + 校验字节
            + payload
            + bytes([checksum(payload)]))
```

### 9.2 组帧（C++，`src/protocol/protocol.cpp`）

```cpp
std::vector<uint8_t> pack_frame(const std::vector<uint8_t>& payload) {
    std::vector<uint8_t> frame;
    frame.insert(frame.end(), FRAME_HEAD, FRAME_HEAD + sizeof(FRAME_HEAD));
    const uint16_t len_field = static_cast<uint16_t>(payload.size() + 1);
    frame.push_back(static_cast<uint8_t>(len_field & 0xFF));         // 小端低字节
    frame.push_back(static_cast<uint8_t>((len_field >> 8) & 0xFF));  // 小端高字节
    frame.insert(frame.end(), payload.begin(), payload.end());
    frame.push_back(checksum(payload));
    return frame;
}
```

### 9.3 GPS 载荷（手写小端，避免结构体对齐问题）

```cpp
void append_u64_le(std::vector<uint8_t>& out, uint64_t v);
void append_f64_le(std::vector<uint8_t>& out, double v);
void append_f32_le(std::vector<uint8_t>& out, float v);

std::vector<uint8_t> pack_gps(const GpsData& g) {
    std::vector<uint8_t> out;
    append_u64_le(out, g.utc);   // <Q
    append_f64_le(out, g.lon);   // <d
    append_f64_le(out, g.lat);   // <d
    append_f32_le(out, g.alt);   // <f
    append_f32_le(out, g.yaw);
    append_f32_le(out, g.roll);
    append_f32_le(out, g.pitch);
    return out;                  // 40 字节
}
```

### 9.4 设备端伪代码

```c
while (1) {
    int n = recv(fd, buf + len, sizeof(buf) - len, 0);
    if (n <= 0) break;
    len += n;

    while (len >= 6) {
        if (memcmp(buf, "\xff\x5a\x5b\x5c", 4) != 0) { drop_one_byte(); continue; }

        uint16_t flen = buf[4] | (buf[5] << 8);          /* 小端：payload + 1 */
        if (flen < 6 || flen > 8192) { drop_one_byte(); continue; }
        if (len < 6 + flen) break;                        /* 半包：等更多数据 */

        uint8_t *payload = buf + 6;                       /* payload 共 flen-1 字节 */
        if ((uint8_t)(sum(payload, flen - 1)) != payload[flen - 1]) {
            drop_frame(flen); continue;                   /* 校验失败：丢整帧 */
        }

        handle_command(payload[0], payload + 1, flen - 2);/* 参数从 payload[1] 起 */
        drop_frame(flen);
    }
}
```

---

## 10. 待确认 / 设备端注意项

以下是上位机实现里**推断或未约定**的部分，建议与设备端对齐后再固化：

| 项 | 现状 | 建议 |
| -- | ---- | ---- |
| `err` 非 0 的具体含义 | 协议未定义，上位机只打印 `err=0xNN` | 建议在设备端文档中列出错误码表 |
| 心跳 `state` 的其它取值 | 上位机按「非 0 即运行中」处理 | 若需区分「运行/暂停/故障」，需扩展定义 |
| `SET_FLIGHT_HEIGHT` 单位 | 上位机只透传整数 | 建议明确为米（整数） |
| 超长 payload 的应答 | 上位机只读 `payload[1..4]` | 设备端若回更多字节，上位机忽略 |
| 命令是否可并发 | 上位机允许连点（无队列），多条命令按序到达 | 设备端建议逐条处理，不要假设"一问一答"的时序 |
| 主动上报除心跳外的消息 | 上位机按普通应答处理（`payload[1]` 当 err） | 若新增异步消息，需定义新的命令字并先在上位机加白名单 |
| 断线重连 | 上位机不自动重连 | 设备端应允许重复连接，并清理旧连接状态 |

---

## 11. 设备端实现检查清单

- [ ] 帧头固定 `FF 5A 5B 5C`，长度字段 = payload 长度 + 1，**小端**
- [ ] 校验和 = `sum(payload) & 0xFF`，**不含帧头与长度字段**
- [ ] 应答回显 `payload[0] = func`，`payload[1] = err`，其余补 `0x00`
- [ ] 任何应答的 payload 长度 ≥ 5（否则上位机会判非法长度而丢弃）
- [ ] 支持粘包/半包：按长度字段累积，凑够整帧再处理
- [ ] 心跳建议每 1~2 秒发一次，`<IIB` 共 10 字节，容量单位为 MB
- [ ] `GET_NEED_SPACE` 返回 MB（上位机会再除以 1024 显示 GB）
- [ ] `GET_VIDEO_TYPE` / `SET_VIDEO_TYPE` 的类型值 0/1/2 与上位机一致
- [ ] 解析 GPS 载荷时按 41 字节逐字段读取，**不要**直接 `memcpy` 到结构体（对齐差异）
- [ ] 收到未知命令字时回 `[func][err=非0]` 或忽略，但不要关闭连接

---

## 12. 媒体流（RTSP，非本文协议的一部分）

控制通道（TCP 9001）之外，设备还提供一路 RTSP 视频流，默认地址：

```
rtsp://<设备IP>:8554/OptTrace
```

- 上位机在顶栏 IP 变化时会自动把 URL 改成 `rtsp://<新IP>:8554/OptTrace`，也可手工编辑。
- 传输方式：**RTSP interleaved over TCP**（`rtsp_transport=tcp`），并启用低延迟参数
  （`fflags=nobuffer`、`flags=low_delay`、`max_delay=500ms`、`probesize=32KB`、
  `max_analyze_duration=500ms`）。
- 编码：由 FFmpeg 解码 H.264 / HEVC / MJPEG（README 的最小化构建只启用这几类解码器与
  `rtsp/rtp/tcp/udp` 协议），SDP 中应携带 SPS/PPS。
- 假设：**无鉴权**、无会话保持要求；连接失败时上位机每 3 秒重试，并在日志中给出
  FFmpeg 的真实原因（如 `连接超时` / `连接被拒绝`）。
- 该通道与 9001 端口的控制协议相互独立：视频断开不影响命令通道，反之亦然。

---

## 附录 A：常量速查

| 名称 | 值 |
| ---- | -- |
| 默认端口 | `9001` |
| 帧头 | `FF 5A 5B 5C` |
| 固定部分长度 | `6` |
| payload 最小长度 | `5` |
| 长度字段合法范围 | `6 .. 8192` |
| 最大 payload | `8191` |
| 心跳 payload 长度 | `10`（`0x09 + u32 + u32 + u8`） |
| GPS payload 长度 | `41`（`0x08 + <Qddffff>`） |
| 连接超时 / 收超时 | `4 s` / `1 s` |

## 附录 B：相关源码位置

| 内容 | 位置 |
| ---- | ---- |
| 帧定义、组帧、校验、GPS 序列化、解析器 | `src/protocol/protocol.hpp` / `protocol.cpp` |
| 命令构造与发送日志 | `src/app.cpp`（`send_command` / `send_raw`） |
| 应答与心跳处理 | `src/app.cpp`（`handle_frame_body` / `update_heartbeat`） |
| 收发线程、超时、重同步日志 | `src/net/hyper_client.cpp` |
| Python 原版参考 | `../../huafei_gui.py`（第 48~107、374~482、1519~1567 行） |
| 模拟设备（可作参考实现） | `../scripts/mock_device.py` |
| 协议自检（`--selftest`） | `src/main.cpp`（`run_selftest`） |
