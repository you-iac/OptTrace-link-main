# 上位机轮询示例

配套文档：[枚举与状态.md](../../docs/枚举与状态.md)、[用户指南.md](../../docs/用户指南.md)（分发包内位于 `share/otl-sdk/docs/`）。
`host_pump.py` 演示一个可长期运行的上位机骨架：

- `poll_event(50)` + `poll_telemetry(1)` 同时收事件和遥测；
- 完成事件按“完成码”解析（0 成功/1 失败/2 中止/3 拒绝），不是普通应答码；
- 3 s 无数据看门狗 + `reconnect()`；
- 状态名称来自 `docs/枚举与状态.md`（也可以直接用 C++ 的 `otl/enums.hpp`）。

运行（分发包内）：

在解压后的包根目录执行：

```bash
set PYTHONPATH=python          # Windows
export PYTHONPATH=python       # Linux/macOS
python examples/host/host_pump.py <device-ip>
```

C++ 工程应包含 `otl/enums.hpp`，用 `otl::enums::device_state_name()` 等函数，
避免在界面里手写枚举表。
