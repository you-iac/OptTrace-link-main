# SDK 接口速查表（业务功能开发·完整版）

适用 SDK v0.8.0 / 协议 OTL/1 v0.7（保持 v0.6 基线兼容）。

按“业务要做什么”查表。本表包含业务主表，以及 C ABI、C++、Python、READ/WRITE 对象、ACTION、
EVENT、遥测页、MGMT、BP 的完整附录。

v0.7 扩展对象增量：[扩展对象API.md](扩展对象API.md)。

完整性范围：`sdk/include/otl/*.hpp` 和 `otl_c_api.h` 的全部公开接口，以及协议 v0.6 基线第 6.5 节的
标准对象、第 5.4 节动作、第 8.2 节事件、第 8.1 节遥测页；v0.7 新增对象见协议附录 E 和 [扩展对象API.md](扩展对象API.md)。设备自定义地址 `0xF:...`、设备参数
`0x2:0x20..0xFF` 和设备自定义对象按设备文档处理，不在标准表内枚举。更细的协议说明见
[指令表.md](指令表.md)。

## 一、业务功能主表

| 业务功能 | C ABI | C++ | Python | 关键地址/事件 | 备注 |
| --- | --- | --- | --- | --- | --- |
| 建立测试连接 | `otl_client_new_loopback(node)` | `make_loopback_pair()` + `MockDevice` + `Client` | `Client.loopback()` | — | 进程内，无硬件 |
| TCP 连接设备 | `otl_client_new_tcp(host,port,node)` | `TcpLink::connect()` + `Client` | `Client.tcp(host,port)` | TCP 9100 | 生产默认 |
| 串口连接设备 | `otl_client_new_serial(port,baud,8,0,1,0,node)` | `SerialLink::open()` + `Client` | `Client.serial(port,baud=...)` | 串口 | COM/tty/虚拟串口 |
| 虚拟串口测试 | `otl_client_new_virtual_serial(node)` | `make_virtual_serial_pair()` + `MockDevice` | `Client.virtual_serial()` | — | 无硬件测试串口 |
| 读设备身份 | `otl_client_identify(c,&id)` | `client.identify()` | `camera.identify()` | MGMT `0x01` | 数字 ID + 完整 `vendor/product/serial` |
| 完整名称/序列号 | `otl_client_identify_v2` 或 `get_vendor_name/product_name/serial_string` | 同名 | 同名 | MGMT `0x01` / `0x0:0x22..0x24` | 固定 16/16/64 字符 |
| 建立控制会话 | `otl_client_hello(c,epoch)` | `client.hello(epoch)` | `camera.hello(epoch)` | MGMT `0x05` | 事件/遥测前调用 |
| 订阅遥测 | `otl_client_subscribe(c,page,period,ttl,&granted)` | `client.subscribe(page,period,ttl)` | `camera.subscribe(page,period,ttl)` | MGMT `0x04` | 页 1 默认 hello 后启用 |
| 读曝光/设备状态 | `otl_client_get_exposure_us`、`get_device_state`、`get_active_task` | `get_exposure_us()`、`get_device_state()`、`get_active_task()` | 同名 | 业务 API | 直接返回值/结构体 |
| 写曝光 | `otl_client_set_exposure_us(c,us,&res)` | `set_exposure_us(us)` | `set_exposure_us(us)` | `0x2:0x01` | 无需手工编码 |
| 光学参数 | `otl_client_get/set_optics_config` | `get/set_optics_config()` | `get/set_optics_config()` | `0x2:0x20` 12 B | 曝光/帧率/增益/合并原子读写 |
| 像素合并 | `otl_client_get/set_binning` | `get/set_binning()` | `get/set_binning()` | `0x2:0x04` 2 B | 不触发其它参数 |
| 触发/输出模式 | `otl_client_get/set_trigger_mode`、`output_mode` | 同名 | 同名 | `0x2:0x07/08` | u8 |
| 高度基准 | `otl_client_get/set_altitude_reference` | 同名 | 同名 | `0x6:0x04` | float |
| 日志等级 | `otl_client_get/set_log_level` | 同名 | 同名 | `0xA:0x01` | u8 |
| 传感器序列号 | `otl_client_get_sensor_serial` | `get_sensor_serial()` | `get_sensor_serial()` | `0x0:0x32` | 字符串 |
| 设备/固件信息 | `get_device_type/uptime_ms/hardware_version/capabilities_hash/conformance_level` | 同名 | 同名 | `0x0:0x02/04/13/19`、`0x1:0x02` | 只读 |
| 存储健康/错误快照 | `get_storage_health`、`get_error_last` | 同名 | 同名 | `0x5:0x03`、`0x4:0x03` | u8 / `ErrorRecord`（20 B） |
| 设备扩展命令 | `otl_client_request_tid(...)` | `client.request(...)` | `camera.request_tid(...)` | SVC/GRP/OBJ/SUB | 仅未封装/设备对象 |
| 开始采集 | `otl_client_start_acquisition(c,mode,name,&started,&res)` | `start_acquisition(mode,name)` | `start_acquisition(mode,name)` | `0x3:0x01` → `0x0010`；旧接口不带 duration，由固件用默认/当前 profile | 返回 task/session |
| 正常停止采集 | `otl_client_stop_acquisition(c,mode,&res)` | `stop_acquisition(mode)` | `stop_acquisition(mode)` | `0x3:0x02` → `0x0011` | 保留数据 |
| 立即中断采集 | `otl_client_abort_acquisition(c,reason,&res)` | `abort_acquisition(reason)` | `abort_acquisition(reason)` | `0x3:0x03` → `0x0012` | 不删除数据 |
| 删除会话 | `otl_client_delete_session(c,id,confirm,&res)` | `delete_session(id)` | `delete_session(id)` | `0x3:0x04` → `0x0020` | 默认确认令牌 |
| 标定 | `otl_client_calibrate` | `calibrate(type,mode)` | `calibrate(type,mode)` | `0x3:0x05` → `0x0021` | 设备相关 |
| 格式化存储 | `otl_client_format_storage` / `get_format_progress` | `format_storage` / `get_format_progress` | 同名 | `0x5:0x05/06` | 默认确认令牌 |
| 取事件 | `otl_client_poll_event(c,&e,timeout)` | `client.poll_event(timeout)` | `camera.poll_event(timeout)` | EVENT | 1/0/-1 或 `None` |
| 取遥测 | `otl_client_poll_telemetry(c,&t,timeout)` | `client.poll_telemetry(timeout)` | `camera.poll_telemetry(timeout)` | 页 1 `0x4:0x10` | 需 hello |
| 查任务状态 | `otl_client_get_active_task(c,&task)` | `get_active_task()` | `get_active_task()` | `0x3:0x10` | 防止只靠事件判断 |
| 存储容量/估算 | `get_total_bytes`、`get_free_bytes`、`estimate_space` | 同名 | 同名 | `0x5:0x01/02/04` | 字节/u64 |
| 查会话与文件 | `list_sessions/describe_session/list_files/read_file` | 同名 | `list_sessions()/list_files()/read_file()` | `0x8:0x01..0x04` | 大文件优先 BP |
| 能力/上限 | `get_capability_bitmap` / `get_limits` | 同名 | 同名 | `0x1:0x01/03` | u64 / 16 B |
| 授权 | `otl_client_get_license_status` / `is_authorized` | `get_license_status` / `is_authorized` | 同名 | `0x0:0x30/31` | state/details/info |
| BP 只读取数 | `otl_bp_read(host,port,sess,file,off,len,...)` | `BpClient::read(...)` | `bp_read(host,port,sess,file,off,len)` | TCP 9101 | 每次独立连接 |
| 预览来源 | `get/set_preview_source` | 同名 | 同名 | `0x7:0x02` | 0..3 |
| 预览启动/停止 | `otl_client_preview_start/stop` | 同名 | 同名 | `0x7:0x05/06` | 返回 stream_id |
| 取 RTSP URL | `otl_client_get_preview_uri` | `get_preview_uri()` | `get_preview_uri()` | `0x7:0x07` | 媒体仍走以太网 |
| 设备时间 | `get_time_now` / `set_time` | 同名 | 同名 | `0x6:0x01` / MGMT `0x02` | 时间设置走 MGMT |
| 配置串口/链路 | `get/set_cp_link_select`、`get/set_serial_port`、`get/set_serial_baud`、`get/set_serial_format` | 同名 | 同名 | `0x0:0x1A..0x1D` | 复位后生效 |
| 重连 | `otl_client_reconnect(c)` | `client.reconnect()` | `camera.reconnect()` | — | 会重新 hello |
| 释放句柄 | `otl_client_free(c)` | 析构 | `with`/`close()` | — | 释放后不可再用 |
| 版本/平台 | `otl_version/otl_arch/otl_pointer_bits` | 头文件/库 | `otl_sdk.__version__`/`architecture()`/`pointer_bits()` | — | 32/64 位匹配 |
| CRC/帧/TP | `otl_crc16/crc32c/frame_encode/decode/tp_segment` | `encode_frame/decode_frame/segment_message` | `crc16/crc32c/encode_frame/decode_frame/tp_segment` | — | 低层测试/网关 |
| TCP Mock 设备 | `otl_device_new_tcp` | `MockDevice` | `MockDevice(port=0)` | 测试端口 | 测试用 |
| UDP 发现 | `otl_discover(host,port,timeout,out,cap,&count)` | `discover(host,port,timeout)` | `discover(host,port,timeout)` | UDP 9100 | 返回设备身份/IP/端口 |
| RTSP | 无客户端 | 测试服务端 | 测试服务端 | TCP 8554 | 仅控制握手，无媒体 |

