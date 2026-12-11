# OTL SDK 业务 API 命名与输入输出建议

适用：SDK v0.8.0；协议草案 OTL/1 v0.7（SDK 已实现扩展对象，保持 v0.6 基线兼容）。

Excel 版：[SDK_API_NAMING.xlsx](SDK_API_NAMING.xlsx)。

已落地子集：相机时序/AE/对焦、采集配置、位置/姿态/飞行/时间同步、云台、工程复制、电源/CPU、通用设备控制（`GRP=0xB`），见 [扩展对象API.md](扩展对象API.md)。

## 1. 为什么要加 typed wrapper

当前 OTL 业务大多通过：

```c
otl_client_read(client, grp, obj, sub, out, cap, &result);
otl_client_write(client, grp, obj, sub, data, len, &result);
otl_client_action(client, grp, obj, sub, args, len, out, cap, &result);
```

二次开发必须查对象地址、参数布局和 `result` 含义。建议保留这三个通用接口作为兜底，同时为**标准功能**增加固定语义的 typed wrapper：

- 地址、参数编码、结果检查都封装在 SDK 内；
- 业务代码只关心“读曝光/开始采集/格式化”；
- 不改变线上协议，wrapper 内部仍调用 READ/WRITE/ACTION；
- 不影响设备自定义对象，通用接口继续保留。

## 2. 命名与返回约定

| 类别 | 建议命名 | 示例 |
| --- | --- | --- |
| READ | `get_*` / `list_*` | `get_device_state`、`list_sessions` |
| WRITE | `set_*` | `set_exposure_us`、`set_preview_source` |
| ACTION | 动词开头 | `start_acquisition`、`format_storage` |
| 复合查询 | `get_*_info` | `get_storage_info`、`get_time_info` |
| C ABI | `otl_client_*` | `otl_client_get_device_state` |
| C++ | `Client::*` | `Client::get_device_state` |
| Python | `Client.*` | `Client.get_device_state` |

C ABI 统一约定：

- 返回 `int`：`0` 成功，`-1` 传输/参数/协议错误；
- 具体协议 `RESULT` 通过 `uint8_t* result` 返回，或封装进结构体；
- `otl_last_error()` 给出文本原因；
- 数组/字符串使用 `out + capacity + out_len`，调用者拥有缓冲区；
- `start/format` 等动作返回 `RESULT=1 (ACCEPTED)`，完成看事件，不阻塞等待。

C++/Python 的建议：

- getter 直接返回标量或结构体；
- setter/action 返回 `Response`（包含 `result` 和数据）；
- 传输错误抛 `std::runtime_error` / `OtlError`；
- `start`/`format` 返回 `ACCEPTED` 与 `task_id/job_id`，完成通过 `poll_event`。

> 这些 typed wrapper **仍然是同步请求/应答**。要支持 5 个 READ 真正并发，需要另外增加 `submit()` / Future 的 pipeline 接口，不能靠这些同步 getter 实现。

## 3. 建议的 C ABI 结构体

以下为建议新增类型；字段按协议语义填写，实际实现时用 `static_assert` 固定布局。

