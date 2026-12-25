# Chassis

开源的车规基础软件栈，C 语言实现：CAN、LIN、以太网通信，UDS 与 DoIP 诊断，NvM 存储，以及刷写用的引导加载程序（FBL）。分层和命名沿用 AUTOSAR，目的是逐个模块替换商业 AUTOSAR 栈，同时不依赖任何 AUTOSAR 工具链。

**当前状态：阶段 1（Crc、Det、Can、CanIf、PduR、CanTp、Dcm 服务端、Dem、Fls、Fee、NvM、Crypto、SecOC、IdsM、FBL 安全启动、连接 SoC 的 Bridge、Os 调度表、StbM、Com、CanNm、WdgM、FiM、EthTSyn、Eth、EthIf、TcpIp、SoAd、DoIP 服务端，均带主机测试；其余待补）。** 目前没有任何部分达到可量产的程度，后续安排见 `docs/roadmap.md`。

本仓库按 Apache License 2.0 授权，见 `LICENSE`。可在该许可条款下使用、修改和分发本软件；软件不提供任何担保。

## 目录

| 路径 | 内容 |
| --- | --- |
| `include/` | 各模块的对外头文件 |
| `src/core/` | 与总线无关的服务（Crc、Det，后续 NvM、Fee、Dcm、Dem） |
| `src/bus/`、`src/tp/`、`src/net/`、`src/os/`、`src/boot/` | 总线驱动与接口、传输协议、以太网、操作系统抽象、引导加载程序（待建） |
| `ports/host/` | 供单元测试和仿真使用的主机参考移植 |
| `test/` | 主机单元测试 |
| `tools/` | `check-headers.rkt`，注释规范检查 |
| `docs/` | 编码规范、架构、需求、路线 |

芯片相关的驱动和操作系统移植放在使用该芯片的项目仓库里，不放在本仓。

## 编译与测试

需要 CMake 3.20 以上、C99 编译器、Racket（只用于注释规范检查）。

```bash
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
racket tools/check-headers.rkt .
```

## 配套仓库

`casting`（开源，Racket）是配置工具：读取并校验 ECU 配置，生成本栈使用的 `<Module>_Cfg.h` 和 `<Module>_Cfg.c`。
