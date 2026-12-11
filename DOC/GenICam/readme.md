# GenICam 参考文档

本目录收录 GenICam 标准文档，供设备能力、SDK 接口与数据格式设计参考。来源：[EMVA 官方下载页](https://www.emva.org/standards-technology/genicam/genicam-downloads/)。版本以各 PDF 正文为准。

GenICam 是一组相机接口标准，涵盖功能描述、参数访问、软件接口、数据格式及控制与维护机制。收录这些文档不代表本项目已实现或正式采用全部标准；具体采用范围与设备兼容性需在设计和验证中明确。

## 文档索引

| 文档 | 内容与用途 |
| --- | --- |
| [GenApi 2.1.1](GenICam_Standard_v2_1_1.pdf) | 定义设备 XML 描述、节点类型、参数与寄存器映射、访问权限、依赖关系及缓存规则。用于描述设备支持的功能及其访问方式。 |
| [SFNC 2.8](GenICam_SFNC_v2_8.pdf) | 标准功能命名约定，统一设备信息、图像格式、曝光、采集、触发、事件、文件访问等功能的名称、类型与含义。作为功能字典按需查阅。 |
| [PFNC 2.5](GenICam_PFNC_2_5.pdf) | 像素格式命名约定，说明分量排列、位深、数据类型、位打包及对齐等规则。用于解释图像数据的字节布局。 |
| [Pixel Format Values](GenICamPixelFormatValues.pdf) | 像素格式名称与 32 位编码的对照表，配合 PFNC 查询具体格式编号。 |
| [GenTL 1.6](GenICam_GenTL_1_6.pdf) | 定义通用传输层的软件接口，包括设备枚举、端口访问、数据流、缓冲区和事件。用于集成或开发 GenTL Producer（设备接入库）。 |
| [GenTL SFNC 1.2](GenICam_GenTL_SFNC_1_2.pdf) | 统一 GenTL 各模块的功能名称与含义，包括接口信息、设备枚举、数据流及缓冲区处理等，配合 GenTL 使用。 |
| [GenDC 1.2](GenICam_GenDC_v1_2.pdf) | 定义通用数据容器的头部、组件、数据部分及布局，包含多光谱、图像、数组和元数据示例。可用于评估光谱数据与关联元数据的组织方式。 |
| [CLProtocol 1.2](GenICam_CLProtocol_Standard_v1.2.pdf) | 将 Camera Link 串行控制接口适配到 GenApi，涉及驱动库、设备识别、XML 获取及波特率等。接入 Camera Link 设备时参考。 |
| [FWUpdate 1.0.1](GenICam_FWUpdate_Standard_v1_0_1.pdf) | 定义基于 GenApi 的固件升级机制，包括 GUF 升级包、控制文件、升级步骤和设备重新发现。规划固件升级时参考。 |
| [GenCP 1.3.1](GenICam_GenCP_1.3.1.pdf) | 定义通用控制协议，包括命令与应答、内存读写、事件、心跳、异常处理及引导寄存器。是否采用及如何承载，需结合具体传输方案确定。 |

## 阅读建议

1. **设备功能与参数：** 先读 GenApi，再按实际功能查阅 SFNC。
2. **图像与光谱数据：** 查阅 PFNC 和 Pixel Format Values；需要组合多种数据与元数据时评估 GenDC，其附录 B.5 提供多光谱图像示例。
3. **客户端 SDK 与接入库：** 配合阅读 GenTL 和 GenTL SFNC。
4. **控制与维护：** 根据传输方案阅读 GenCP；需要固件升级或 Camera Link 接入时再查阅相应文档。

## 适用边界

- GenApi 描述功能的访问机制，SFNC 统一功能语义；GenTL 定义软件接口，GenCP 定义控制报文，两者职责不同。
- GenDC 定义数据容器，实际传输仍需配套链路与协议；具体光谱数据的轴含义、波长对应关系和标定信息需结合设备明确。
- GigE Vision、USB3 Vision 是另行定义的接口标准，不在本目录中。USB 网络封装不自动等于这两种标准的兼容实现。
- 设计时按实际需求选择模块，并核对设备端和客户端支持的版本；本目录保留原始标准，项目采用规则另行记录。
