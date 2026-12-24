# Changelog

本文件记录版本级的变更，格式参照 Keep a Changelog。

## [Unreleased]

### Added

- 仓库基础：专有许可、编码与注释规范、注释规范自动检查、CI（gcc 和 clang 两种编译器编译并运行单元测试）。
- `Std_Types`：平台无关的整型、布尔类型和返回值类型。
- `MemMap`：内存段宏的默认（空）映射。
- `Crc`：CRC-8（SAE J1850）、CRC-16（CCITT-FALSE）、CRC-32（BZIP2），支持分段计算。
- `Det`：开发错误记录，保存最近一次错误。
- `Can`：驱动接口（初始化、模式、错误状态、波特率、发送、发送完成通知）和 `ports/host/Can_Host.c` 主机参考驱动（软件控制器模型，测试可投递接收帧、触发发送确认、强制总线关闭）。
- `CanIf`：控制器模式管理、按（控制器、接收句柄、带掩码的 CAN 标识）过滤接收帧、发送转交驱动、总线关闭后置停止状态并通知 `CanSm`。
- `PduR`：以（来源模块、源 PDU 标识）为键的单张路由表，连接 `CanIf`、`CanTp` 与 `Dcm` 之间五个方向的收发与确认。
- 主机测试：`test_canif.c`、`test_pdur.c`；`test_cantp.c` 改为经真实的 `CanIf`、`PduR` 和主机驱动运行，不再使用 CanIf、PduR 桩；新增 `Dcm_Stub`（模拟诊断管理器）和 `CanSm_Stub`（记录状态管理器收到的通知）。
- 测试配置样板：`test/config/Can_Cfg.{h,c}`、`CanIf_Cfg.{h,c}`、`PduR_Cfg.{h,c}`、`Dcm_Cfg.h`。
- 配置目录可选：CMake 变量 `CHASSIS_CONFIG_DIR` 指定主机测试所用的 `<Module>_Cfg` 目录（默认 `test/config/`）；`tools/joint-build.rkt` 用 casting 生成的配置跑一遍生成、构建和测试。测试与样板配置里的宏名改为 casting 生成的名字（`CANIF_RX_PDU_DIAG_REQUEST_PHYSICAL`、`CANTP_RX_SDU_DIAG_REQUEST_PHYSICAL`、`DCM_RX_SDU_DIAG_REQUEST_PHYSICAL` 等）。