```c
typedef struct otl_active_task_t {
  uint32_t task_id;
  uint32_t session_id;
  uint32_t params_hash;
  uint64_t started_utc_ns;
  uint8_t state;
  uint8_t reserved[3];
} otl_active_task_t;

typedef struct otl_storage_info_t {
  uint64_t total_bytes;
  uint64_t free_bytes;
  uint8_t state;
  uint8_t reserved[7];
} otl_storage_info_t;

typedef struct otl_time_info_t {
  uint64_t utc_ns;
  uint64_t mono_ns;
  uint8_t sync_state;
  uint8_t reserved[3];
  uint32_t uncertainty_ns;
} otl_time_info_t;

typedef struct otl_limits_t {
  uint32_t max_tp_message;
  uint32_t max_read_len;
  uint16_t max_chunk;
  uint8_t max_transfers;
  uint8_t max_subscriptions;
  uint16_t dedup_window_ms;
  uint8_t tp_seg_max;
  uint8_t reserved;
} otl_limits_t;

typedef struct otl_start_result_t {
  uint32_t task_id;
  uint32_t session_id;
  uint32_t params_hash;
} otl_start_result_t;

typedef struct otl_format_progress_t {
  uint8_t state;
  uint8_t percent;
  uint16_t reserved;
  uint32_t eta_s;
} otl_format_progress_t;

typedef struct otl_preview_state_t {
  uint32_t stream_id;
  uint16_t fps_x10;
  uint16_t last_frame_age_ms;
  uint8_t state;
  uint8_t source;
  uint8_t reserved[2];
} otl_preview_state_t;

typedef struct otl_binning_t {
  uint8_t x;
  uint8_t y;
  uint16_t reserved;
} otl_binning_t;

typedef struct otl_roi_t {
  uint16_t x0;
  uint16_t y0;
  uint16_t width;
  uint16_t height;
} otl_roi_t;

typedef struct otl_focus_result_t {
  uint32_t job_id;
  int32_t position;
  float score;
  uint8_t result;
  uint8_t reserved[3];
} otl_focus_result_t;

typedef struct otl_auto_exposure_t {
  uint8_t enable;
  uint8_t mode;        // 0 off, 1 continuous, 2 once
  uint8_t metering;    // 0 average, 1 center, 2 spot, 3 roi
  uint8_t flags;       // bit0 freeze, bit1 highlight priority, bit2 roi valid
  uint16_t target_luma;// 0..1000 = 0..100.0%
  otl_roi_t roi;        // all zero = full frame
  uint32_t min_exposure_us;
  uint32_t max_exposure_us;
  uint16_t max_gain_x100;
  uint8_t speed;       // 0 slow, 1 normal, 2 fast
  uint8_t reserved[3];
} otl_auto_exposure_t;

typedef struct otl_auto_exposure_state_t {
  uint8_t state;       // 0 idle, 1 converging, 2 locked, 3 failed
  uint8_t flags;
  uint8_t reserved[2];
  uint32_t applied_exposure_us;
  uint16_t applied_gain_x100;
  uint16_t current_luma;
  uint16_t target_luma;
  uint8_t reserved2[2];
} otl_auto_exposure_state_t;
```

其余 `otl_descriptor_t`、`otl_error_info_t`、`otl_statistics_t`、`otl_metadata_state_t`、
`otl_session_entry_t`、`otl_file_entry_t`、`otl_preview_source_t` 按协议 §6.7 的对应布局定义；
本表只建议命名，不强制结构体字段顺序，实际实现需用 `static_assert` 与 C/Python 绑定对齐。

**状态说明**：`P0/P1/P2` 为建议新增的 typed wrapper；`已有` 表示 SDK 当前已有同名/等价入口。
**实现状态（0.8.0）**：`otl_client_list_sessions/describe_session/list_files/read_file`、
`otl_client_list_preview_sources/get_preview_state/list_preview_profiles`、`otl_client_read_args`
已实现；`otl_client_get_dictionary/get_descriptor` 与 `Descriptor/Dictionary` 结构也已实现。
实际签名以 `otl/otl_c_api.h` 为准（`read_file` 不含 `result` 出参，返回 0/-1，
错误用 `otl_last_error()`）。

数组类对象（会话、文件、预览源）建议使用：

```c
int otl_client_list_sessions(otl_client_t* client,
                             otl_session_entry_t* out, uint32_t capacity,
                             uint32_t* count);
```

`otl_session_entry_t/otl_file_entry_t` 按协议字典元素布局定义，避免把数组塞进单个 `read()` 结果。

---

## 4. 设备、能力与状态