> 标准业务优先使用 typed API；`read/write/action` 只用于设备自定义对象。
> v0.7 扩展对象（自动曝光/对焦、云台、复制、电源、通用设备控制）见附录 I。

---

## 二、业务最小流程

```text
连接（loopback/TCP/串口）
  → identify
  → hello
  → get/set_exposure_us 等业务参数
  → start_acquisition
  → poll_event 等待 0x0010
  → subscribe + poll_telemetry 看状态
  → stop_acquisition
  → get_active_task / 业务查询
  → close
```

注意：

1. `RESULT=1` 只表示**已受理**，不是完成。
2. 完成/失败看 `0x0010/0x0011/0x0012` 等事件，或读 `0x3:0x10`、`0x8:0x02` 等状态对象。
3. 事件/遥测需要先 `hello`。
4. 串口低波特率下增大超时；Python 用 `request_tid(..., timeout_ms=...)`，C++ 用方法参数。

---

## 三、常用对象速查

| 地址 | 名称 | 类型 | 访问 | 业务用途 |
| --- | --- | --- | --- | --- |
| `0x0:0x03` | device_state | u8 | R | 设备状态 |
| `0x0:0x1A` | cp_link_select | u8 | RW | CP 走以太网/串口 |
| `0x0:0x1B` | serial_port | string | RW | COM/tty/虚拟串口路径 |
| `0x0:0x1C` | serial_baud | u32 | RW | 波特率 |
| `0x0:0x1D` | serial_format | u8 | RW | 8N1/校验/停止位/流控 |
| `0x0:0x1E` | serial_status | u8 | R | 串口状态 |
| `0x0:0x1F` | cp_link_active | u8 | R | 当前实际 CP 承载 |
| `0x1:0x04` | dictionary | bytes | R | 对象字典 |
| `0x2:0x01` | exposure_us | u32 | RW | 曝光 |
| `0x2:0x03` | gain_db | f32 | RW | 增益 |
| `0x2:0x06` | band_mask | bytes | RW | 波段选择 |
| `0x3:0x10` | active_task | struct | R | 当前任务 |
| `0x4:0x03` | error_last | struct | R | 最近错误 |
| `0x5:0x03` | storage_state | struct | R | 存储状态 |
| `0x5:0x06` | format_progress | struct | R | 格式化进度 |
| `0x7:0x01` | preview_sources | array | R | 预览源列表 |
| `0x7:0x03` | preview_state | struct | R | 预览状态 |
| `0x7:0x04` | preview_profiles | array | R | 预览档位 |
| `0x7:0x07` | preview_uri | string | R | RTSP URL |
| `0x8:0x01` | sessions | array | R | 会话列表 |
| `0x8:0x02` | session_describe | struct | R | 会话描述 |
| `0x8:0x03` | file_list | array | R | 文件列表 |
| `0x8:0x04` | file_read | bytes | R | 范围读文件 |

