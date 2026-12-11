# 无人机载荷示例

配套文档：`share/otl-sdk/docs/` 下的通用 SDK 文档。

| 文件 | 语言 | 说明 |
| --- | --- | --- |
| `drone_demo.c` | C（C ABI，动态链接） | 完整流程：发现 → 连接 → 身份/授权/设备序列号 → 遥测 → 光学参数 → 预览 → 采集 → 事件 |
| `drone_demo.cpp` | C++17（RAII） | 同上，演示 C++ 工程持有 client 的方式 |
| `drone_demo.py` | Python 3 | 同上，使用 `otl_sdk` 的 ctypes 绑定 |

## 构建

示例已加入 SDK 的 CMake（`OTL_BUILD_EXAMPLES=ON`，默认开）：

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
# 产物：build/bin/drone_demo、build/bin/drone_demo_cpp
```

手工编译 C 示例：

```bash
gcc examples/drone/drone_demo.c -Iinclude -Lbuild/bin -lotl_sdk \
    -Wl,-rpath,$PWD/build/bin -o drone_demo
```

## 运行

```bash
./build/bin/drone_demo                 # UDP 自动发现
./build/bin/drone_demo <device-ip>     # 直连
./build/bin/drone_demo --discover      # 只列设备
python3 examples/drone/drone_demo.py <device-ip>
```

未授权时（无 `identity.bin` 或与设备序列号 不符）程序仍能跑：`identify` 返回
`UNLICENSED`，读/写/预览/采集返回 `DENIED(0x06)`，并会收到 `0x0A01` 事件；
授权后即可正常控制。