| 业务功能 | 协议地址 | 现有通用调用 | 建议 C ABI | 建议 C++ / Python | 输入 | 输出 | 优先级 |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 设备身份 | `MGMT 0x01` | `otl_client_identify` | 保留 `otl_client_identify` | `identify()` / `identify()` | 无 | `otl_identity_t` | 已有 |
| 设备状态 | `0x0:0x03` | `read(0,3,0)` | `otl_client_get_device_state(c,uint8_t* state)` | `get_device_state()` | 无 | `u8 state` | P0 |
| 运行时间 | `0x0:0x04` | `read(0,4,0)` | `otl_client_get_uptime_ms(c,uint32_t* ms)` | `get_uptime_ms()` | 无 | `u32 ms` | P1 |
| 能力位图 | `0x1:0x01` | `read(1,1,0)` | `otl_client_get_capabilities(c,uint64_t* bits)` | `get_capabilities()` | 无 | `u64 bits` | P1 |
| 能力限制 | `0x1:0x03` | `read(1,3,0)` | `otl_client_get_limits(c,otl_limits_t* out)` | `get_limits()` | 无 | `otl_limits_t` | P1 |
| 对象字典 | `0x1:0x04` | `read(1,4,0)` | `otl_client_get_dictionary(c,uint8_t* out,uint32_t cap,uint32_t* len)` | `get_dictionary()` | 无 | `bytes` | P2 |
| 单条描述符 | `0x1:0x05` | `request_tid(2,1,5,0,...)` | `otl_client_get_descriptor(c,uint16_t addr,uint8_t sub,otl_descriptor_t* out)` | `get_descriptor(addr,sub)` | `addr u16, sub u8` | `descriptor 32B` | P2 |
| 最近错误 | `0x4:0x03` | `read(4,3,0)` | `otl_client_get_error_last(c,otl_error_info_t* out)` | `get_error_last()` | 无 | `error_info` | P1 |
| 统计信息 | `0x4:0x05` | `read(4,5,0)` | `otl_client_get_statistics(c,otl_statistics_t* out)` | `get_statistics()` | 无 | `statistics` | P2 |
| 活动任务 | `0x3:0x10` | `read(3,0x10,0)` | `otl_client_get_active_task(c,otl_active_task_t* out)` | `get_active_task()` | 无 | `otl_active_task_t` | P0 |

---

## 5. 参数

| 业务功能 | 协议地址 | 现有通用调用 | 建议 C ABI | 建议 C++ / Python | 输入 | 输出 | 优先级 |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 曝光 | `0x2:0x01` | `read/write(2,1,0)` | `get_exposure_us` / `set_exposure_us` | `get_exposure_us()` / `set_exposure_us(us)` | `u32 us` | getter `u32`；setter `result` | P0 |
| 行周期 | `0x2:0x02` | `read/write(2,2,0)` | `get_line_period_us` / `set_line_period_us` | 同名 | `u32 us` | 同上 | P0 |
| 帧率 | `0x2:0x0F` | `read/write(2,0x0F,0)` | `get_frame_rate_x100` / `set_frame_rate_x100` | 同名 | `u32 0.01fps` | getter u32 | P1 |
| 时序模式 | `0x2:0x13` | `read/write(2,0x13,0)` | `get_timing_mode` / `set_timing_mode` | 同名 | `u8 0行/1帧/2独立` | getter u8 | P1 |
| 自动曝光配置 | `0x2:0x10` | `read/write(2,0x10,0,28B)` | `get_auto_exposure` / `set_auto_exposure` | 同名 | `otl_auto_exposure_t` | getter struct；setter result | P1 |
| 自动曝光状态 | `0x2:0x11` | `read(2,0x11,0)` | `otl_client_get_auto_exposure_state` | `get_auto_exposure_state()` | 无 | `otl_auto_exposure_state_t` | P1 |
| 单次自动曝光 | `ACTION 0x2:0x12` | `action(2,0x12,0,{timeout})` | `otl_client_auto_exposure_once(c,timeout,result)` | `auto_exposure_once(timeout)` | `u16 ms` | `result`（同步或事件） | P1 |
| 增益 | `0x2:0x03` | `read/write(2,3,0)` | `get_gain_db` / `set_gain_db` | 同名 | `f32 dB` | getter `f32` | P0 |
| 合并 | `0x2:0x04` | `read/write(2,4,0)` | `get_binning` / `set_binning` | 同名 | `otl_binning_t` | getter struct | P1 |
| ROI | `0x2:0x05` | `read/write(2,5,0)` | `get_roi` / `set_roi` | 同名 | `otl_roi_t` | getter struct | P1 |
| 波段选择 | `0x2:0x06` | `read/write(2,6,0)` | `get_band_mask` / `set_band_mask` | 同名 | `bytes` | getter bytes | P1 |
| 触发模式 | `0x2:0x07` | `read/write(2,7,0)` | `get_trigger_mode` / `set_trigger_mode` | 同名 | `u8 0/1/2` | getter u8 | P0 |
| 输出模式 | `0x2:0x08` | `read/write(2,8,0)` | `get_output_mode` / `set_output_mode` | 同名 | `u8` | getter u8 | P1 |
| 数据格式 | `0x2:0x09` | `read/write(2,9,0)` | `get_data_format` / `set_data_format` | 同名 | `u8` | getter u8 | P1 |
| 焦点位置 | `0x2:0x0A` | `read/write(2,0x0A,0)` | `get_focus_position` / `set_focus_position` | 同名 | `i32` | getter i32 | P2 |

