# 路线

按“先能在真实硬件上跑通一条链路，再补齐模块，最后打磨到量产”的顺序推进。每一阶段都有可以上台架验证的结果。

## 阶段 0：仓库与规范（已完成）

- 私有仓库、许可文本、编码与注释规范、自动检查、CI。
- 基础模块：`Crc`、`Det`、`Std_Types`、`MemMap`。
- 配置工具 `casting` 的骨架：读配置、校验、生成一个模块的配置头文件。

## 阶段 1：CAN 诊断闭环（当前）

目标：雷达控制器上，通过 CAN 完成一次 UDS 诊断和一次刷写。

1. `Osal` 主机移植和 AM261x 移植接口（任务、中断、临界区）。
1b. `Os`（#33）：确定性调度——计数器、调度表、到期点激活任务、按优先级执行、WCET/迟到/丢失监控、同步启动。已完成：`include/Os.h`、`src/os/Os.c`、`test/config/Os_Cfg.*`、`test/test_os.c`（11 个用例）、SRS_Os_00001–00011。时间基的 StbM 已完成（#38），EthTSyn 已完成（#44）。
2. `CanTp`（ISO 15765-2）、`Can` 驱动接口、`CanIf`、`PduR`：均已按标准重新实现并配主机单元测试，`test_cantp.c` 已在真实的 `CanIf`、`PduR` 和主机参考驱动上运行。
3. `Dcm` 服务端第一批服务：0x10、0x11、0x22、0x27、0x28、0x2E、0x31、0x3E、0x14；`Dcm` 客户端（`Dcm_DiagRequest` 一类的请求接口），供测试、刷写工具和网关转发使用。
4. `Fls` 驱动接口、`Fee`、`NvM`。
5. `FBL` 最小刷写流程，CAN 通道。镜像格式、密钥槽和校验接口按下面“信息安全主线”的安全刷写设计一次到位，本阶段先接明文下载，签名与 CMAC 校验在主线里打开。
6. `casting` 生成 `Can_Cfg`、`CanIf_Cfg`、`PduR_Cfg`、`CanTp_Cfg`、`Dcm_Cfg`；`test/config/` 的全部配置改为 `casting` 由 `chassis-test.rkt` 生成的输出，`tools/joint-build.rkt` 重新生成、比对入库文件并用生成结果跑主机测试，两仓的 CI 都跑它。

验证：Vector 等现有栈的部分功能被逐一替换，每替换一个模块做一次台架回归。

## 阶段 2：通信与应用层支持

0. `StbM`（#38，已完成）：同步时间基——纯/全局/本地时间基、按计数算时间、`StbM_BusSetGlobalTime` 的跳变与速率校正、同步超时监控、偏移、评分与状态；待补：`casting` 的 StbM 表；EthTSyn 已接入（#44）。

1. `Com`（#36，已完成）：信号打包与解包（DBC 的小端/大端锯齿编号、更新位、符号扩展）、发送模式与传输属性、I-PDU 组、接收超时监控与失效值，`PduR` 的 `com-tx` 源与 `com` 目标；待补：`casting` 的 Com 表（由 DBC 生成，另立 issue）、与 `SecOC` 受保护信号、信号级限流。
2. `Dem`：DTC 状态管理、冻结帧、扩展数据记录，与故障码表联动。
3. `CanNm`（#40，已完成）：CAN 网络管理——BUS_SLEEP / REPEAT_MESSAGE / NETWORK_MESSAGE / WAIT_BUS_SLEEP 状态机、立即 NM 报文、NM 超时与等待总线休眠、重复报文请求、用户数据与节点标识，经 `PduR` 走 `CanIf`；待补：`casting` 的 CanNm 表、部分网络（Pn）、与 `Com`/应用唤醒的联动。
4. `WdgM`、`FiM`（#42，已完成）：看门狗管理——被监控实体的存活监控（参考周期、期望指示数与余量）、全局状态 OK/FAILED/EXPIRED 与截止时间、RESET/SUSPEND/OFF 模式、显式确认、端口触发的看门狗；功能抑制——功能到 Dem 事件的链接与状态位掩码、状态变化通知、读不到状态时安全侧抑制；待补：`casting` 的 WdgM/FiM 表、与 `Dem` 的使能事件（`Dem_SetEventStatus` 之外的启用/禁用）联动。

## 阶段 3：LIN

1. `Lin` 主节点驱动：调度表、校验和、从节点响应超时。
2. `LinIf`、`LinTp`、`LinNM`。
3. 配置工具支持 LDF 导入。

## 阶段 4：以太网