---

## 四、结果码与错误

| `RESULT` | 含义 | 业务处理 |
| --- | --- | --- |
| `0` | OK | 成功 |
| `1` | ACCEPTED | 已受理，等完成事件/查状态 |
| `2` | INVALID | 检查参数/长度 |
| `3` | STATE | 当前状态不允许 |
| `4` | UNSUPPORTED | 设备不支持 |
| `5` | BUSY | 重试/等待 |
| `6` | DENIED | 确认令牌/权限 |
| `7` | FAILED | 查错误事件/日志 |

- C：负返回值 + `otl_last_error()`；
- C++：`std::runtime_error`；
- Python：`OtlError`。

---

## 五、事件速查

| 事件码 | 业务含义 |
| --- | --- |
| `0x0010` | 采集完成 |
| `0x0011` | 正常停止完成 |
| `0x0012` | 中断完成 |
| `0x0013` | 采集结束（所有结束方式，含 `finish_reason`） |
| `0x0020` | 会话删除完成 |
| `0x0021` | 标定完成 |
| `0x0022` | 格式化完成 |
| `0x0024` | 格式化开始 |
| `0x0030` | 预览已启动 |
| `0x0031` | 预览已停止 |
| `0x0401` | 采集失败 |
| `0x0101` | 存储空间低 |
| `0x0503` | TP 超时 |

`0x0013` 的 `finish_reason`：

| 值 | 名称 | 含义 |
| --- | --- | --- |
| 0 | `host-stop` | 主机 stop |
| 1 | `duration` | 时长到 |
| 2 | `camera-stop` | 相机停止 |
| 3 | `storage-low` | 存储剩余 ≤128 MiB |
| 4 | `error` | 运行错误 |
| 5 | `abort` | 主机 abort |

SDK 枚举：C++ `otl::enums::FinishReason` / `finish_reason_name`；C `otl_finish_reason_t`；Python `FinishReason` / `finish_reason_name`。未定义值按原始数字显示，不映射名称。


完整 data 布局见 [指令表.md](指令表.md) 第 6 节。

---

## 六、按语言选择

| 场景 | 做法 |
| --- | --- |
| 设备端/网关/C 程序 | C ABI + `otl_sdk` 共享库 |
| 桌面 C++ 业务应用 | `otl_sdk_static` + `otl::Client` |
| 测试/脚本/快速验证 | Python `otl_sdk` |
| 无硬件联调 | `Client.loopback()` / `Client.virtual_serial()` |
| 真实设备 | `Client.tcp()` / `Client.serial()` |
| 大文件读取 | BP（只读）或 `file_read` |
| 视频预览 | `ACTION 0x7:0x05` + RTSP URL；SDK 不做媒体播放 |

---

## 七、示例

- [C](../examples/c/otl_demo.c)
- [C++](../examples/cpp/otl_demo.cpp)
- [Python](../examples/python/otl_demo.py)
- [用户指南](用户指南.md)
- [完整指令表](指令表.md)

---

# 附录：完整接口/对象表

## 附录 A：C ABI 接口分组表

> 本表按功能分组，函数名在部分行中省略 `otl_client_` 前缀；完整 167 个函数声明与签名以
> `include/otl/otl_c_api.h` 为准。

### A.1 版本、错误、编解码

| 函数 | 返回 | 说明 |
| --- | --- | --- |
| `otl_version()` | `const char*` | SDK 版本 |
| `otl_arch()` | `const char*` | `x86/amd64/arm64/armhf/unknown` |
| `otl_pointer_bits()` | `uint32_t` | 32/64 |
| `otl_last_error()` | `const char*` | 线程局部错误 |
| `otl_crc16(data,len)` | `uint16_t` | CRC-16/CCITT-FALSE |
| `otl_crc32c(data,len)` | `uint32_t` | CRC-32C |
| `otl_frame_encode(id,tp,tp_len,out,cap)` | `int` | CP 帧编码 |
| `otl_frame_decode(data,len,out)` | `int` | CP 帧解码 |
| `otl_tp_segment_count(message_len)` | `int` | TP 段数 |
| `otl_tp_segment(message,message_len,index,out,cap)` | `int` | 取一个 TP 段 |


发现结果结构体 `otl_discovery_t`：`node_id(1), reserved(1), vendor_id(2), product_id(2), serial_number(4), fw_version(4), protocol_version(2), dictionary_revision(2), address[46], port(2), reserved2(2)`。

### A.2 Client 生命周期/连接

| 函数 | 返回 | 说明 |
| --- | --- | --- |
| `otl_client_new_loopback(node)` | `otl_client_t*` | loopback + 内部 MockDevice |
| `otl_discover(host,port,timeout,out,cap,&count)` | `int` | UDP 发现，0/-1 |
| `otl_client_new_tcp(host,port,node)` | `otl_client_t*` | TCP CP |
| `otl_client_new_serial(port,baud,data,parity,stop,flow,node)` | `otl_client_t*` | 串口 CP |
| `otl_client_new_virtual_serial(node)` | `otl_client_t*` | 虚拟串口 + 内部 MockDevice |
| `otl_client_free(client)` | `void` | 释放 |
| `otl_client_reconnect(client)` | `int` | 重连/重开并重新 hello |

### A.3 Client 命令