示例签名：

```c
int otl_client_get_exposure_us(otl_client_t* c, uint32_t* exposure_us);
int otl_client_set_exposure_us(otl_client_t* c, uint32_t exposure_us, uint8_t* result);
```

### 5.1 行周期、帧率与自动曝光

- `0x2:0x02 line_period_us` 是**行周期**；`0x2:0x0F frame_rate_x100` 是**帧率 ×100**（0.01 fps）。
- `0x2:0x13 timing_mode` 决定主参数：
  - `0` 行时序：`line_period_us` 为主，帧率只读/推导；
  - `1` 帧时序：`frame_rate_x100` 为主，行周期只读/推导；
  - `2` 独立：两者都可写，设备必须校验一致性。
- 设备不支持的模式返回 `UNSUPPORTED`；写冲突时返回 `STATE` 或 `INVALID`，不应静默忽略。
- `exposure_us` 是手动曝光。自动曝光使能时，直接写 `exposure_us` 应返回 `STATE`；先关闭 AE 或写 `auto_exposure.enable=0`。
- 自动曝光配置 `auto_exposure_t` 为 28 B，状态 `auto_exposure_state_t` 为 16 B；单次模式可写 `mode=2` 或调用 `auto_exposure_once`。
- AE 的目标亮度、测光 ROI、曝光/增益上下限都来自配置；设备可用 `limits` 进一步限制。

---

## 6. 采集与任务动作

| 业务功能 | 协议地址 | 现有通用调用 | 建议 C ABI | 建议 C++ / Python | 输入 | 输出 | 优先级 |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 开始采集 | `ACTION 0x3:0x01` | `action(3,1,0,args)` | `otl_client_start_acquisition(c,mode,name,out,result)` | `start_acquisition(mode,name)` | `mode u8, name string` | `task_id/session_id/params_hash` | P0 |
| 正常停止 | `0x3:0x02` | `action(3,2,0,{mode})` | `otl_client_stop_acquisition(c,mode,task_id,result)` | `stop_acquisition(mode)` | `mode u8` | `task_id` | P0 |
| 中断采集 | `0x3:0x03` | `action(3,3,0,{reason})` | `otl_client_abort_acquisition(c,reason,task_id,result)` | `abort_acquisition(reason)` | `reason u8` | `task_id` | P0 |
| 删除会话 | `0x3:0x04` | `action(3,4,0,args)` | `otl_client_delete_session(c,session,confirm,job_id,result)` | `delete_session(session,confirm)` | `session u32, confirm u32` | `job_id` | P1 |
| 标定 | `0x3:0x05` | `action(3,5,0,args)` | `otl_client_calibrate(c,type,mode,job_id,result)` | `calibrate(type,mode)` | `type/mode u8` | `job_id` | P1 |
| 软件触发 | `0x3:0x06` | `action(3,6,0,{count})` | `otl_client_trigger(c,count,result)` | `trigger(count)` | `count u8` | `result`（同步） | P1 |
| 自动对焦 | `ACTION 0x2:0x0B` | `action(2,0x0B,0,args)` | `otl_client_autofocus(c,mode,roi,timeout,out,result)` | `autofocus(mode,roi,timeout)` | `mode u8, roi 8B, timeout u16` | `job_id/position/score` | P1 |