1. `Eth` 驱动接口、`EthIf`、`TcpIp`（本仓按 AUTOSAR SWS 实现，引擎用 lwIP）。已完成 `Eth` 驱动接口（缓冲区交接、推送接收）与主机参考驱动、`EthIf`（模式、发送状态、VLAN 标签插入与剥离、按 EtherType 分发）及主机测试；`TcpIp`（引擎可插拔，主机参考引擎为回环）、`SoAd`（连接组、监听与已接受连接、UDP 回到发送方）及主机测试；`DoIP`（ISO 13400-2:2019 服务端：车辆识别、路由激活、诊断报文经 `PduR` 到 `Dcm` 并回包、存活检查与不活动定时器）及主机测试。
2. `SoAd`、`DoIP`：诊断和刷写走以太网。已完成，FBL 经 `DoIP` 刷写待以太网车型接入时验证。
3. 按 OPEN Alliance TC8 的用例组织 `EthIf`、`TcpIp` 的主机单元测试。
4. gPTP 时间同步（`EthTSyn`，#44，已完成）：IEEE 802.1AS 的 Sync/Follow_Up/Pdelay 报文经 `EthIf` 分发，两步法与修正字段、链路延迟测量（t1/t2/t3/t4 两个时间戳端口）与超时，经 `StbM_BusSetGlobalTime` 交给时间基；待补：主时钟与 BMCA、相邻速率比、`casting` 的 EthTSyn 表。
5. 车载网络管理（以太网）。

## 信息安全主线（贯穿阶段 1～4，与 powertrain 同步）

两仓共做一条从芯片信任根到应用、从刷新到通信的信任链。接口约定先写进两仓的 `docs/architecture.md`，再写代码；每个功能在两仓各有一个 issue 并互相引用。

1. `Crypto`（#3）：算法接口（AES-CMAC、AES-GCM、SHA-256/384、ECDSA/RSA 验签、随机数、密钥槽），引擎绑定芯片安全模块（SHE、HSE、SE），与 powertrain 的 `Crypto` 是同一份约定。最先做，其余各项都依赖它。第一批已合入：密钥槽、AES-128-CBC/CMAC/GCM、SHA-256、HMAC-SHA-256、随机数、密钥派生与主机参考引擎；ECDSA P-256 签名与验签（主机参考引擎 `Crypto_Sw_P256.c`，RFC 6979 A.2.5 向量）也已合入；待补：SHA-384、RSA 验签和芯片安全模块的引擎。
2. FBL 安全启动（#4）：带清单和签名的应用镜像，跳转前校验哈希与签名，校验失败留在 FBL。已合入：镜像头 + ECDSA P-256 签名的镜像格式、分块哈希验签、完整标志、安全版本防回滚、A/B 槽回退；与 powertrain 的 `SecBoot`（#16）共同构成 Boot ROM → FBL → 应用、Boot ROM → ABL → 应用的验证链。
3. 安全刷写（#5）：已完成 0x34/0x36/0x37 与按块 CMAC 或签名、0x31 的存储检查与依赖检查例程、防回滚计数提交；已完成 0x29 身份认证（`SecCert` 紧凑证书 + 挑战签名）和 0x27 非对称变体（0x07/0x08 一轮往返的证书与所有权证明）；本项完成；powertrain 的 `Ucm`（#20）经本仓的 `Dcm` 客户端刷写 MCU 时走同一流程。
4. `SecOC`（#6）：CAN、LIN 的新鲜值管理、发送侧 CMAC 生成、接收侧校验，`PduR`/`Com` 的受保护 PDU 格式，`casting` 的配置表；与 powertrain 的 `SecOC`（#34）对应，网关转发后重新认证。第一批已合入：接口型 PDU 的发送侧保护与接收侧校验（计数型新鲜值、AES-CMAC）、`PduR` 路由、`casting` 表；待补：LIN、`Com` 集成、新鲜值持久化、TP 型 PDU（CanTp 上的受保护诊断）。
5. `IdsM`（#7）：总线异常（bus-off 风暴、异常帧）、诊断滥用（0x27 连续失败、错误种子）和限流，事件格式与 powertrain 的 `IdsM`（#19）相同，反应由项目定义（`Dem` 事件、下线）。第一批已合入：五类规则表（bus-off 风暴、非预期帧、PDU 限流、0x27 失败、SecOC 校验失败）、窗口计数、与 powertrain 相同的事件格式、项目反应函数，`CanIf`/`Dcm`/`SecOC` 的传感器已接入；待补：`casting` 的规则表、`Com` 信号级限流、CanTp 多帧 Flood。
6. `Bridge`（#23）：与 powertrain `Bridge`（#54）成对的 MCU–SoC 片间链路，统一信封（起点、版本、通道、长度、序号、时间戳、CRC32 IEEE 802.3）、静态路由表、可选 E2E 钩子、UDP 参考传输；两仓以同一条黄金帧验证线上一致。已完成：`include/Bridge.h`、`src/tp/Bridge/Bridge.c`、`ports/host/Bridge_Udp.c`、`test/test_bridge.c`、SRS_Bridge_00001–00010。
验证：SoC 与 MCU 的镜像都用开发证书签名，篡改镜像后拒绝启动；刷写用开发密钥完成一次签名下载；SecOC 用开发密钥完成一次带 MAC 的收发，篡改后丢弃。

## 阶段 5：量产打磨

1. MISRA C:2012 零偏离，静态分析（QAC 或 Polyspace）无未处置告警。
2. 单元测试覆盖率达标，整理测试记录。
3. 需求、设计、测试三者的追溯关系。
4. 安全手册、集成手册、 Release 说明。
5. 按项目做功能安全分析（危害分析与 ASIL 等级分配）。