| 函数 | 返回 | 说明 |
| --- | --- | --- |
| `otl_client_identify(client,&id)` | `int` | 0/-1 |
| `otl_client_identify_v2(client,&id2)` | `int` | 0/-1；含 16/16/64 字符串 |
| `otl_client_get_license_status(client,&lic)` | `int` | 0/-1 |
| `otl_client_is_authorized(client,&out)` | `int` | 0/-1；1=已授权 |
| `otl_client_read(client,grp,obj,sub,out,cap,&result)` | `int` | 数据长度/-1 |
| `otl_client_read_args(client,grp,obj,sub,args,len,out,cap,&result)` | `int` | 带参数 READ（如 0x1:0x05），数据长度/-1 |
| `otl_client_write(client,grp,obj,sub,data,len,&result)` | `int` | 0/-1 |
| `otl_client_action(client,grp,obj,sub,args,len,out,cap,&result)` | `int` | 数据长度/-1 |
| `otl_client_request_tid(client,svc,grp,obj,sub,tid,args,args_len,timeout,out,cap,&result)` | `int` | 通用请求，数据长度/-1 |
| `otl_client_hello(client,epoch)` | `int` | 0/-1 |
| `otl_client_subscribe(client,page,period,ttl,&granted)` | `int` | 0/-1 |
| `otl_client_poll_event(client,&event,timeout)` | `int` | 1/0/-1 |
| `otl_client_poll_telemetry(client,&telemetry,timeout)` | `int` | 1/0/-1 |

### A.4 Mock/BP

| 函数 | 说明 |
| --- | --- |
| `otl_device_new_tcp(port,node,&actual)` | TCP 测试设备 |
| `otl_device_free(device)` | 释放测试设备 |
| `otl_device_drop_client(device)` | 断开当前客户端 |
| `otl_device_set_silent_once(device,silent)` | 测试超时 |
| `otl_device_set_identity_strings(device,v,p,s)` | 测试 16/16/64 字符串身份 |
| `otl_device_bp_port(device)` | BP 测试端口 |
| `otl_device_udp_port(device)` | UDP 发现测试端口 |
| `otl_device_rtsp_port(device)` | RTSP 测试端口 |
| `otl_bp_read(host,port,session,file,offset,length,out,cap,&len)` | 只读 BP |

---

### A.5 业务增量（typed）

| 功能 | C ABI |
| --- | --- |
| 曝光 | `otl_client_get/set_exposure_us` |
| 采集 | `otl_client_start/stop/abort_acquisition`、`otl_client_trigger` |
| 任务 | `otl_client_get_active_task` |
| 存储 | `otl_client_get_total_bytes`、`get_free_bytes`、`estimate_space`、`format_storage`、`get_format_progress` |
| 时间 | `otl_client_get_time_now`、`set_time` / `time_set` |
| 预览 | `otl_client_get/set_preview_source`、`get_preview_uri`、`preview_start/stop`、`list_preview_sources`、`get_preview_state`、`list_preview_profiles` |
| 会话/文件 | `otl_client_delete_session`、`otl_client_calibrate`、`list_sessions`、`describe_session`、`list_files`、`read_file` |
| 能力 | `otl_client_get_capability_bitmap`、`get_limits` |
| 对象字典 | `otl_client_get_dictionary`、`otl_client_get_descriptor` |
| 链路 | `otl_client_get/set_cp_link_select`、`get/set_serial_port/baud/format`、`reset` |

## 附录 B：完整 C++ 公共接口表

### B.1 客户端

| 接口 | 说明 |
| --- | --- |
| `Client(link,node)` | 用 `std::shared_ptr<ILink>` 创建 |
| `Client::request(svc,grp,obj,sub,args,pri,timeout,tid)` | 通用请求 |
| `Client::identify()` | 身份 |
| `Client::read(grp,obj,sub,timeout)` | READ |
| `Client::read(grp,obj,sub,args,timeout)` | 带参数 READ（如 0x1:0x05） |
| `Client::get_dictionary()` / `get_descriptor(addr,sub)` | 对象字典/单条描述符 |
| `Client::list_sessions/describe_session/list_files/read_file` | 会话/文件 |
| `Client::get_preview_sources/get_preview_state/get_preview_profiles` | 预览源/状态/档位 |
| `Client::write(grp,obj,sub,data,timeout)` | WRITE |
| `Client::action(grp,obj,sub,args,timeout)` | ACTION |
| `Client::hello(epoch)` | MGMT hello |
| `Client::subscribe(page,period,ttl)` | 订阅 |
| `Client::poll_event(timeout)` | `std::optional<Event>` |
| `Client::poll_telemetry(timeout)` | `std::optional<Telemetry>` |
| `Client::reconnect()` | 重连 |
| `Client::node()` / `helloed()` | 节点/是否 hello |
| `discover(host,port,timeout)` | UDP 发现，返回 `DiscoveryResult` 列表 |

### B.2 链路

| 接口 | 说明 |
| --- | --- |
| `make_loopback_pair()` | 进程内 CP 对 |
| `make_virtual_serial_pair()` | 虚拟串口字节流对 |
| `UdpLink::bind/connect` | UDP（发现/测试） |
| `TcpLink::connect` | TCP CP |
| `TcpLink::send_bytes/receive_bytes` | 原始字节（RTSP 等） |
| `TcpListener::bind/accept/local_port` | TCP 监听 |
| `UdpLink::local_port` / `peer_address()` / `peer_port()` | 本地/对端地址 |
| `SerialConfig` | 波特率/数据位/校验/停止位/流控 |
| `SerialLink::open` / `baud()` | COM/tty/虚拟串口 |
| `ILink::send/receive/reconnect/close` | 传输抽象 |

### B.3 Endpoint/协议

| 接口 | 说明 |
| --- | --- |
| `Endpoint(link,node)` | CP 端点 |
| `send_message/receive_message` | 应用消息 + TP |
| `set_tp_settings/tp_settings` | BS/STmin/超时/重试 |
| `reconnect/close_link` | 链路控制 |
| `encode_frame/decode_frame` | CP 帧 |
| `parse_tp/segment_message/make_flow_control` | TP |
| `encode_bp_frame/decode_bp_frame` | BP 帧 |
| `crc16_ccitt_false/crc32c` | CRC |
| `make_id/id_pri/id_dir/id_svc/id_grp/id_obj/id_node` | ID 工具 |

