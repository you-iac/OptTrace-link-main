# OTL SDK 0.8.0（Linux {{ARCH}} 分发包）

协议：**OTL/1 v0.7**（SDK 保持 v0.6 基线兼容）  
平台：**Linux {{PLATFORM}}（glibc）**

## 目录

```text
otl-sdk-0.8.0-linux-{{ARCH}}/
├─ bin/otl_sdk.so                 运行时共享库
├─ lib/libotl_sdk.so              C/C++ 链接用共享库
├─ lib/libotl_sdk_static.a        C++ 静态库
├─ include/otl/                   C++ 头文件和 C ABI
├─ python/otl_sdk/                Python 包（ctypes 绑定）
├─ examples/                      C/C++/Python 示例
├─ share/otl-sdk/docs/            9 份通用 SDK 文档
├─ LICENSE.txt                    SDK 许可与使用条款
├─ SHA256SUMS.txt                 文件校验清单
├─ VERSION.txt
└─ README.md
```

## 运行环境

- Linux {{PLATFORM}}，glibc ≥ 2.24；
- GCC ≥ 6.3（C++14）；CMake ≥ 3.7（仅从源码重建时需要）；
- Python 3.8+（仅 Python 绑定时需要，64 位）；
- 串口使用 `/dev/tty*`、`/dev/ttyUSB*`，TCP/UDP 无需额外依赖。

## 快速开始

C：

```bash
gcc -std=c11 -Iinclude examples/c/otl_demo.c -Llib -lotl_sdk -o demo
LD_LIBRARY_PATH=lib ./demo
```

C++：

```bash
g++ -std=c++17 -Iinclude examples/cpp/otl_demo.cpp -Llib -lotl_sdk -o demo_cpp
LD_LIBRARY_PATH=lib ./demo_cpp
```

静态链接需定义 `OTL_SDK_STATIC`：

```bash
g++ -std=c++17 -DOTL_SDK_STATIC -Iinclude examples/cpp/otl_demo.cpp \
    lib/libotl_sdk_static.a -lpthread -o demo_static
```

Python（在包根目录执行）：

```bash
export PYTHONPATH=python
export OTL_SDK_LIB="$PWD/lib/libotl_sdk.so"
python3 examples/host/host_pump.py <device-ip>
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