`start_acquisition` 建议的 C ABI：

```c
int otl_client_start_acquisition(otl_client_t* c,
                                 uint8_t mode,
                                 const char* name,
                                 otl_start_result_t* out,
                                 uint8_t* result);
```

删除/格式化的 `confirm` 不是普通参数：删除用 `0x4F544C21`，格式化用 `0x4F544C46`（仍必须由业务二次确认）。

`RESULT=1` 表示已受理；完成/失败通过：

- `0x0010` / `0x0401`（开始采集）
- `0x0011`（正常停止）
- `0x0012`（中断）
- `0x0020`（删除）
- `0x0021`（标定）

### 6.1 自动对焦

`0x2:0x0B` 是 v0.7 新增的相机对焦动作；SDK 已通过 `otl_client_autofocus` / `autofocus()` 实现。

```text
请求：mode(u8) | roi(x0,y0,w,h u16) | timeout_ms(u16)
应答：job_id(u32) | position(i32) | score(f32) | RESULT
```

- `mode=0`：单次自动对焦；
- `mode=1`：连续自动对焦（可选，设备需声明）；
- `roi` 全 0 表示全画面；
- `timeout_ms=0` 表示设备默认；
- 如果设备异步执行，返回 `RESULT=1`，完成事件为 `0x0B20 focus.done`；
- 设备不支持时返回 `RESULT=4 (UNSUPPORTED)`；
- 手动对焦仍使用 `0x2:0x0A focus_position`。

建议新增能力位（草案）：

- `capability_bitmap` bit25：支持授权状态查询；自动对焦改用 bit28；
- bit26：支持连续自动对焦。

```c
int otl_client_autofocus(otl_client_t* c,
                         uint8_t mode,
                         const otl_roi_t* roi,
                         uint16_t timeout_ms,
                         otl_focus_result_t* out,
                         uint8_t* result);
```

完成事件（草案）：`0x0B20 focus.done`，数据为 `job_id(4), position(i32), score(f32), result(u8)`。

---

## 7. 存储

| 业务功能 | 协议地址 | 现有通用调用 | 建议 C ABI | 建议 C++ / Python | 输入 | 输出 | 优先级 |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 容量/状态 | `0x5:0x01..0x03` | `read(5,1/2/3,0)` | `otl_client_get_storage_info(c,otl_storage_info_t*)` | `get_storage_info()` | 无 | `total/free/state` | P0 |
| 空间估算 | `0x5:0x04` | `request_tid(2,5,4,0,{runtime,mode})` | `otl_client_estimate_space(c,runtime,mode,need_bytes,result)` | `estimate_space(runtime,mode)` | `runtime u32, mode u8` | `need_bytes u64` | P0 |
| 格式化 | `ACTION 0x5:0x05` | `action(5,5,0,args)` | `otl_client_format_storage(c,target,quick,confirm,job_id,result)` | `format_storage(target,quick,confirm)` | `target/quick u8, confirm u32` | `job_id` | P1 |
| 格式化进度 | `0x5:0x06` | `read(5,6,0)` | `otl_client_get_format_progress(c,otl_format_progress_t*)` | `get_format_progress()` | 无 | `state/percent/eta` | P1 |

`estimate_space` 返回 Byte；对应华飞 `GET_NEED_SPACE` 的 MB 需要换算。`get_storage_info` 内部可能发起 3 次 READ（total/free/state），对实时性敏感的场景可拆开读取。

---

## 8. 时间与元数据