### B.4 测试/服务端

| 接口 | 说明 |
| --- | --- |
| `MockDevice(link,node,active_link)` | 模拟设备 |
| `MockDevice::start/stop/set_silent_once` | 线程/超时控制 |
| `TcpMockServer::bind/local_port` | TCP 测试服务端 |
| `TcpMockServer::bp_port/udp_port/rtsp_port` | 测试端口 |
| `TcpMockServer::drop_client/set_silent_once` | 测试钩子 |
| `BpClient(host,port,node)` / `read` | BP 读取 |
| `BpServer::bind/set_file/local_port` | BP 测试服务端 |
| `UdpDiscoveryServer::bind/set_identity/local_port` | UDP 发现测试服务端 |
| `RtspServer::bind/local_port` | RTSP 测试服务端 |

---

## 附录 C：完整 Python 接口表

### C.1 导出符号

`Telemetry`, `Descriptor`, `Dictionary`, `SessionEntry`, `FileEntry`, `PreviewSource`, `PreviewState`, `PreviewProfile`, `architecture`, `bp_read`, `discover`, `pointer_bits`, `crc16`, `crc32c`,
`decode_frame`, `encode_frame`, `tp_segment`, `tp_segment_count`.

### C.2 Client

| 接口 | 说明 |
| --- | --- |
| `Client.loopback(node_id=1)` | 进程内 |
| `Client.tcp(host,port,node_id=1)` | TCP |
| `Client.serial(port,baud=115200,data_bits=8,parity=0,stop_bits=1,flow=0,node_id=1)` | 串口 |
| `Client.virtual_serial(node_id=1)` | 虚拟串口 |
| `Client.identify()` | 身份 |
| `Client.read(grp,obj,sub=0,args=b"")` | READ（可带参数） |
| `Client.get_dictionary()/get_descriptor(addr,sub)` | 对象字典/描述符 |
| `Client.list_sessions()/describe_session(sid)` | 会话列表/描述 |
| `Client.list_files(sid)/read_file(sid,fid,offset,length)` | 文件列表/范围读取 |
| `Client.get_preview_sources()/get_preview_state()/get_preview_profiles()` | 预览源/状态/档位 |
| `Client.write(grp,obj,sub,data)` | WRITE |
| `Client.action(grp,obj,sub,args=b"")` | ACTION |
| `Client.request_tid(svc,grp,obj,sub,tid,args=b"",timeout_ms=1500)` | 通用请求 |
| `Client.hello(client_epoch=...)` | hello |
| `Client.subscribe(page,period_ms,ttl_s=0)` | 订阅 |
| `Client.poll_event(timeout_ms=1000)` | 事件/None |
| `Client.poll_telemetry(timeout_ms=1000)` | 遥测/None |
| `Client.reconnect()` | 重连 |
| `Client.close()` / `with` | 释放 |


| 接口 | 说明 |
| --- | --- |
| `start/stop/abort` | 项目控制，返回 bool |
| `auto_calibration/format_ssd` | 标定/格式化 |
| `set_flight_height(height)` | 飞行高度 |
| `set_video_type(type)` / `get_video_type()` | 视频类型 |
| `get_need_space(runtime_s)` | 空间估算 MB |
| `send_gps(...)` | 40 字节 GPS/姿态 |
| `reconnect()/close()/set_timeout(ms)` | 重连/释放/超时 |

### C.4 其他

| 接口 | 说明 |
| --- | --- |
| `MockDevice(node_id=1,port=0)` | TCP 测试设备 |
| `MockDevice.port/bp_port/udp_port/rtsp_port` | 测试端口 |
| `MockDevice.drop_client()` | 测试断开 |
| `MockDevice.silent_once()` | 测试超时 |
| `MockDevice.close()` / `with` | 释放 |
| `discover(host="255.255.255.255",port=9100,timeout_ms=1000)` | UDP 发现 |
| `bp_read(host,port,session_id,file_id,offset=0,length=0)` | BP |
| `architecture()` / `pointer_bits()` | 目标平台/位宽 |
| `crc16/crc32c` | CRC |
| `encode_frame/decode_frame` | CP 帧 |
| `tp_segment/tp_segment_count` | TP |

---

## 附录 D：完整 READ/WRITE 对象表

“SDK”列：`R` = `read`，`W` = `write`，`A` = `action`，`q` = 需要参数，用
`request`/`request_tid`。`Mock` 指当前测试设备；`—` 表示需真实设备或自行扩展 Mock。

### D.1 系统与身份（GRP=0x0）

| 地址 | 名称 | 类型 | 访问 | 等级 | SDK | Mock |
| --- | --- | --- | --- | --- | --- | --- |
| `0x0:0x01` | node_id | u8 | RWP | A | R/W | — |
| `0x0:0x02` | device_type | u16 | R | A | R | — |
| `0x0:0x03` | device_state | u8 | R | A | R | 是 |
| `0x0:0x04` | uptime_ms | u32 | R | A | R | — |
| `0x0:0x10` | vendor_id | u16 | R | A | R | — |
| `0x0:0x11` | product_id | u16 | R | A | R | — |
| `0x0:0x12` | serial_number | u32 | R | A | R | — |
| `0x0:0x13` | hw_version | u16 | R | A | R | — |
| `0x0:0x14` | fw_version | u32 | R | A | R | — |
| `0x0:0x15` | protocol_version | u16 | R | A | R | — |
| `0x0:0x16` | dictionary_revision | u16 | R | A | R | — |
| `0x0:0x17` | config_crc | u32 | R | B | R | — |
| `0x0:0x18` | reset_cause | u8 | R | B | R | — |
| `0x0:0x19` | capabilities_hash | u32 | R | A | R | — |
| `0x0:0x1A` | cp_link_select | u8 | RWP | B | R/W | 是 |
| `0x0:0x1B` | serial_port | string | RWP | C | R/W | 是 |
| `0x0:0x1C` | serial_baud | u32 | RWP | C | R/W | 是 |
| `0x0:0x1D` | serial_format | u8 | RWP | C | R/W | 是 |
| `0x0:0x1E` | serial_status | u8 | R | B | R | 是 |
| `0x0:0x1F` | cp_link_active | u8 | R | B | R | 是 |

