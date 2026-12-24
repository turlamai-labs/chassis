# 架构

## 定位

Chassis 是一套手写的车规基础软件栈，覆盖 CAN、LIN、以太网三条总线上的通信、诊断、存储和程序更新。它不做 AUTOSAR 的 RTE 和 BSW 调度配置，也不依赖任何商业 AUTOSAR 工具：模块按 AUTOSAR 的分层和命名组织，接口保持兼容，项目通过配置工具 `blueprint` 生成配置代码后直接编译。

好处是替换 Vector 等商业栈时，应用层和诊断需求不用改；代价是放弃了 AUTOSAR 工具链生态，换来的是源码完整、可裁剪、可审计。

## 分层

```
 应用层 / 复杂设备驱动（各项目自己写，不在本仓）
 ─────────────────────────────────────────────
 服务层      Dcm  Dem  FiM  NvM  Fee  Crc  Det  WdgM
 通信服务    Com  ComM  NM  CanTp  LinTp  J1939Tp  DoIP  SoAd  TcpIp
 接口层      PduR  CanIf  LinIf  EthIf  IoHwAb
 驱动层      Can  Lin  Eth  Fls  Spi  Adc  Port  Dio  Mcu  Gpt  Icu  Wdg
 操作系统抽象  Osal（任务、中断、临界区、告警）
 ─────────────────────────────────────────────
 硬件（由各项目的移植层对接，本仓只含主机参考移植）
```

依赖只能向下，同层之间只经 `PduR` 转发。上层模块不知道下层用的是哪颗芯片。

## 目录

```
include/       所有模块的对外头文件（<Module>.h）
src/
  core/        与总线无关的服务：Crc、Det、NvM、Fee、Dcm、Dem
  bus/         Can、Lin、Eth 驱动及 CanIf、LinIf、EthIf、PduR、Com
  tp/          CanTp、LinTp、J1939Tp
  net/         TcpIp 适配、SoAd、DoIP
  os/          Osal
  boot/        FBL（引导加载程序）
ports/host/    主机参考移植，供单元测试和仿真使用
config/        配置工具的输出目录，不入库
examples/      参考配置
test/          主机单元测试
tools/         检查脚本
docs/          规范、架构、需求、路线
```

芯片相关的驱动和 Osal 实现（例如 AM261x 的 MCAL）不放在本仓，放在使用它的项目仓库里，按本仓的驱动接口对接。这样本仓只含通用代码，不会把任何一家的芯片代码带进来。

## 三条总线的实现范围

| 总线 | 驱动 | 接口 | 传输协议 | 诊断 | 备注 |
| --- | --- | --- | --- | --- | --- |
| CAN | Can（经典和 CAN FD） | CanIf | CanTp（ISO 15765-2）、J1939Tp | Dcm 经 CanTp | 网络管理 NM |
| LIN | Lin（主节点为主） | LinIf | LinTp（ISO 17987-7） | Dcm 经 LinTp | 调度表由配置生成 |
| Ethernet | Eth（MAC、MDIO、交换机） | EthIf | TcpIp（接 lwIP）、SoAd | Dcm 经 DoIP（ISO 13400） | gPTP 时间同步 |

## 程序更新（FBL）

FBL 是独立的应用，复用本仓的 Can、CanIf、PduR、CanTp、Fls、Crc、Dcm（只保留刷写相关的服务：0x10、0x11、0x27、0x28、0x31、0x34 到 0x37、0x3E）。以太网车型增加 DoIP 作为传输通道。刷写流程是：进入编程会话 → 安全访问 → 擦除 → 下载 → 校验 → 依赖检查 → 复位。

## 配置工具

`blueprint` 读取一份文本形式的 ECU 配置，校验后生成每个模块的 `<Module>_Cfg.h` 和 `<Module>_Cfg.c`。配置的参数名、类型和取值范围由本仓各模块头文件中的说明约定，`blueprint` 的模式定义与之对应。两个仓库版本对应关系记录在各自的 CHANGELOG 里。

## 验证平台

第一块验证硬件是手头的激光雷达控制器（TI AM261x 加 FPGA）：CAN 和以太网可以在真实总线上跑通；LIN 在这块板上没有收发器，先用主机仿真和 CAN/LIN 分析仪验证，再找带 LIN 的板子做实机验证。

## 质量目标

- MISRA C:2012 零偏离。
- 单元测试达到语句覆盖和分支覆盖 100%，核心算法达到修正条件判定覆盖（MC/DC）。
- 每个模块有需求条目、设计说明和测试记录，可按 ISO 26262 的要求整理成安全档案。