| 业务功能 | 协议地址 | 现有通用调用 | 建议 C ABI | 建议 C++ / Python | 输入 | 输出 | 优先级 |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 读时间 | `0x6:0x01` | `read(6,1,0)` | `otl_client_get_time_info(c,otl_time_info_t*)` | `get_time_info()` | 无 | `utc/mono/sync/uncertainty` | P0 |
| 设置时间 | `MGMT 0x02` | `request_tid(1,0,2,0,args)` | `otl_client_set_time(c,utc_ns,uncertainty,applied,result)` | `set_time(utc_ns,uncertainty)` | `utc u64 ns, unc u32 ns` | `applied u64` | P0 |
| 时间探测 | `MGMT 0x09` | `request_tid(1,0,9,0,args)` | `otl_client_probe_time(c,t1,t2,t3,unc,result)` | `probe_time(t1)` | `t1 u64 ns` | `t2/t3/unc` | P1 |
| 元数据注入 | `0x6:0x03` | `write(6,3,0,50B)` | `otl_client_inject_metadata(c,bytes,len,result)` | `inject_metadata(bytes)` | `50 Byte` | `result` | P1 |
| 元数据状态 | `0x6:0x05` | `read(6,5,0)` | `otl_client_get_metadata_state(c,otl_metadata_state_t*)` | `get_metadata_state()` | 无 | `state` | P2 |
| 高度基准 | `0x6:0x04` | `read/write(6,4,0)` | `get_altitude_ref_m` / `set_altitude_ref_m` | 同名 | `f32 m` | getter f32 | P1 |

时间同步在格式化期间的行为见第 16 节，不建议依赖格式化进行中对时。

---

## 9. 预览

| 业务功能 | 协议地址 | 现有通用调用 | 建议 C ABI | 建议 C++ / Python | 输入 | 输出 | 优先级 |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 预览源列表 | `0x7:0x01` | `read(7,1,0)` | `otl_client_list_preview_sources(c,out,cap,count)` | `list_preview_sources()` | 无 | `otl_preview_source_t[]` | P1 |
| 读/设预览源 | `0x7:0x02` | `read/write(7,2,0)` | `get_preview_source` / `set_preview_source` | 同名 | `u8 0/1/2/3` | getter u8 | P0 |
| 预览状态 | `0x7:0x03` | `read(7,3,0)` | `otl_client_get_preview_state(c,otl_preview_state_t*)` | `get_preview_state()` | 无 | `stream/state/fps/age` | P0 |
| 预览启动 | `ACTION 0x7:0x05` | `action(7,5,0,args)` | `otl_client_start_preview(c,source,profile,transport,stream_id,result)` | `start_preview(...)` | `source/profile/transport u8` | `stream_id` | P0 |
| 预览停止 | `0x7:0x06` | `action(7,6,0,{stream})` | `otl_client_stop_preview(c,stream_id,result)` | `stop_preview(stream_id)` | `stream_id u32` | `result` | P0 |
| 预览地址 | `0x7:0x07` | `read(7,7,0)` | `otl_client_get_preview_uri(c,buf,cap,len)` | `get_preview_uri()` | `cap u32` | `rtsp url` | P0 |

---

## 10. 会话与文件

| 业务功能 | 协议地址 | 现有通用调用 | 建议 C ABI | 建议 C++ / Python | 输入 | 输出 | 优先级 |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 会话列表 | `0x8:0x01` | `read(8,1,0)` | `otl_client_list_sessions(c,out,cap,count)` | `list_sessions()` | 无 | `session_entry[]` | P1 |
| 会话描述 | `0x8:0x02` | `request_tid(2,8,2,0,{session})` | `otl_client_describe_session(c,session,out)` | `describe_session(session)` | `session u32` | `session_desc` | P1 |
| 文件列表 | `0x8:0x03` | `request_tid(2,8,3,0,{session})` | `otl_client_list_files(c,session,out,cap,count)` | `list_files(session)` | `session u32` | `file_entry[]` | P1 |
| 范围读文件 | `0x8:0x04` | `request_tid(2,8,4,0,args)` | `otl_client_read_file(c,session,file,offset,length,out,cap,out_len,result)` | `read_file(...)` | `session u32,file u16,offset u64,length u32` | `bytes` | P1 |
| 清单 | `0x8:0x05` | `request_tid(2,8,5,0,{session})` | `otl_client_get_manifest(c,session,buf,cap,len)` | `get_manifest(session)` | `session u32` | JSON 字符串 | P2 |
| BP 只读取数 | TCP 9101 | `otl_bp_read` | 保留 `otl_bp_read` | `BpClient::read` / `bp_read` | session/file/offset/length | bytes | 已有 |