### D.2 能力与字典（GRP=0x1）

| 地址 | 名称 | 类型 | 访问 | 等级 | SDK | Mock |
| --- | --- | --- | --- | --- | --- | --- |
| `0x1:0x01` | capability_bitmap | u64 | R | A | R | — |
| `0x1:0x02` | conformance_level | u8 | R | A | R | — |
| `0x1:0x03` | limits | struct | R | A | R | — |
| `0x1:0x04` | dictionary | bytes | R | A | R | 是 |
| `0x1:0x05` | descriptor | struct | R | A | q | — |
| `0x1:0x06` | supported_units | bytes | R | B | R | — |

### D.3 参数（GRP=0x2，示例地址）

| 地址 | 名称 | 类型 | 访问 | 等级 | SDK | Mock |
| --- | --- | --- | --- | --- | --- | --- |
| `0x2:0x01` | exposure_us | u32 | RW | B | R/W | 是 |
| `0x2:0x02` | line_period_us | u32 | RW | B | R/W | — |
| `0x2:0x03` | gain_db | f32 | RW | B | R/W | — |
| `0x2:0x04` | binning | struct | RW | B | R/W | — |
| `0x2:0x05` | roi | struct | RW | B | R/W | — |
| `0x2:0x06` | band_mask | bytes | RW | B | R/W | 是 |
| `0x2:0x07` | trigger_mode | enum | RW | B | R/W | — |
| `0x2:0x08` | output_mode | enum | RW | B | R/W | — |
| `0x2:0x09` | data_format | enum | RW | C | R/W | — |
| `0x2:0x0A` | focus_position | i32 | RW | C | R/W | — |
| `0x2:0x20..0x7F` | 设备参数 | — | — | — | 设备定义 | — |
| `0x2:0x80..0xFF` | 设备参数 | — | — | — | 设备定义 | — |

### D.4 任务（GRP=0x3）

| 地址 | 名称 | 类型 | 访问 | 等级 | SDK | Mock |
| --- | --- | --- | --- | --- | --- | --- |
| `0x3:0x01` | acquire_start | action | W | A | A | 是 |
| `0x3:0x02` | acquire_stop | action | W | A | A | 是 |
| `0x3:0x03` | acquire_abort | action | W | B | A | 是（无事件） |
| `0x3:0x04` | session_delete | action | W | B | A | — |
| `0x3:0x05` | calibrate | action | W | B | A | — |
| `0x3:0x06` | trigger | action | W | B | A | 是 |
| `0x3:0x10` | active_task | struct | R | A | R | 是 |
| `0x3:0x11` | task_config | bytes | RW | C | R/W | — |

### D.5 状态/遥测/错误（GRP=0x4）

| 地址 | 名称 | 类型 | 访问 | 等级 | SDK | Mock |
| --- | --- | --- | --- | --- | --- | --- |
| `0x4:0x01` | telemetry_config | array | R | B | R | — |
| `0x4:0x02` | event_config | struct | RW | B | R/W | — |
| `0x4:0x03` | error_last | struct | R | A | R | 是（零值） |
| `0x4:0x04` | error_history | array | R | B | R | — |
| `0x4:0x05` | statistics | struct | R | B | R | — |
| `0x4:0x10` | telemetry.basic | struct | R | A | poll | 是 |
| `0x4:0x11` | telemetry.storage | struct | R | B | poll | — |
| `0x4:0x12` | telemetry.acquisition | struct | R | B | poll | — |
| `0x4:0x13` | telemetry.link | struct | R | B | poll | — |
| `0x4:0x14` | telemetry.preview | struct | R | B | poll | — |
| `0x4:0x15` | telemetry.time | struct | R | B | poll | — |

### D.6 存储（GRP=0x5）

| 地址 | 名称 | 类型 | 访问 | 等级 | SDK | Mock |
| --- | --- | --- | --- | --- | --- | --- |
| `0x5:0x01` | total_bytes | u64 | R | B | R | — |
| `0x5:0x02` | free_bytes | u64 | R | B | R | — |
| `0x5:0x03` | storage_state | enum | R | B | R | — |
| `0x5:0x04` | estimate | u64 | R | B | q | — |
| `0x5:0x05` | format | action | W | B | A | — |
| `0x5:0x06` | format_progress | struct | R | B | R | — |
| `0x5:0x07` | media_info | struct | R | C | R | — |

### D.7 时间/元数据（GRP=0x6）

| 地址 | 名称 | 类型 | 访问 | 等级 | SDK | Mock |
| --- | --- | --- | --- | --- | --- | --- |
| `0x6:0x01` | time_now | struct | R | B | R | — |
| `0x6:0x03` | metadata_inject | struct | W | B | W | — |
| `0x6:0x04` | altitude_ref_m | f32 | RW | B | R/W | — |
| `0x6:0x05` | metadata_state | struct | R | B | R | — |
| `0x6:0x06` | time_config | struct | RW | C | R/W | — |

### D.8 预览（GRP=0x7）

| 地址 | 名称 | 类型 | 访问 | 等级 | SDK | Mock |
| --- | --- | --- | --- | --- | --- | --- |
| `0x7:0x01` | preview_sources | array | R | B | R | — |
| `0x7:0x02` | preview_source | u8 | RW | B | R/W | — |
| `0x7:0x03` | preview_state | struct | R | B | R | — |
| `0x7:0x04` | preview_profiles | array | R | B | R | — |
| `0x7:0x05` | preview_start | action | W | B | A | 是 |
| `0x7:0x06` | preview_stop | action | W | B | A | 是 |
| `0x7:0x07` | preview_uri | string | R | B | R | — |

### D.9 数据/文件（GRP=0x8）

