# OptTrace Link

面向高光谱、多光谱及其他成像设备的统一通信与适配规范。

## 项目背景

同一种或相近型号的相机，在无人机、机器人、工业检测等不同项目中，往往需要分别定制通信协议和控制接口，造成重复开发，也增加了后续维护与设备替换的成本。

OptTrace Link 希望建立一套可复用的设备能力与通信适配约定，让设备以一致的方式接入不同载体和应用系统，减少因项目变化而重复设计协议的工作。

## 适用范围

以高光谱相机为主要对象，逐步扩展到多光谱相机及其他具有相似控制与采集需求的成像设备。

典型应用场景包括：

- **无人机挂载：** 作为机载设备进行图像与光谱数据采集。
- **机器人负载：** 用于移动巡检、到点采集等任务。
- **工业检测：** 用于产线、传送带或固定工位的数据采集。
- **固定监测：** 以类似监控相机的方式部署，进行持续观察或定时采集。
- **独立拍摄：** 以类似普通相机的方式操作多光谱等设备，完成预览、拍摄和数据获取。
- **其他场景：** 实验室、扫描平台，以及后续出现的同类设备应用。

## 项目目标

- 统一设备接入、参数配置、采集控制、状态上报和数据访问等共性约定。
- 同步提供配套 SDK，复用公共设备接口与通信逻辑，通过适配扩展不同设备和接入方式。
- 支持同类设备跨载体、跨项目复用，降低接入和联调成本。
- 保留不同设备的能力差异，为光谱特性及专有功能提供扩展空间。
- 为设备端、上位机和业务系统提供共同遵循的接口依据。

## 总体原则

- **共性统一：** 相同功能保持一致的含义与交互方式。
- **按需支持：** 根据设备实际能力提供功能，允许不同设备存在差异。
- **适配解耦：** 尽量减少设备控制逻辑对具体载体和连接方式的依赖。
- **逐步演进：** 从实际设备与项目需求出发，验证后逐步完善。

协议聚焦设备通信与控制，载体运动控制、业务流程和具体分析算法由对应系统负责。

## 与载体 SDK 的关系

当载体已提供通信协议或 SDK（如 [DJI PSDK](https://developer.dji.com/doc/payload-sdk-tutorial/en/function-overview/basic-function/basic-camera-function/camera-basic.html)）时，优先复用其通信机制，通过适配层将平台接口映射到统一的设备能力。

对于已有接口能够覆盖的功能，无需重新实现平台通信协议；对于未覆盖的设备能力或缺少现成接口的场景，再按需定义补充通信约定。

## 当前状态

项目处于协议设计与 SDK 验证阶段，已形成 OTL/1 v0.7 协议草案和配套测试 SDK；v0.7 扩展对象与 L3 会话/文件/预览访问已贯通 C ABI、C++ 与 Python，保持 v0.6 基线兼容。

主链路为 RJ45 或 USB 虚拟网卡（100/1000 Mbit/s）：控制、数据与视频预览共用一条链路，视频通过 RTSP 提供，不使用 PoE；设备端为 ARM Linux 开发板或 MCU。CAN 仅作为消息模型参考，不采用物理层。

协议格式与命令定义见协议文档；SDK 接口与实现见 [SDK 说明](sdk/README.md)。

## 项目文档

- [产品需求文档](DOC/PRD.md)：项目需求范围、质量要求与验收依据。
- [设备通信协议 v0.7（草案）](DOC/protocol/otl-protocol.md)：RJ45/USB 虚拟网卡主链路的 OTL/1 消息、对象字典与交互约定；含 PSDK 业务补充和 `GRP=0xB` 通用设备控制。
- [CAN 机制参考（不用于物理层）](DOC/protocol/can-reference.md)：CAN/CANopen 概念对照与标识符、分段设计说明；CAN 物理层不采用。

## SDK 与测试

- [SDK 说明](sdk/README.md)：C++17 测试 SDK、C ABI、Python ctypes 封装与冒烟测试；覆盖 TP 流控/重传、TCP CP/重连、串口 CP（硬件/虚拟串口）、hello/遥测/去重、BP、UDP 发现和最小 RTSP 控制。
- 目标平台：amd64、arm64；x86、armhf 可选；Python/ctypes 位数必须与 SDK DLL 一致。
- SDK 支持 OTL/1 与华飞 TCP 9001 双栈；OTL v0.7 增量覆盖相机时序/自动曝光/自动对焦、采集配置、遥测、云台、工程复制、电源/CPU 与通用设备控制。华飞协议见 [华飞协议.md](products/Huafei/docs/华飞协议.md)。
- 使用指南与示例：[SDK 用户指南](sdk/docs/用户指南.md)、[完整业务接口速查](sdk/docs/API速查.md)、[业务 API 命名建议](sdk/docs/API命名规范.md) / [Excel](sdk/docs/SDK_API_NAMING.xlsx)、[SDK 指令/API 表](sdk/docs/指令表.md)、[华飞双栈](products/Huafei/docs/华飞协议.md)、[C](sdk/examples/c/otl_demo.c)、[C++](sdk/examples/cpp/otl_demo.cpp)、[Python](sdk/examples/python/otl_demo.py)。
- 通用设备控制（已并入 v0.7）：[设备控制模型.md](sdk/docs/设备控制模型.md) / [Excel](sdk/docs/DEVICE_CONTROL_MODEL.xlsx)。
- PSDK 业务补充（已并入 v0.7）：[psdk-business-supplement.md](DOC/protocol/psdk-business-supplement.md) / [Excel](DOC/protocol/PSDK_BUSINESS_SUPPLEMENT.xlsx)：对照 OptA7S PSDK 业务层，标出已有、补充、厂商专用与待确认项。
- v0.7 SDK 扩展对象 API：[扩展对象API.md](sdk/docs/扩展对象API.md)。
- SDK 分发（DLL/SO + C/C++ 头文件）：[分发与链接.md](sdk/docs/分发与链接.md)；Windows 用 `scripts/package.ps1`，Linux 用 `scripts/package.sh`。
- 授权状态模型（方案 A）：[授权模型.md](sdk/docs/授权模型.md)；SDK 只读状态，不定义授权文件格式。
- 构建：`powershell -NoProfile -ExecutionPolicy Bypass -File scripts/build.ps1`
- 冒烟测试：`powershell -NoProfile -ExecutionPolicy Bypass -File scripts/test.ps1`

## 参考文档

- [华飞项目通信协议](DOC/references/huafei/protocol.md)：近期项目的协议参考资料，供统一协议设计参考。
- [华飞 V1.4 的 OTL 对照表](<DOC/references/无人机与高光谱载荷通信V1.4-OTL-SDK0.8.0.xlsx>)：帧格式、华飞对比、功能映射和 OTL 业务指令。
- [华飞 V1.4 的 OTL 功能总表](<DOC/references/无人机与高光谱载荷通信V1.4-OTL-SDK0.8.0-功能表.xlsx>)：按 V1.4 表格式列出 OTL 全部 MGMT/READ/WRITE/ACTION 功能，附事件/遥测/BP/RTSP。