数组接口统一采用：

```c
int otl_client_list_sessions(otl_client_t* c, otl_session_entry_t* out,
                             uint32_t capacity, uint32_t* count);
```

`count` 为实际写入数量；容量不足时返回已写入数量，业务可扩容重试。

---

## 11. 事件、遥测、链路

| 业务功能 | 建议接口 | 输入 | 输出 |
| --- | --- | --- | --- |
| 建立控制 | `hello(epoch)` | `u32` | 无 |
| 订阅遥测 | `subscribe(page,period,ttl)` | `u8,u16,u16` | `granted_period u16` |
| 取事件 | `poll_event(timeout)` | `timeout ms` | `Event` / `None` |
| 取遥测 | `poll_telemetry(timeout)` | `timeout ms` | `Telemetry` / `None` |
| 等待指定事件 | 建议新增 `wait_event(code,timeout)` | `u16 code` | `Event` |
| 读链路选择 | `get_cp_link_select()` | 无 | `u8` |
| 写链路选择 | `set_cp_link_select(select)` | `u8` | `Response` |
| 串口路径 | `get_serial_port` / `set_serial_port` | `string` | `string` / `Response` |
| 串口波特率 | `get_serial_baud` / `set_serial_baud` | `u32` | `u32` / `Response` |
| 串口格式 | `get_serial_format` / `set_serial_format` | `u8` | `u8` / `Response` |
| 串口状态 | `get_serial_status()` | 无 | `u8` |
| 实际 CP 承载 | `get_cp_link_active()` | 无 | `u8` |
| 复位 | 建议新增 `reset(mode)` | `u8` | `Response` |
| 日志级别 | `get_log_level` / `set_log_level` | `u8` | `u8` / `Response` |
| 自检 | `self_test()` | 无 | `ACCEPTED` + 事件 `0x0090` |

对应 C ABI 仍使用 `otl_client_*` 前缀；已有 `otl_client_hello/subscribe/poll_event/poll_telemetry` 可直接保留。`set_cp_link_select` 和串口参数写入后按协议复位生效，不能假设当前连接立即切换。

---

## 12. 发现与 BP

| 功能 | 建议接口 | 输入 | 输出 |
| --- | --- | --- | --- |
| UDP 发现 | `otl_discover(host,port,timeout,out,cap,count)` | `host,port,timeout` | `otl_discovery_t[]` |
| BP 读 | `otl_bp_read(host,port,session,file,offset,length,out,cap,len)` | 连接/会话/文件/范围 | bytes |
| 链路选择 | 见第 11 节 | — | — |

---

## 13. 华飞协议

华飞是独立协议栈，已经有命名接口，不需要再包 `otl_client_read/write`：