| 地址 | 名称 | 类型 | 访问 | 等级 | SDK | Mock |
| --- | --- | --- | --- | --- | --- | --- |
| `0x8:0x01` | sessions | array | R | C | R | — |
| `0x8:0x02` | session_describe | struct | R | C | q | — |
| `0x8:0x03` | file_list | array | R | C | q | — |
| `0x8:0x04` | file_read | bytes | R | C | q | — |
| `0x8:0x05` | manifest | string | R | C | q | — |

### D.10 诊断/云台

| 地址 | 名称 | 类型 | 访问 | 等级 | SDK | Mock |
| --- | --- | --- | --- | --- | --- | --- |
| `0xA:0x01` | log_level | enum | RW | C | R/W | — |
| `0xA:0x02` | self_test | action | W | C | A | — |
| `0x9:0x01..` | 云台 | — | — | D | 未定义 | — |

---

## 附录 E：完整 ACTION 表

| 地址 | 动作 | 参数 | 应答 | 完成事件 | SDK | Mock |
| --- | --- | --- | --- | --- | --- | --- |
| `0x3:0x01` | acquire.start | `mode(1), name_len(1), name` | `task_id(4), session_id(4), params_hash(4)` | `0x0010/0x0401` | `action` | 是 |
| `0x3:0x02` | acquire.stop | `mode(1)` | `task_id(4)` | `0x0011` | `action` | 是 |
| `0x3:0x03` | acquire.abort | `reason(1)` | `task_id(4)` | `0x0012` | `action` | 是（无事件） |
| `0x3:0x04` | session.delete | `session_id(4), confirm(4)` | `job_id(4)` | `0x0020` | `action` | — |
| `0x3:0x05` | calibrate | `type(1), mode(1)` | `job_id(4)` | `0x0021` | `action` | — |
| `0x3:0x06` | trigger | `count(1)` | 无 | 同步 | `action` | 是 |
| `0x5:0x05` | storage.format | `target(1), quick(1), confirm(4)` | `job_id(4)` | `0x0024/0x0023/0x0022` | `action` | — |
| `0x7:0x05` | preview.start | `source(1), profile(1), transport(1)` | `stream_id(4)` | `0x0030` | `action` | 是 |
| `0x7:0x06` | preview.stop | `stream_id(4)` | 无 | `0x0031` | `action` | 是 |
| `0xA:0x02` | self_test | 无 | 无 | `0x0090` | `action` | — |

---

## 附录 F：完整 EVENT 表

| code | class | 名称 | data 布局 | Mock |
| --- | --- | --- | --- | --- |
| `0x0010` | 0 | task.started | 公共完成头 + 采集统计 | 是 |
| `0x0011` | 0 | task.stopped | 公共完成头 + 采集统计 | — |
| `0x0012` | 0 | task.aborted | 公共完成头 + 采集统计 | — |
| `0x0013` | 0 | task.finished | 公共完成头 + 采集统计 + finish_reason | — |
| `0x0020` | 0 | session.deleted | 公共完成头 | — |
| `0x0021` | 0 | calibration.done | 公共完成头 | — |
| `0x0022` | 0 | format.done | 公共完成头 | — |
| `0x0023` | 0 | format.progress | `percent(1), eta_s(4)` | — |
| `0x0024` | 0 | format.started | 无 | — |
| `0x0A01` | 3 | license.unlicensed | `state(1)`, `detail(2)` |
| `0x0030` | 0 | preview.started | 公共完成头 | — |
| `0x0031` | 0 | preview.stopped | 公共完成头 | — |
| `0x0090` | 0 | self_test.done | 公共完成头 + `failed_item(2)` | — |
| `0x0101` | 1 | storage.low | `sub(1), flags(1), detail(4)` | — |
| `0x0102` | 1 | metadata.stale | 同上 | — |
| `0x0103` | 1 | preview.stall | 同上 | — |
| `0x0104` | 1 | temperature.high | 同上 | — |
| `0x0201` | 2 | param.range | 同上 | — |
| `0x0202` | 2 | param.readonly | 同上 | — |
| `0x0203` | 2 | param.unsupported | 同上 | — |
| `0x0301` | 2 | storage.full | 同上 | — |
| `0x0302` | 2 | storage.io | 同上 | — |
| `0x0303` | 2 | storage.not_ready | 同上 | — |
| `0x0401` | 2 | acquisition.failed | 公共完成头 + 采集统计 | — |
| `0x0402` | 2 | acquisition.dropped | `sub(1), flags(1), detail(4)` | — |
| `0x0403` | 2 | acquisition.state | 同上 | — |
| `0x0501` | 2 | link.crc | 同上 | — |
| `0x0502` | 2 | link.frame | 同上 | — |
| `0x0503` | 2 | link.tp_timeout | 同上 | — |
| `0x0504` | 2 | protocol.service_unsupported | 同上 | — |
| `0x0505` | 2 | protocol.object_unsupported | 同上 | — |
| `0x0506` | 2 | protocol.version_conflict | 同上 | — |
| `0x0601` | 2 | preview.source | 同上 | — |
| `0x0602` | 2 | preview.start_failed | 同上 | — |
| `0x0603` | 2 | preview.interrupted | 同上 | — |
| `0x0701` | 2 | time.sync_failed | 同上 | — |
| `0x0801` | 2 | hardware.sensor | 同上 | — |
| `0x0802` | 2 | hardware.over_temperature | 同上 | — |
| `0x0901` | 2 | internal.error | 同上 | — |
| `0xFF00..0xFFFF` | 设备 | vendor | 设备定义 | — |

公共完成头：

```text
job_kind(1) | job_id(4) | task_id(4) | session_id(4) | result(1) | detail(4)
```

采集统计：`frames(4), dropped(4), bytes(8), duration_ms(4)`。

---

## 附录 G：遥测页完整字段

### 页 1（`0x4:0x10`，必选）

