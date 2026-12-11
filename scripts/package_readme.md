# OTL SDK 0.8.0（分发包）

协议：**OTL/1 v0.7**（SDK 保持 v0.6 基线兼容）
本包：**Windows amd64（MinGW 构建）**

## 目录

```text
otl-sdk-0.8.0/
├─ bin/otl_sdk.dll              运行时动态库
├─ lib/                         导入库 libotl_sdk.dll.a、静态库 libotl_sdk_static.a
├─ include/otl/                 头文件（含 otl_c_api.h、enums.hpp）
├─ python/otl_sdk/              Python 包（ctypes 绑定）
├─ examples/
│  ├─ c/  cpp/  python/         基础示例
│  ├─ drone/                    无人机载荷示例（C/C++/Python）
│  └─ host/                     上位机轮询骨架（事件+遥测+看门狗）
├─ share/otl-sdk/docs/          中文文档
├─ LICENSE.txt                  SDK 许可与使用条款
├─ SHA256SUMS.txt               文件校验清单
├─ VERSION.txt
└─ README.md
```

## 运行环境

- Windows 10/11 x64（系统自带 UCRT）；Windows 7/8.1 需安装 Universal C Runtime 更新；
- C/C++ 开发使用 MinGW-w64（UCRT）工具链；本包提供 `libotl_sdk.dll.a` 导入库，不提供 MSVC `.lib`；
- 运行时将 `bin/otl_sdk.dll` 放到可执行文件同目录或加入 `PATH`；
- Python 3.8+ 64 位（仅使用标准库 `ctypes`）；
- 静态库链接需定义 `OTL_SDK_STATIC`，详见《分发与链接》。

## 快速开始

C（动态库）：

```bash
gcc -std=c11 -Iinclude examples/c/otl_demo.c -Llib -lotl_sdk -o demo
# Windows 运行时把 bin/otl_sdk.dll 放到 demo.exe 同目录
```

C++：

```bash
g++ -std=c++17 -Iinclude examples/cpp/otl_demo.cpp -Llib -lotl_sdk -o demo_cpp
```

Python（在包根目录执行）：

```bash
set PYTHONPATH=python
python examples/host/host_pump.py <device-ip>
```

## 文档

- [用户指南](share/otl-sdk/docs/用户指南.md)
- [上位机能力适配（能力位/结果码）](share/otl-sdk/docs/上位机能力适配.md)
- [枚举与状态（上位机必读）](share/otl-sdk/docs/枚举与状态.md)
- [API速查](share/otl-sdk/docs/API速查.md)
- [指令表](share/otl-sdk/docs/指令表.md)
- [扩展对象 API](share/otl-sdk/docs/扩展对象API.md)
- [分发与链接](share/otl-sdk/docs/分发与链接.md)
- [授权模型](share/otl-sdk/docs/授权模型.md)
- [原始帧抓包](share/otl-sdk/docs/原始帧抓包.md)

## 说明

- 授权：设备只读授权状态；未授权时除 identity/hello/授权查询外返回 `DENIED`；
- 轮询：`poll_event(timeout_ms)` 的 timeout 必须 > 0，详见《枚举与状态》第 11 节；
- 数据访问：L3 会话/文件/预览有 typed API（`list_sessions/list_files/read_file`、`get_preview_sources/state/profiles`）；
- 本包用于 OTL/1 设备联调与上位机集成。