| 功能 | C ABI | C++ / Python | 输入 | 输出 |
| --- | --- | --- | --- | --- |
| 连接 | `otl_huafei_new(host,9001)` | `HuafeiClient.connect` | `host,port` | handle |
| 开始 | `otl_huafei_start` | `start()` | 无 | `bool` |
| 停止 | `otl_huafei_stop` | `stop()` | 无 | `bool` |
| 中断 | `otl_huafei_abort` | `abort()` | 无 | `bool` |
| 标定 | `otl_huafei_auto_calibration` | `auto_calibration()` | 无 | `bool` |
| 格式化 | `otl_huafei_format_ssd` | `format_ssd()` | 无 | `bool` |
| 飞行高度 | `otl_huafei_set_flight_height` | `set_flight_height` | `u32` | `bool` |
| 设置视频 | `otl_huafei_set_video_type` | `set_video_type` | `u32` | `bool` |
| 读取视频 | `otl_huafei_get_video_type` | `get_video_type` | 无 | `u32` |
| 空间估算 | `otl_huafei_get_need_space` | `get_need_space` | `runtime u32` | `MB u32` |
| GPS | `otl_huafei_send_gps` | `send_gps` | `utc秒,lon,lat,alt,yaw,roll,pitch` | `bool` |
| 心跳 | `otl_huafei_poll_heartbeat` | `poll_heartbeat` | `timeout` | `HuafeiHeartbeat` |
| 超时 | `otl_huafei_set_timeout` | `set_timeout` | `ms` | 无 |

华飞没有 TID/TP/异步 pipeline；一次只能有一个未完成请求。

---

## 14. 实施优先级

| 优先级 | 包装范围 | 原因 |
| --- | --- | --- |
| P0 | 设备状态、活动任务、开始/停止/中断、曝光/增益、存储信息、时间读写、预览启停/URL、链路状态 | 业务最常用，先消除查表 |
| P1 | 空间估算/格式化、会话/文件、元数据、ROI/binning、串口参数、日志 | 常用但依赖设备能力 |
| P2 | 字典/描述符、能力/限制、统计、错误历史、自检 | 诊断/高级功能 |

实现方式：

1. 在 `otl_c_api.h` 增加 typed 函数和结构体；
2. `c_api.cpp` 内部调用现有 `Client::read/write/action`，固定地址与参数编码；
3. `client.hpp/cpp` 增加同名 C++ 方法；
4. Python 增加对应方法；
5. 为每个 wrapper 增加协议级测试（Mock）和真实设备联调项；
6. 通用 `read/write/action` 保留，用于设备自定义对象。

---

## 15. 设备控制扩展（已并入 v0.7）

电机、电气控制和传感器已并入 OTL/1 v0.7 附录 E.4（`GRP=0xB`），SDK 已提供 C++/C ABI/Python typed API。建议用 `GRP=0xB` 做通用设备控制扩展，
以 32 位 `device_uid` 抽象设备：

```text
NODE(8) + DEVICE_ID(16) + CHANNEL_ID(8)
```

设备侧通过 `device_desc` / `channel_desc` 声明：

- 设备类型（旋转电机、直线电机、电气控制、传感器、组合 I/O）；
- 接受的控制（角度/行程/布尔/数值/回零/停止）；
- 输出参数（位置、速度、限位、编码器、布尔/数值传感器）；
- 单位、范围、步进、默认值、访问方向。

完整设计、对象地址、事件和 API 表见 [设备控制模型.md](设备控制模型.md) 和
[DEVICE_CONTROL_MODEL.xlsx](DEVICE_CONTROL_MODEL.xlsx)。该部分已并入 **OTL/1 v0.7 附录 E.4**，并已由 SDK v0.8.0 增量实现。

## 16. 与异步/长任务的关系

- 这些 typed wrapper 默认仍是**同步请求/应答**；
- `start_acquisition`、`format_storage` 等 ACTION wrapper 返回 `ACCEPTED` 后立即返回，完成通过事件；
- 5 个 READ 真正并发需要单独的 `submit/await` pipeline，不是这些 getter 自动具备；
- 格式化期间是否可以 `set_time` 取决于设备状态机；当前规范未明确允许 MAINTENANCE 下 `time.set`，建议先对时再格式化，或补充协议条款。

相关文档：

- [协议 v0.7 草案](../../DOC/protocol/otl-protocol.md)
- [完整业务接口速查](API速查.md)
- [用户指南](用户指南.md)
- 华飞双栈（产品文档）
- [PSDK 业务补充（含自动对焦、采集配置、云台等）](../../DOC/protocol/psdk-business-supplement.md)
- [v0.7 扩展对象已实现 API](扩展对象API.md)