| 偏移 | 长度 | 字段 |
| --- | --- | --- |
| 0 | 2 | seq |
| 2 | 1 | flags |
| 3 | 1 | device_state |
| 4 | 1 | task_state |
| 5 | 4 | task_id |
| 9 | 8 | storage_total_bytes |
| 17 | 8 | storage_free_bytes |
| 25 | 2 | temperature_0_1c |
| 27 | 2 | error_count |
| 29 | 4 | uptime_ms |

C ABI `otl_telemetry_t.data` 从偏移 3 开始，长度 30。

### 页 2..6

| 页 | OBJ | 字段 |
| --- | --- | --- |
| 2 | `0x11` | `seq(2), flags(1), storage_state(1), total(8), free(8), write_kib_s(4), session_count(2), last_error(2)` |
| 3 | `0x12` | `seq(2), flags(1), task_id(4), session_id(4), task_state(1), frames(4), dropped(4), bytes(8), elapsed_ms(4), fps_x10(2), bands(2)` |
| 4 | `0x13` | `seq(2), flags(1), rx_frames(4), tx_frames(4), crc_errors(2), tp_aborts(2), resets(2), link_state(1), last_rx_age_ms(2)` |
| 5 | `0x14` | `seq(2), flags(1), stream_id(4), source(1), state(1), fps_x10(2), last_frame_age_ms(2), dropped(4)` |
| 6 | `0x15` | `seq(2), flags(1), sync_state(1), utc_ns(8), mono_ns(8), uncertainty_ns(4), drift_ppb(4)` |

---

## 附录 H：MGMT、BP、发现、RTSP

### H.1 MGMT 完整表

| OBJ | 指令 | 请求数据 | 应答数据 | SDK |
| --- | --- | --- | --- | --- |
| `0x01` | identify | 无 | 17 字节身份 | `identify` |
| `0x02` | time.set | `utc_ns(8), uncertainty_ns(4)` | `applied_utc_ns(8)` | `request` |
| `0x03` | reset | `mode(1)` | 无 | `request` |
| `0x04` | subscribe | `page(1), period_ms(2), ttl_s(2)` | `granted_period_ms(2)` | `subscribe` |
| `0x05` | hello | `client_epoch(4)` | `node(1), epoch_echo(4)` | `hello` |
| `0x06` | config.save | 无 | 无 | `request` |
| `0x07` | config.reset | 无 | 无 | `request` |
| `0x08` | fault.clear | 无 | 无 | `request` |
| `0x09` | time.probe | `host_t1_ns(8)` | `device_rx_ns(8), device_tx_ns(8), uncertainty_ns(4)` | `request` |

### H.2 BP 完整表

| TYPE | 名称 | 方向 | DATA |
| --- | --- | --- | --- |
| `0x01` | OPEN | 主机→设备 | `direction(1), session_id(4), file_id(2), offset(8), length(8)` |
| `0x02` | OPEN_ACK | 设备→主机 | `status(1), max_chunk(2), total_len(8), crc_mode(1)` |
| `0x03` | DATA | 设备→主机 | 原始数据，SEQ 块号 |
| `0x04` | CLOSE | 设备→主机 | `total_crc32c(4)` |
| `0x05` | CLOSE_ACK | 主机→设备 | `status(1), bytes(8)` |
| `0x06` | ABORT | 双向 | `reason(1)` |
| `0x07` | ERROR | 双向 | `code(2)` |

### H.3 发现/RTSP

| 功能 | SDK 状态 |
| --- | --- |
| UDP `identify` 发现 | C `otl_discover`、C++ `discover`、Python `discover`；默认广播，测试可传 `127.0.0.1`；多网卡按子网广播地址分别调用 |
| RTSP 媒体 | 仅测试服务端控制握手；无媒体客户端/真实 RTP |

---

## 附录 I：v0.7 扩展对象 API

| 功能 | C ABI | C++ / Python |
| --- | --- | --- |
| 设备别名/挂载 | `otl_client_get/set_device_alias`、`otl_client_get_mount_path` | `get/set_device_alias`、`get_mount_path` |
| 行周期/帧率 | `otl_client_get/set_line_period_us`、`otl_client_get/set_frame_rate_x100` | 同名 |
| 时序模式 | `otl_client_get/set_timing_mode` | 同名 |
| 自动曝光 | `otl_client_get/set_auto_exposure`、`otl_client_get_auto_exposure_state`、`otl_client_auto_exposure_once` | 同名 |
| 自动对焦 | `otl_client_autofocus` | `autofocus` |
| 采集配置 | `otl_client_get/set_capture_profile` | 同名 |
| 位置/姿态/飞行/时间 | `otl_client_get_position`、`get_attitude`、`get_flight_status`、`get_time_sync_status` | 同名 |
| RGB 对焦/EV/焦距 | `otl_client_get/set_rgb_focus`、`get/set_rgb_ev_x10`、`get/set_lens_focal_mm` | 同名 |
| 云台 | `otl_client_get_gimbal_state/limits`、`gimbal_control/reset`、`gimbal_sweep_start/stop`、`get_gimbal_sweep_status` | 同名 |
| 工程复制 | `otl_client_copy_session`、`get_copy_progress` | 同名 |
| 存储/电源/CPU | `otl_client_get/set_storage_target`、`get_power_status`、`get_cpu_status`、`shutdown` | 同名 |
| 设备发现 | `otl_client_get_device_count`、`list_device_ids`、`get_device_descriptor`、`list_channel_ids`、`get_channel_descriptor` | 同名 |
| 电气/传感器 | `otl_client_control_bool/numeric`、`read_sensor_bool/numeric` | 同名 |
| 电机/编码器 | `otl_client_move_angle/travel`、`home_motor`、`stop_motor`、`get_motor_status`、`read_encoder` | 同名 |
| 周期控制 | `otl_client_start/stop_periodic`、`get_periodic_status` | 同名 |
| 设备状态 | `otl_client_get_device_status` | 同名 |

`device_uid = NODE(8) | DEVICE_ID(16) | CHANNEL(8)`；C ABI 提供 `otl_device_uid()`。

完整签名、结构体、布局和示例见 [扩展对象API.md](扩展对象API.md)。

