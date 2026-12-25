# 架构

## 定位

Chassis 是一套手写的车规基础软件栈，覆盖 CAN、LIN、以太网三条总线上的通信、诊断、存储和程序更新。它不做 AUTOSAR 的 RTE 和 BSW 调度配置，也不依赖任何商业 AUTOSAR 工具：模块按 AUTOSAR 的分层和命名组织，接口保持兼容，项目通过配置工具 `casting` 生成配置代码后直接编译。

好处是替换 Vector 等商业栈时，应用层和诊断需求不用改；代价是放弃了 AUTOSAR 工具链生态，换来的是源码完整、可裁剪、可审计。

## 分层

```
 应用层 / 复杂设备驱动（各项目自己写，不在本仓）
 ─────────────────────────────────────────────
 服务层      Dcm  Dem  FiM  NvM  Fee  Crc  Det  WdgM  Crypto  SecOC  IdsM
 通信服务    Com  ComM  NM  CanTp  LinTp  J1939Tp  DoIP  SoAd  TcpIp
 接口层      PduR  CanIf  LinIf  EthIf  IoHwAb
 驱动层      Can  Lin  Eth  Fls  Spi  Adc  Port  Dio  Mcu  Gpt  Icu  Wdg
 操作系统      Os（计数器、调度表、任务激活与时序监控）、Osal（中断、临界区、告警）
 ─────────────────────────────────────────────
 硬件（由各项目的移植层对接，本仓只含主机参考移植）
```

依赖只能向下，同层之间只经 `PduR` 转发。上层模块不知道下层用的是哪颗芯片。

## 目录

```
include/       所有模块的对外头文件（<Module>.h）
src/
  core/        与总线无关的服务：Crc、Det、NvM、Fee、Dcm、Dem
  security/    信息安全服务：Crypto、SecOC、IdsM（按子目录分）
  bus/         Can、Lin、Eth 驱动及 CanIf、LinIf、EthIf、PduR、Com
  tp/          CanTp、LinTp、J1939Tp、Bridge
  net/         DoIP 服务端（ISO 13400-2）
  os/          Os（调度表）、Osal
  boot/        FBL（引导加载程序）
ports/host/    主机参考移植，供单元测试和仿真使用
config/        配置工具的输出目录，不入库
examples/      参考配置
test/          主机单元测试；test/stubs 是 Dcm、CanSm 的桩，test/config 是 casting 输出的样板配置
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

## 信号层（Com）

`Com`（`src/bus/Com/Com.c`，按 AUTOSAR SWS Com）是应用信号与 I-PDU 之间的层：每个信号在模块 RAM 里有一个值，应用用 `Com_SendSignal`/`Com_ReceiveSignal` 读写；模块把一个 I-PDU 的发送信号按位打包进镜像、把收到的镜像解包成接收信号，I-PDU 经 `PduR_ComTransmit` 交给路由表指定的目标（`CanIf`、`CanTp` 或 `SecOC`），接收经 `Com_RxIndication`，确认经 `Com_TxConfirmation`（路由目标 `PDUR_DEST_COM`）。

- **打包规则与 DBC 一致**：小端信号的起始位是最低位（LSB 编号），位序向上数；大端信号的起始位是最高位（MSB 编号），字节内向下数，越过字节的最低位后跳到下一字节的最高位（锯齿编号）。类型有 BOOLEAN、UINT8..32、SINT8..32、FLOAT32、FLOAT64；带符号类型的位宽短于类型宽度时，接收侧按最高位做符号扩展；浮点信号的位宽必须等于类型宽度。`Com_Init` 逐条检查配置：I-PDU 的长度、组号和周期，每个信号是否完整落在它的 I-PDU 内，更新位是否在 I-PDU 内。
- **更新位**：每个信号可选一个更新位。发送侧自上一次发送后值被写过就置位，随发送清除；接收侧只在更新位为 1 时才采纳该信号。
- **传输属性**：TRIGGERED、TRIGGERED_WITHOUT_REPETITION、TRIGGERED_ON_CHANGE、PENDING、NONE。只有 I-PDU 所属的组已启动且发送模式是 DIRECT 或 MIXED 时，触发属性才启动一次直接发送；否则值只是更新，随下一次发送带出。`Com_SendSignal` 在组未启动时照常更新值。
- **发送模式**：NONE、PERIODIC、DIRECT、MIXED；每个 I-PDU 配置周期、重复次数、重复周期和最小延迟。`Com_IpduGroupStart(vector, Initialize)` 启动一组：Initialize 为 TRUE 时周期 I-PDU 立即发第一帧，FALSE 时在一个周期后发；`Com_IpduGroupStop` 停止一组，停止后不再发送，`Com_TriggerIPduTransmit` 返回 `COM_SERVICE_NOT_AVAILABLE`。路由拒绝（下层返回 `E_NOT_OK`）时发送请求保留，下一节拍重试，失败计数加一。
- **接收超时监控**：信号可配置超时节拍数，从第一次收到该信号开始计时，`Com_MainFunctionRx` 每节拍减一，到零调用 `Com_SignalTimeoutNotification`；配置了失效值则把值置为失效值并调用 `Com_InvalidationNotification`。再次收到该信号后重新计时。每个接收 I-PDU 可配置一个指示回调。
- **触发发送的拷贝**：`Com_TriggerTransmit` 把当前镜像拷进传输层给的缓冲区，供 CanTp/SecOC 这类由下层触发发送的路径使用。
- **配置**：`Com_Cfg.h` 是预处理器上限（I-PDU、信号、组数、最长 I-PDU），`Com_ConfigType` 由 casting 生成。`test/config/Com_Cfg.*` 是手写样板，casting 的 Com 表（由 DBC 生成）另立 issue。

主机测试 `test/test_com.c`（13 个用例）在主测试程序里，用测试自定义的 CanIf/PduR 表驱动真实的 `CanIf`、`PduR` 和主机 CAN 驱动。

## 以太网（Eth、EthIf、TcpIp、SoAd、DoIP）

驱动层是 `Eth`（`include/Eth.h`，按 AUTOSAR SWS Eth Driver）：控制器模式、链路速率与双工、MII 寄存器访问、物理地址过滤，以及按缓冲区交接的发送：上层用 `Eth_ProvideTxBuffer` 取一个发送缓冲区、填好完整帧（目的地址、源地址、EtherType、负载，不含 FCS）后交给 `Eth_Transmit`，缓冲区在驱动用 `EthIf_TxConfirmation` 确认前属于驱动。接收采用推送模型：驱动在 `EthIf_RxIndication` 里把帧交给接口层，帧在调用返回前属于驱动，接口层及其用户需要保留的内容必须拷贝；栈不提供 `Eth_Receive`。`ports/host/Eth_Host.c` 是主机参考驱动：两个控制器接在同一根线上，`Eth_Host_SetPeer` 指定谁收谁的帧，`Eth_Host_Process` 完成上线、接收指示和发送确认。

接口层是 `EthIf`（`src/bus/EthIf/EthIf.c`，按 AUTOSAR SWS Eth Interface）：它保存每个控制器的运行模式（`ETHIF_CS_DOWN`/`ETHIF_CS_ACTIVE`）和发送状态（`ETHIF_TX_OFFLINE` 时丢弃用户的帧并释放缓冲区），把上层对模式、链路、物理地址和过滤的调用转给驱动，并按 EtherType 把收到的帧交给配置里的用户（`EthIf_RxDispatch` 表；IP 帧的用户是后续的 `TcpIp`），没有用户的 EtherType 直接丢弃。`ETHIF_VLAN_SUPPORT` 打开时，每个控制器可带一个 VLAN 标识：`EthIf_ProvideTxBuffer` 为标签在缓冲区末尾留出 4 字节，`EthIf_Transmit` 把 EtherType 和负载后移、在源地址后插入 0x8100 标签；接收方向标签标识须等于本控制器的标识，接口层把标签从驱动缓冲区里就地移除后再交给用户，标识不符的帧丢弃并报 `ETHIF_E_INVALID_VLAN`。

`TcpIp`（`src/bus/TcpIp/TcpIp.c`，按 AUTOSAR SWS TcpIp）把套接字交给 `SoAd`，协议栈本身做成可插拔的引擎（`TcpIp_EngineType`，对应 SWS 里的 TCP/IP Stack adaptation 边界）：引擎拥有套接字、从 `EthIf` 取帧（引擎就是以太网配置里 IP EtherType 的用户），在 `TcpIp_MainFunction` 里上报事件，`TcpIp` 把引擎句柄映射成套接字标识再转给 `SoAd`。量产引擎接 lwIP；主机参考引擎是 `ports/host/TcpIp_Loopback.c`（内存里的套接字，事件在下一次 `TcpIp_MainFunction` 上报，测试侧用 `TcpIp_Loop_Tester*` 连接、收发和关闭）。`TcpIp` 提供的服务：`Init`、`IpConfig`（静态地址）、`GetState`、`GetLocalAddr`、`Socket`/`Bind`/`Listen`/`Connect`/`JoinMulticast`/`Send`/`SendTo`/`Close`，接收数据只推送（`SoAd_TcpIpRxIndication`），没有接收服务；发送时对端地址取自连接或最近一次收到的来源，UDP 的应答因此回到发送方。

`SoAd`（`src/bus/SoAd/SoAd.c`，按 AUTOSAR SWS SoAd）按套接字连接组配置：一组有协议、地址族、本地端口、远端地址和接收/发送确认回调；TCP 服务组持有一个监听套接字和若干条已接受的连接，每条连接是一个 `SoAd_SwConnIdType`，监听的是组内第一条，接受到的连接依次占用后面的；客户端组或 UDP 组只持有一条。用户用 `SoAd_IfTransmit`/`SoAd_TpTransmit` 在连接上发送，接收走组回调，远端地址用 `SoAd_GetRemoteAddr` 读；连接被对端或协议栈关闭时（`SoAd_TcpClosed`）调用组里的关闭回调（`SoAdConnClosed`），用户由此释放自己的连接状态。`SoAd` 不做分段，分段由调用方负责，和走 CanTp 时一样。

`DoIP`（`src/net/DoIP/DoIP.c`，ISO 13400-2:2019 的 DoIP 服务端，协议版本 0x02，模块标识 0x0031）直接消费 `SoAd` 的连接组：UDP 组处理 0x0001/0x0003 车辆识别（按 VIN 或 EID 请求）并回 0x0004 车辆声明（VIN、逻辑地址、EID、GID、进一步动作与 GID 同步状态）；TCP 监听组的每条已接受连接是一个状态机 `IDLE → INIT → REGISTERED → ALIVE_CHECK`，连接建立时启动初始不活动定时器（超时关闭套接字），路由激活成功后进入 `REGISTERED`，一般不活动超时发 0x0007 存活检查，存活检查超时关闭套接字。TCP 接收按连接重组（8 字节头 + 负载，版本与反码不符回通用否定应答 0x00 并关闭，负载超长回 0x01 并关闭）。路由激活（0x0005）只接受默认激活类型和允许表里的测试者地址，应答码按标准表 25：0x10 成功、0x00 源地址未知、0x01 套接字已满、0x02 已激活套接字上出现别的源地址、0x03 源地址已在别的套接字激活、0x06 不支持的激活类型，被拒绝时关闭套接字。诊断报文（0x0009）先发 0x000A 正确认（源、目标、应答码 0x00），再经 `PduR` 的 `PduR_DoIPStartOfReception`/`PduR_DoIPCopyRxData`/`PduR_DoIPRxIndication` 交给 `Dcm`；未激活回通用否定应答 0x05，源地址不是登记的测试者、目标地址不是本实体、报文超长、缓冲区不足分别回诊断否定应答（0x000B）0x00、0x02、0x03、0x04。`Dcm` 的应答经 `PduR_DcmTransmit` 路由到 `DoIP_Transmit`，后者用 `PduR_DoIPCopyTxData` 拉数据、在最后收到诊断报文的连接上发 0x0009，并以 `PduR_DoIPTxConfirmation` 回报。另有 0x0007/0x0008 存活检查请求与响应、0x0010/0x0011 电源模式（`Dcm` 的默认会话未就绪）、0x4001/0x4002 实体状态。测试 `test/test_doip.c` 与 `Dcm` 的测试同一个程序（服务端需要真实的诊断管理器），配置样例在 `test/config/doip`（手写，待 `casting` 生成）。

后续：按 TC8 用例组织的测试、gPTP 与以太网网络管理。
## 事件存储（Dem）

`Dem`（`src/core/Dem/Dem.c`）为配置表里的每个事件（`Dem_EventType`，一个 DTC）保存一个 ISO 14229-1 的状态字节。状态只由四件事驱动：事件报告（`Dem_SetEventStatus`，FAILED 置位失败位与 pending/confirmed，PASSED 清 testFailed）、操作周期开始（`Dem_OperationCycleStart`，忘掉上周期失败、标记本周期未测试）、清除 DTC（`Dem_ClearDTC`，0xFFFFFF 全清，否则按组匹配）、初始化（`Dem_Init` 置 0x50）。读取接口是 `Dem_GetDTCStatusAvailability`、`Dem_GetNumberOfDTCByStatusMask` 与 `Dem_GetDTCByStatusMask`，`Dcm` 的 0x19 与 0x14 直接建立在它们之上。`Dem` 不决定事件是否失败，判定在应用或 `FiM` 里；它只记录结果。持久化（NvM 里的冻结帧）在 `NvM` 之后接入。

## 存储（Fls、Fee、NvM）

`Fls`（`include/Fls.h`）只是驱动接口：扇区擦除、按页编程、读、比较，作业结果经 `Fls_GetJobResult`。芯片移植层实现它；主机参考实现在 `ports/host/Fls_Host.c`，作业在服务调用内完成，编程只清位。

`Fee`（`src/core/Fee/Fee.c`）在 Fls 之上模拟 EEPROM：区域分成等大扇区，每个扇区一个头页（标记、序列号、CRC）。一个块的一次写入是一条记录：头页（块号、长度、数据 CRC16、头 CRC8、状态字节）加按页对齐的数据，追加到活动扇区；同一块以最新记录为准，字节未变时不写。活动扇区放不下时回收：擦除下一扇区、复制所有有效记录、擦除其余扇区，序列号递增，所以磨损分散在扇区上。`Fee_Init` 扫描重建索引，断电不会丢数据：最坏情况是最后一次写未完成，该记录头校验失败而被忽略。`Fee_InvalidateBlock` 只清一个字节。Fee 的作业是同步完成的，这是与 AUTOSAR 的有意差别。

`NvM`（`src/core/NvM/NvM.c`）把块映射到同号的 Fee 块（描述符的 `NvMNvramBlockIdentifier` 必须等于它在表中的位置加一，`NvM_Init` 校验这一点）：请求入队，`NvM_MainFunction` 执行（先写后读，各一个），状态经 `NvM_GetErrorStatus` 读取，作业结束调用配置的回调。数据完整性由 Fee 记录头里的 CRC 保证，NvM 不另存 CRC。描述符可指定一个冗余 Fee 块（写两份、读有效的那份）和初值（启动后从未写过且 Fee 无数据时复制）。FBL 复用 `Fls` 直接擦写应用区。

## 密码服务（Crypto）

`Crypto`（`src/security/Crypto/Crypto.c`）分两层：服务层管密钥槽和规则，引擎管算法。服务层只认一张引擎函数表（`Crypto_EngineType`，`include/Crypto_Types.h`）：AES-128-CBC、AES-CMAC、AES-128-GCM、SHA-256 三步（Init/Update/Finish）、HMAC-SHA-256、随机数，以及引擎工作区大小。`Crypto_Init` 绑定一张表，之后每个服务都走同样的几步：已初始化、槽里有密钥、密钥长度和用途位适合这次操作、引擎提供这个算法。引擎本身由平台移植层提供（硬件 HSM、软件库），主机参考实现在 `ports/host/Crypto_Sw.c`：纯 C 的 AES-128（FIPS-197）、SHA-256（FIPS 180-4）、CBC（SP 800-38A）、CMAC（RFC 4493）、GCM（NIST SP 800-38D）、HMAC（RFC 2104/4231）和 xorshift 随机数，常量表由 `tools` 之外的脚本生成，源文件不手抄。它是正确性与接口的参照，量产平台应换成带硬件保护的引擎。

密钥模型：固定数量的密钥槽（`CRYPTO_KEY_SLOT_MAX`），每个槽保存密钥字节（最长 `CRYPTO_KEY_LENGTH_MAX`）和一条信息（是否占用、来源、用途位、长度、代数）。密钥有六个操作，名字与 `powertrain` 的 AP 侧实现相同：`Crypto_KeyImport`（导入）、`Crypto_KeyGenerate`（引擎随机数生成）、`Crypto_KeyCopy`（槽间复制，源槽须允许导出）、`Crypto_KeyExport`（导出，须允许导出）、`Crypto_KeyErase`（擦除）、`Crypto_KeyInfo`（查询）。用途位（`CRYPTO_KEY_USAGE_*`）决定密钥能做什么：加密、解密、MAC 生成、MAC 校验、导出、派生；每次操作按用途位检查，不是按算法检查，所以同一把密钥不能既做 MAC 又做加密，除非配置给了两个位。每次导入、生成、复制、擦除使槽的代数加一，代数在 `Crypto_DeInit` 后保留，上层可据此识别密钥被换过。密钥字节离开服务只有 `Crypto_KeyExport` 一条路，且擦除与退出时清零。`Crypto_KeyDerive` 是两仓共有的扩展：以 HMAC-SHA-256（主密钥，Info）的前 L 字节生成新密钥，主密钥须允许派生，派生出的密钥不得带导出位，目标槽须空闲。

算法约定：CBC 和 GCM 的输入长度按块对齐或任意，IV 长度由调用方给出；CMAC 和 HMAC 的标签可以先截断再比较，比较是恒定时间的（逐字节异或累加，不短路），不符报 `CRYPTO_E_VERIFY_FAILED`，不告诉调用方在第几个字节不同；GCM 校验 16 字节标签，附加认证数据（AAD）参与校验。SHA-256 可一次计算，也可 `Crypto_HashStart`/`Crypto_HashUpdate`/`Crypto_HashFinish` 分段计算，同一时刻只运行一个分段哈希，第二个报 `CRYPTO_E_BUSY`。所有服务同步完成，引擎工作区是一块静态缓冲区（`CRYPTO_ENGINE_CONTEXT_SIZE`），运行时不分配内存。开发错误经 `Det` 报告，模块号 `CRYPTO_MODULE_ID`（0x0026）。

两个仓库的接口约定相同，这是有意为之：`chassis` 的 CP 侧和 `powertrain` 的 AP 侧共享密钥槽模型、六个密钥操作、用途位取值、代数计数和引擎函数表，让一个应用在两边的密钥管理代码一致。差别只在返回类型（`chassis` 返回 `Std_ReturnType`，`powertrain` 按 AP 的约定）和配置形式（`chassis` 由 `casting` 生成 `Crypto_Cfg`，`powertrain` 读自己的配置）。

## 报文安全（SecOC）

`SecOC`（`src/security/SecOC/SecOC.c`）保护接口型 PDU（CAN、LIN 的单帧），位置在 `PduR` 的路由上：上层用 `SecOC_IfTransmit` 交出认证 PDU，服务加上认证信息后经 `PduR_SecOCTransmit` 交给 `CanIf`；接收方向 `PduR_CanIfRxIndication` 把受保护 PDU 交给 `SecOC_RxIndication`，校验在 `SecOC_MainFunction` 里做，通过的认证 PDU 经 `PduR_SecOCIfRxIndication` 交给路由表指定的模块（网关转发到另一条总线，或经 `Com_RxIndication` 交给信号层）。

受保护 PDU 的格式是固定的：认证 PDU、新鲜值的低 `SecOCFreshnessValueLength` 字节、AES-CMAC 的前 `SecOCAuthInfoLength` 字节。MAC 的输入是数据标识（2 字节，大端）、完整新鲜值（4 字节，大端）和认证 PDU，密钥来自 `Crypto` 的密钥槽。认证 PDU 里的数据标识不传，收发双方由配置各持一份，这样改动报文目的地的攻击者过不了 MAC。

新鲜值是每个 PDU 一个的 32 位计数。发送侧每发一帧加一，线上只带低字节。接收侧记住上一次接受的新鲜值，用它的高位和收到的低字节重建候选值：候选值不高于上一次接受值就判为重放；候选值对应的 MAC 不符就判为篡改。代价是同一个 PDU 在两次接收之间发送超过 2^(8×长度) 帧后会被拒绝，新鲜值长度要按最坏情况下的发送速率选。

缓冲区：每个接收 PDU 一个缓冲区，存 MAC 输入（数据标识、新鲜值、认证 PDU），认证信息另存；一个 PDU 同时只保留一帧待校验，校验前的第二帧丢弃。发送只用一个缓冲区，先放 MAC 输入，再把认证 PDU 前移、附加新鲜值和 MAC，交给路由器时路由器已经拷贝过数据。

与 `powertrain` 的约定：Secured I-PDU 格式、MAC 输入顺序、新鲜值的截断与重建规则在两个仓库相同，SoC 侧的以太网 SecOC（`turlamai-labs/powertrain`#34）按同样规则生成与校验，网关转发后的 PDU 重新认证。新鲜值目前只在 RAM 中，掉电后从零开始；持久化到 `NvM` 与时间同步方案（SPR100 计数方案之外的方案）是后续项。

配置由 `casting` 的 `SecOC` 模块生成：收发两张表（标识、数据标识、密钥槽、两个长度、最长报文）、表长和两个缓冲区大小。

## 入侵检测（IdsM）

`IdsM`（`src/security/IdsM/IdsM.c`）不自己观察总线，只统计栈各模块报告的事件：`CanIf` 报告 bus-off、没有接收 PDU 的帧和每一帧接收，`Dcm` 报告 0x27 密钥的比对结果，`SecOC` 报告受保护 PDU 的校验结果。配置是五张规则表（bus-off、非预期帧、限流、安全访问、SecOC），每条规则写监视的对象、一个窗口内允许的次数和窗口长度（以 `IdsM_MainFunction` 的调用次数计）。某条规则在一个窗口内达到上限时产生一个事件并重新开始窗口，所以风暴只会按上限的整数倍产生事件，不会淹没反应函数；安静的窗口清零计数器，零星的事件累积不成事件。

事件的格式固定：种类、规则序号、计数、限定值（控制器号、CAN 标识、PDU 标识或安全等级），与 `powertrain` 的 `IdsM`（`turlamai-labs/powertrain`#19）相同，SoC 与 MCU 两侧的事件由同一个记录器读取。事件交给配置里的项目反应函数，反应由项目决定（写 `Dem` 事件、停止控制器、记录日志），`IdsM` 自己不反应。传感器在 `IdsM_Init` 之前静默忽略，所以不配置规则的项目也链接同一个栈。

第一批覆盖 CAN 接口型 PDU；`Com` 的信号级限流、CanTp 的多帧 Flood 和规则阈值由 `casting` 生成是后续项。

## 诊断（Dcm）

`Dcm` 按 ISO 14229 实现 ECU 侧的 UDS 服务，分三层，各占一个源文件，上层只向下层调用：

- `Dcm_Dsl`（`src/core/Dcm/Dcm_Dsl.c`）：诊断会话层。会话状态（默认、编程、扩展）、安全等级、P2/P2* 定时、协议行（哪个接收 PDU 配哪个发送 PDU、属于哪个会话）、接收与发送缓冲区。所有跨层接口都经 `PduR`：`Dcm_StartOfReception`、`Dcm_CopyRxData`、`Dcm_TpRxIndication` 从 `CanTp` 收请求，`Dcm_CopyTxData`、`Dcm_TxConfirmation` 向 `CanTp` 交应答，发送用 `PduR_DcmTransmit`。
- `Dcm_Dsp`（`src/core/Dcm/Dcm_Dsp.c`）：服务层。一张服务表是全部服务分发逻辑：每行（`Dcm_ServiceRowType`）是一个服务标识、允许的会话位掩码（`DCM_SESSION_BIT`，会话切换时安全等级清零之外的规则都由掩码表达）、允许的安全等级位掩码（`DCM_SECURITY_BIT`）、最小请求长度、子功能抑制应答是否有效、处理函数（`Dcm_Dsp<Name>`，在 `Dcm_Services.h` 中声明，由配置绑定）。请求进来后按表查行，不在表中回 0x11（serviceNotSupported），在表中但会话或安全不够回 0x7F + 0x33（securityAccessDenied）或 0x7E（subFunctionNotSupportedInActiveSession）。处理函数只做一件事：解析参数、调用应用回调、把应答写进发送缓冲区。
- 应用回调（`Dcm_Cbk.h`，由项目实现）：读/写 DID、例程控制、安全访问的种子与密钥、会话切换通知、ECU 复位。`Dcm` 自己不实现业务逻辑，只把请求翻译成回调、把回调结果翻译成应答。

执行模型是非阻塞的：`Dcm_MainFunction` 周期运行，接收完成后在一个周期内处理请求并发出应答（P2 服务器时间内）。应用回调返回 `DCM_E_PENDING` 表示稍后应答（0x31 异步例程、读长数据的 0x22），`Dcm_MainFunction` 在 P2 到期时发 `NRC 0x78`（responsePending），直到应用调用 `Dcm_SendResponse` 或 P2* 到期；第一批服务的回调都同步完成，不走到这条路径。

缓冲区模型：每个协议行一个接收缓冲区（`DcmDslProtocolRxBufferSize`），整个 ECU 一个发送缓冲区（`DcmDslProtocolTxBufferSize`）；同一时间只处理一个请求，接收缓冲区正在使用时新的物理请求回 `DCM_E_BUSY` 并由 `CanTp` 回 OVFL，功能寻址请求不占缓冲区（只允许单帧且不发应答的服务除外）。配置表（`Dcm_ConfigType`，由 `casting` 的 `Dcm` 模式生成）：`session`（标识、P2、P2*）、`security`（等级、种子长度、取种子回调、比密钥回调）、`did`（编号、会话掩码、安全掩码、读回调；另有写会话掩码、写安全掩码与写回调，没有写回调的数据只读）、`service`（SID、会话掩码、安全掩码、最小长度、抑制位、处理函数）、`protocol-row`（接收 PDU、发送 PDU、是否功能寻址、接收缓冲区与长度）；另有安全访问错误次数上限 `DcmSecurityAttemptsMax` 与 S3 时间 `DcmS3ServerMs`。0x11 的复位在应答的发送确认之后才调用回调；0x27 错密钥计数达到上限后回 0x36；功能寻址请求只对 0x10 与 0x3E 应答，其余静默丢弃。

已实现的服务：0x10（会话控制）、0x11（ECU 复位）、0x22（按 ID 读数据）、0x27（安全访问）、0x3E（testerPresent）、0x14（清除 DTC）、0x28（通信控制）、0x2E（按 ID 写数据）、0x31（例程控制）、0x19（读 DTC：按状态掩码计数与列表两个子功能）、0x2F（IO 控制）；待做：0x19 的其余子功能、0x29（身份认证，见信息安全主线）。0x2E 与 0x2F 用数据标识的写权利（会话、安全等级）和写回调；0x28、0x31、0x2F 的动作由 `Dcm_Cbk.h` 的回调交给应用，回调直接返回否定的应答码；0x19 的三个回调（状态可用位、计数、逐条读取）与 0x14 的清除回调在测试桩里直接转给 `Dem`。FBL 用同一个 `Dcm`，按配置只启用刷写相关的服务。

## 程序更新（FBL）

FBL 是独立的应用，复用本仓的 Can、CanIf、PduR、CanTp、Fls、Crc、Dcm（只保留刷写相关的服务：0x10、0x11、0x27、0x28、0x31、0x34 到 0x37、0x3E）。以太网车型增加 DoIP 作为传输通道。刷写流程是：进入编程会话 → 安全访问 → 擦除 → 下载 → 校验 → 依赖检查 → 复位。下载由 0x34 宣布地址、长度与最大块长度，0x36 逐块写入，0x37 结束；三个服务的动作（范围检查与擦除、写入、结束）由 `Dcm_Cbk.h` 的回调交给项目，回调返回否定的应答码。每个 0x36 块带保护字段：CMAC 模式（默认 8 字节）用配置的密钥槽做 AES-CMAC，签名模式用 64 字节的 ECDSA 签名；两种方式都覆盖 SHA-256(4 字节大端地址 ‖ 块序号 ‖ 数据)，所以篡改的数据、错位的块和重放的块都会被拒绝（0x33）。块长度由最小的物理协议行接收缓冲减去头部与保护字段得出，功能寻址不参与下载。会话切换终止未完成的下载。FBL 侧的 `Fbl_Prog` 实现这三个回调：下载只能落在配置的目标槽内、从擦除块开始，经 `Fls` 擦除与写入；它还实现两个编程例程：0xFF01 编程依赖检查交给项目回调，0xFF02 存储检查对目标槽运行 `Fbl_VerifyImage`，通过后把镜像头里（被签名覆盖）的安全版本经项目回调持久化为防回滚计数，旧镜像从此既不能通过验签也不能启动；启动时的最小版本回调与刷写时的计数回调指向同一份存储（Fee 块或一次性可编程位）。身份认证（0x29）用证书而不是预共享密钥：`SecCert` 定义 160 字节的紧凑证书（96 字节头：魔数、版本、角色、序列号、有效期、P-256 公钥；其后是信任锚对头的 ECDSA 签名），ECU 不需要 X.509 解析器。流程是 0x01 验证测试者证书（信任锚在 `DcmAuthCaKeyId`，有效期用 `Dcm_Cbk_GetTime`，角色须为测试者）并把证书里的公钥导入 `DcmAuthTesterKeyId`、回答 32 字节随机挑战 → 0x03 测试者用私钥对 SHA-256("CHASPOO" ‖ 挑战) 签名，ECU 验签后授予 `DcmAuthLevel`；挑战只能用一次，0x00 取消认证降回等级 0 并擦除测试者密钥。0x27 的非对称变体（ISO 14229-1:2020 的 0x07/0x08）走同一套证书：0x07 回算法标识 0x0000（ECDSA P-256 + SHA-256）和随机挑战，0x08 一次带上证书和对 SHA-256("CHASPOO" ‖ 挑战 ‖ 证书) 的签名，证书经信任锚验证后用其公钥验签，通过即授予 DcmAuthLevel；挑战一次即废，失败按错误密钥计入 DcmSecurityAttemptsMax。

应用镜像的格式（`Fbl_Types.h`，小端）：64 字节的头 + 负载 + 64 字节的 ECDSA P-256 签名（r‖s）。头的布局是：偏移 0 魔数 `CHASIMG\0`（8 字节）、8 格式版本 u16（=1）、10 头长度 u16（=64）、12 镜像长度 u32（头 + 负载，不含签名，8 的倍数）、16 安全版本 u32（防回滚计数）、20 标志 u32（bit0 置位表示镜像完整）、24 起保留 40 字节。签名覆盖 SHA-256(头‖负载)，由 `Crypto` 的分段哈希与 `Crypto_EcdsaVerify` 计算，设备里只放验签公钥（`Fbl_ConfigType.FblVerificationKeyId` 指定的密钥槽）。

安全启动的流程：`Fbl_Init` 校验槽配置并把每个槽置为未验证 → 对每个槽调用 `Fbl_VerifyImage`：先检查头（魔数、版本、长度在槽内、完整标志、安全版本不低于配置回调给出的最小版本），再按 256 字节分块读出镜像做哈希，最后验签，结果记在槽里 → 对第一个验证通过的槽调用 `Fbl_StartApplication`，由项目的启动回调跳转到入口；全部失败则留在 FBL 等待刷写。A/B 两个槽时，第一个槽损坏，第二个槽的完整镜像仍能启动。防回滚的最小安全版本由项目回调提供（一次性可编程位或受保护的 Fee 块），本模块不规定其存储方式。

## 与 SoC 的片间链路（Bridge）

`Bridge` 把 MCU 与同一 ECU 内 SoC（跑 powertrain）之间的字节管道（共享内存、SPI、UART 或以太网）变成一条可校验的帧链路：一条帧携带一条完整的 SOME/IP 报文或一块原始数据。MCU 上的使用者有两类：作为代理的 `Dcm` 客户端（把诊断请求转发给 SoC 上的服务）和作为骨架的 `Fbl`（接收 SoC 的 `Ucm` 经链路送来的 MCU 镜像块）。

信封（两端共用，版本 1）：

| 偏移 | 长度 | 字段 |
|---|---|---|
| 0 | 4 | 起点 `B5 5A C3 3C` |
| 4 | 1 | 版本 `0x01` |
| 5 | 1 | 标志：bit0 负载带 E2E 尾部，bit1 原始数据块；其余为 0 |
| 6 | 2 | 通道：SOME/IP 服务号或原始数据通道号，大端 |
| 8 | 2 | 负载长度（1..`BRIDGE_PAYLOAD_MAX`，含 E2E 尾部），大端 |
| 10 | 2 | 序号，每帧加一，0xFFFF 回绕，大端 |
| 12 | 8 | 发送方的同步时间（纳秒），无时基为 0，大端 |
| 20 | n | 负载（SOME/IP 报文，或原始数据 + 可选 E2E 尾部） |
| 20+n | 4 | CRC32（IEEE 802.3，反射多项式 0xEDB88320，初值 0xFFFFFFFF，结果取反），覆盖版本到负载末尾，大端 |

`Crc` 模块提供的是 AUTOSAR 的 CRC32（`0x04C11DB7`，高位先行），与 SOME/IP TP 和以太网用的不是同一个变体，所以 `Bridge.c` 自带一个逐位的 IEEE 802.3 循环；powertrain 的 `Crc` 直接给出同一结果。两个仓库的单元测试用同一条“黄金帧”（通道 0x8100、负载 `123456789`、时间戳 0x0102030405060708，CRC `c9cbce8f`）锁定线上的字节。

接收方把字节放进一个环，从环头解析：帧前不是起点的字节直接丢弃；头部不合法或 CRC 不符的帧只丢掉一个字节，解析器从坏帧起点之后继续寻找，紧随其后的合法帧仍能收到。序号只用来计数（丢失和乱序），不丢弃帧：UDP 这类数据报传输本来就可能丢帧。可选的一对 E2E 钩子由项目安装（powertrain 用 Profile 1），尾部跟在负载之后、CRC 之内。

传输是两个回调：写回调发一帧，读回调由 `Bridge_MainFunction` 轮询；中断驱动的传输直接调用 `Bridge_Receive`。`ports/host/Bridge_Udp.c` 是开发主机上的参考传输：两端各绑一个 UDP 端口、向对端端口发数据报，是 powertrain 的 SoC 端在同一台主机上联调时的默认传输。路由表是 casting 生成的静态表（`Bridge_RoutesConfig`），每一项是通道号和方向。

## 确定性调度（Os）

`Os` 是本仓里时间触发的那部分操作系统：一个由系统定时器中断推进的计数器，若干调度表，表里的到期点按时钟节拍激活任务，以及任务上下文里的主函数。运行时不做任何裁决——哪个任务在第几个节拍被激活由配置（casting 生成）的调度表写死，模块只执行、计数和报告。这与 powertrain 的 `Sched`（SoC 端按绝对时间执行的静态调度表）是同一个思路在 MCU 端的落地，也是 AUTOSAR OS 调度表（SWS OS 的 Schedule Tables）的子集。

三个概念：

- **计数器**：`Os_IncrementCounter` 由系统定时器的中断调用，每调一次加一。它是全局唯一的时间轴，任务的 WCET 和迟到都以它的节拍计量。
- **调度表**：一张表有长度（节拍数）和按节拍升序排列的到期点，每个到期点写明节拍和要激活的任务。表走到长度就回到节拍零重新开始；若用 `Os_NextScheduleTable` 指定了下一张表，则在那一刻切换。`Os_StartScheduleTableSync` 让表在计数器到达一个绝对节拍时才开始，项目用同步时间基（之后的 StbM/EthTSyn）算出这个节拍，整车各节点的表就对齐了。
- **任务与主函数**：任务是配置里的普通函数；激活只是记一次待执行（每任务有上限，超出即丢失并计数），`Os_MainFunction` 在任务上下文里按优先级从高到低执行待执行的任务，同一任务先到先执行。每次执行用计数器量出占用节拍，超过任务的 WCET 计一次超时；激活到开始执行之间的延迟超过配置的限值计一次迟到。三种违规（超时、迟到、丢失）都交给配置里的一个回调，项目把它映射到 Dem 或 FiM。

模块不管栈、锁和中断本身（Osal 移植层的事），也不做时间同步（StbM 提供时间基，EthTSyn 另立模块）。

## 同步时间基（StbM）

`StbM`（`src/core/StbM/StbM.c`，按 AUTOSAR SWS StbM 的子集）在一个硬件计数器之上维持若干时间基，供应用读时间、供 `Os` 的同步启动（`Os_StartScheduleTableSync`）和之后的 EthTSyn 对齐节拍。一个时间基的时间 = 基准时间 + (当前计数 − 基准计数) × 标称增量，因此时间本身不计数，计数的是项目的硬件计数器，读写计数和设置速率校正通过 `StbM.h` 末尾的计数器端口（`StbM_CountGet`、`StbM_CountSetRateCorrection`、`StbM_CountGetRateCorrection`）完成，端口由项目的计数器驱动实现，`ports/host/StbM_Host.c` 是主机测试的参考实现（64 位纳秒计数，速率校正按 ppm 缩放并保留小数余数）。

三种时间基：

- **纯时间基（PURE）**：只按计数器走，永不同步，`StbM_GetTimeBaseStatus` 恒返回 `STBM_NEVER_SYNC`。
- **全局时间基（GLOBAL）**：由时间同步模块（EthTSyn、CAN 时间同步，或经 `Bridge` 从 SoC 传来的时间）调用 `StbM_BusSetGlobalTime` 校准。第一次同步或与主时钟的偏差超过配置的 `StbMSyncDeviationInNs` 时跳变：基准时间和基准计数重新绑定、速率校正清零、通知状态 `STBM_SYNC`；偏差在限值内时不跳时间，而是把偏差折算成计数器的速率校正（ppm，钳位在 `StbMRateCorrectionMax` 内），让时间在下一个同步周期内追平主时钟。
- **本地时间基（LOCAL）**：全局时间基加一个可设置的时区式偏移（`StbM_SetOffset`/`StbM_GetOffset`），`StbM_GetCurrentTimeRaw` 读不带偏移的时间。
- **超时监控**：每次同步用调用方给的 `timeoutInTicks`（为 0 时用配置的 `StbMSyncTimeoutInTicks`）装载定时器，`StbM_MainFunction` 每节拍减一，到零把时间基置为 `STBM_NEVER_SYNC`、速率校正清零并通知；下次同步再按跳变处理。
- **评分与状态**：每个时间基配置一个 0～15 的评分（SWS 的 time base rating），`StbM_GetTimeBaseRating`/`StbM_GetTimeBaseStatus` 供应用挑选时间基。
- **差异**：`StbM_GetCurrentTimeDiff` 不依赖时间基，直接算两个时间值之差（有符号 64 位纳秒）。
- **配置**：`StbM_ConfigType` 列出时间基表，`StbM_Cfg.h` 是预处理器上限（`STBM_TIME_BASE_MAX`）。`StbM_Init` 逐条检查：标识等于下标、增量不为零、初始纳秒小于一秒、全局时间基的速率校正上限为正；不合法报告 `STBM_E_INIT_FAILED` 并保持未初始化。`test/config/StbM_Cfg.*` 是手写样板，casting 的 StbM 表另立。

主机测试 `test/test_stbm.c`（10 个用例）在主测试程序里，用两个主机计数器覆盖三个时间基。


## 网络管理（CanNm）

`CanNm`（`src/bus/CanNm/CanNm.c`，按 AUTOSAR SWS NM 的 CanNm 子集）协调一条 CAN 总线上各节点的唤醒与休眠：需要总线的节点周期发送 NM 报文（控制位向量 CBV、源节点标识、可选的用户数据）宣告自己，所有节点监听别人的 NM 报文。NM 报文经 `PduR` 走 `CanIf`（`PduR_CanNmTransmit`，接收与确认分别回到 `CanNm_RxIndication`、`CanNm_TxConfirmation`）。

每个通道（一条总线）一台状态机，定时器都以 `CanNm_MainFunction` 的调用次数计：

- **BUS_SLEEP**：总线休眠，通信模式为总线休眠。`CanNm_NetworkRequest`（请求通信）或 `CanNm_PassiveStartUp`（被动唤醒，像加入一个已在运行的网络）进入 REPEAT_MESSAGE，上层收到网络启动通知（`CanNmNetworkStartIndication`）；`NetworkRequest` 还按配置先发若干个 `CanNmImmediateNmTransmissions`、间隔 `CanNmImmediateNmCycleTime` 的立即 NM 报文。
- **REPEAT_MESSAGE**：持续 `CanNmRepeatMessageTime`，报文周期 `CanNmMsgCycleTime`，CBV 带“重复报文请求”位；时间到进入 NETWORK_MESSAGE 并通知 `CanNmNetworkMode`。
- **NETWORK_MESSAGE**：总线清醒。被请求的节点继续按周期发 NM 报文（CBV 不再带请求位）；`CanNm_NetworkRelease` 后节点不再发报文，但留在本状态监听。收到 NM 报文或自己的 NM 报文被确认都会重启 NM 超时（`CanNmTimeoutTime`）。收到带“重复报文请求”位的报文（或调用 `CanNm_RepeatMessageRequest`）回到 REPEAT_MESSAGE，用于新节点加入时让所有节点重新宣告。
- **WAIT_BUS_SLEEP**：NM 超时到期（总线上再没有 NM 报文，`Det` 报告 `CANNM_E_NETWORK_TIMEOUT`）进入；等待 `CanNmWaitBusSleepTime`，期间收到的 NM 报文重启等待时间（总线还醒着就继续等）；被请求的节点在此状态收到报文则直接回到 REPEAT_MESSAGE。时间到进入 BUS_SLEEP 并通知 `CanNmBusSleepMode`。

服务：`CanNm_GetState` 读状态与通信模式；`CanNm_SetUserData`/`CanNm_GetUserData` 读写随 NM 报文走的用户数据（0～6 字节，按通道配置）；`CanNm_GetNodeIdentifier`/`CanNm_GetLocalNodeIdentifier` 读最近收到的与本节点的源节点标识；`CanNm_GetPduData` 读当前要发的 NM 报文，`CanNm_Transmit` 把它拷进路由给的缓冲区。总线休眠时收到 NM 报文报告 `CANNM_E_NET_START_IND`，由上层决定是否唤醒。

配置：`CanNm_ConfigType` 列出通道表，`CanNm_Cfg.h` 是预处理器上限与开发错误开关。`CanNm_Init` 逐条检查：通道标识等于下标、用户数据长度不超过 6、四个定时器都不为零、有立即报文时立即周期不为零；不合法报告 `CANNM_E_INIT_FAILED` 并保持未初始化。`test/config/CanNm_Cfg.*` 是手写样板，casting 的 CanNm 表另立。本模块是纯 NM 协议，不做 ComM 式的通道用户计数，上层直接调用请求与释放。

主机测试 `test/test_cannm.c`（16 个用例）在主测试程序里，用测试自定义的 CanIf/PduR 表驱动真实的 `CanIf`、`PduR` 和主机 CAN 驱动。


## 看门狗管理（WdgM）

`WdgM`（`src/core/WdgM/WdgM.c`，按 AUTOSAR SWS WdgM 的子集）监控软件是否按预期的节奏运行，并把结果交给看门狗：`WdgM_MainFunction` 每个节拍调用一次，正常时触发看门狗（端口 `WdgM_WdgTrigger`），否则停止触发，控制器被外部或内部看门狗复位。

被监控的对象是**被监控实体（SE）**，每个 SE 配置：标识、是否启用存活监控、每个参考周期期望的存活指示数、最小/最大余量、参考周期（以节拍计）、检查点个数。任务在固定的位置调用 `WdgM_CheckpointReached(seId, checkpointId)` 报告存活；管理器按参考周期统计指示数，落在 [期望 − 最小余量, 期望 + 最大余量] 之外即为 INCORRECT，落在之内为 CORRECT；关闭了存活监控的 SE 永远 CORRECT。

全局状态与截止时间：

- 每个参考周期结束时评估所有 SE：全部 CORRECT → 全局状态 OK，截止时间恢复为 `WdgMSupervisionDeadlineInitial`；任一 INCORRECT → 全局状态 FAILED，截止时间减去该 SE 的参考周期。
- 截止时间以节拍计，每节拍减一；降到零 → 全局状态 EXPIRED，调用配置的 `WdgMExpiredNotification`，随后不再触发看门狗（复位 imminent）。
- 关闭了存活监控的 SE 用 `WdgM_UpdateDeadline(seId)` 显式确认：调用把截止时间恢复为初值，这类 SE 不参与周期评估。

模式（`WdgM_SetMode`，`WdgM_GetMode` 读回；设置时调用端口 `WdgM_WdgSetMode`，端口拒绝则保持原模式并返回 E_NOT_OK）：

- **RESET**：正常监控，按上述规则触发。
- **SUSPEND**：只触发不监控（刷写、长时间初始化），检查点被接受但不计数。
- **OFF**：什么都不做，不触发。

切换到 RESET 或 SUSPEND 时监控重新开始：计数器清零，全局状态置 OK，截止时间恢复初值。当前模式已是目标模式报告 `WDGM_E_MODE_ALREADY_SET`。

服务：`WdgM_GetGlobalState` 读全局状态（OK/FAILED/EXPIRED）；`WdgM_DeInit` 把看门狗切到 OFF 并置为未初始化。开发错误：`WDGM_E_UNINIT`、`WDGM_E_PARAM_SE`、`WDGM_E_PARAM_CHECKPOINT`、`WDGM_E_PARAM_POINTER`、`WDGM_E_PARAM_MODE`、`WDGM_E_MODE_ALREADY_SET`、`WDGM_E_INIT_FAILED`。`WdgM_Init` 检查配置（SE 标识等于下标、参考周期不为零、最小余量不超过期望、最小余量不超过最大余量、检查点数不为零、截止时间初值不为零、实体数非零且不超过上限、初始模式在枚举内），不合法报告 `WDGM_E_INIT_FAILED` 并保持未初始化。看门狗本身（触发、模式）由项目的驱动实现，`ports/host/WdgM_Host.c` 是主机参考实现；`test/config/WdgM_Cfg.*` 是手写样板，casting 的 WdgM 表另立。本模块不做外部看门狗窗口与 WdgIf 的拆分：两个端口函数已覆盖。

主机测试 `test/test_wdgm.c`（12 个用例）：两个 SE——应用任务期望每 10 节拍 100 个检查点（余量 20/30），手工确认的 SE 关闭存活监控；覆盖存活监控边界、FAILED/EXPIRED 与截止时间递减、恢复、SUSPEND/OFF、端口拒绝模式、配置检查与 DeInit。

## 功能抑制（FiM）

`FiM`（`src/core/FiM/FiM.c`，按 AUTOSAR SWS FiM 的子集）让功能在故障时停止运行：每个**功能**配置标识和若干条到 Dem 事件的链接，每条链接带一个**抑制掩码**（`Dem_Types.h` 的事件状态位）。`FiM_MainFunction` 逐个功能读链接事件的 `Dem_GetEventStatus`，任一事件的状态位与掩码有交集 → 功能 INHIBITED，否则 RELEASED；状态变化时调用配置的 `FiMNotification(functionId, state)`（可为 NULL）。应用在运行功能前用 `FiM_GetFunctionInhibitionStatus` 查询。读不到事件状态（Dem 未初始化）视为 INHIBITED——安全侧——并报告 `FIM_E_EVENT_STATUS`。

状态只在主函数里更新；`FiM_Init` 后各功能为 RELEASED，直到第一次主函数。`FiM_Init` 要求 Dem 已初始化：它用 Dem 的应答验证每条链接的事件存在，并检查标识等于下标、事件数不为零、事件表非空、掩码不为零、功能数非零且不超过上限；不合法报告 `FIM_E_INIT_FAILED` 并保持未初始化。`FiM_DeInit` 后报告 `FIM_E_UNINIT`。`test/config/FiM_Cfg.*` 是手写样板，casting 的 FiM 表另立。本模块不做 FiM 的预配置抑制（`FiM_InhibitFunction`）：目前只支持由事件状态决定的抑制。

主机测试 `test/test_fim.c`（8 个用例）用真实的 `Dem` 与 `test/config/Dem_Cfg.h` 的三个事件：牵引力控制看开路传感器的 testFailed/pending，舒适功能看欠压的 testFailedThisOperationCycle，高边输出看短路的 confirmed；覆盖一次通知、状态位匹配、事件读不到、参数与配置检查、DeInit。

## 车载以太网时间同步（EthTSyn）

`EthTSyn`（`src/net/EthTSyn/EthTSyn.c`，按 AUTOSAR SWS EthTSyn 的子集、报文格式按 IEEE 802.1AS）把车载以太网上的主时钟送到 `StbM`：每个**时间域**绑定一个以太网控制器、一个 PTP 域号、本节点的时钟标识与端口号和一个 `StbM` 的全局时间基。PTP 报文（EtherType 0x88F7）经 `EthIf` 按 EtherType 分发到 `EthTSyn_RxIndication`；Pdelay 请求由 `EthIf_ProvideTxBuffer`/`EthIf_Transmit` 发出，目的地址为 PTP 对端组播 01-80-C2-00-00-02。

报文头 34 字节：类型、次版本（必须为 0）、长度、域号、标志、修正字段（8 字节纳秒）、源端口标识（时钟标识 8 + 端口号 2）、序号。域号不是本域的报文直接忽略。

**时间同步**：收到 Sync（类型 0x00）时，一步法直接取报文里的原点时间；两步法（标志位 0x02）只记下修正字段、序号和源端口标识，等 Follow_Up（0x08）带来精确原点时间——序号或源与所记 Sync 不一致的 Follow_Up 被丢弃，所记的 Sync 也一并作废（下一对重新同步）。同步时间 = 原点时间 + Sync 修正 + Follow_Up 修正 + 链路延迟，交给 `StbM_BusSetGlobalTime(时间基, 时间, 序号, 同步超时)`；状态由 WAIT_FOR_SYNC 变为 SYNC。

**链路延迟（Pdelay）**：主函数每 `EthTSynPdelayIntervalInTicks` 节拍发一个 Pdelay_Req（0x02），发送后从发送时间戳端口取出发送时间 t1（取不到报告 `ETHTSYN_E_TIMESTAMP`，不等应答）；对端回答 Pdelay_Resp（0x03，带请求方端口标识与对端接收时间 t2）和 Pdelay_Resp_Follow_Up（0x0A，带对端发送时间 t3）。收到 Resp 时从接收时间戳端口取本端接收时间 t4，端口标识不是本节点的不计。链路延迟 = ((t2 − t1) + (t3 − t4)) / 2。等待超过 `EthTSynPdelayTimeoutInTicks` 节拍则放弃本次测量、沿用上一次的延迟，迟到的应答被忽略。间隔为 0 的时间域不测量延迟，同步时不加延迟。

两个时间戳端口 `EthTSyn_TimestampGetRx`/`EthTSyn_TimestampGetTx` 由项目从以太网驱动的时间戳实现，`ports/host/EthTSyn_Host.c` 是主机参考实现。

`EthTSyn_Init` 要求 `EthIf` 与 `StbM` 已初始化，检查：控制器号等于下标、`StbM_GetTimeBaseStatus` 认得时间基、测量间隔非零时超时非零、时间域数非零且不超过上限；不合法报告 `ETHTSYN_E_INIT_FAILED` 并保持未初始化。开发错误：`ETHTSYN_E_UNINIT`、`ETHTSYN_E_PARAM_CTRL`、`ETHTSYN_E_PARAM_POINTER`、`ETHTSYN_E_INVALID_PDU`（帧短于报文头或报文体）、`ETHTSYN_E_TX_FAILED`、`ETHTSYN_E_TIMESTAMP`。`test/config/EthTSyn_Cfg.*` 是手写样板，casting 的 EthTSyn 表另立。本模块只做从时钟（接收 Sync）与请求方侧的 Pdelay，不做主时钟、BMCA、相邻速率比与 TLV。

主机测试 `test/test_ethtsyn.c`（10 个用例）在真实的 `EthIf`、主机以太网驱动和真实 `StbM` 上运行，测试模拟主时钟的 Sync/Follow_Up 与对端的 Pdelay 应答，覆盖一步/两步同步与修正字段、外域与外主、延迟测量与超时、缺失时间戳、非法帧与配置检查。

## 配置工具

`casting` 读取一份文本形式的 ECU 配置，校验后生成每个模块的 `<Module>_Cfg.h` 和 `<Module>_Cfg.c`。配置的参数名、类型和取值范围由本仓各模块头文件中的说明约定，`casting` 的模式定义与之对应。两个仓库版本对应关系记录在各自的 CHANGELOG 里。

## 可读性规则

这套栈存在的理由之一是商业 AUTOSAR 代码难以手写、难以审阅。所以可读性不是锦上添花，而是和正确性同级的验收条件：

- 每个模块的核心逻辑放进一个主文件，接收、发送这类相对独立的部分按需拆文件，任何一个文件控制在几百行内，读的人不用滚动半天找上下文。
- 状态机用显式的状态枚举和一张 `switch` 表达，不把状态藏进标志位的组合里；每个状态在头文件里有一行说明它等的什么、计的哪个时。
- 数据只在相邻两层之间传递一次：接收时从帧拷到上层缓冲区，发送时从上层拷到帧，模块自己不缓存整条报文。
- 时间统一换算成主函数周期数，所有超时都是“计到零”一个模式。
- `casting` 生成的配置代码必须像手写的一样可读：每个字段后面带说明注释，用有名字的常量而不是裸数字，每个 N-SDU、每个通道是一段独立的结构体字面量。生成物的样子以 `test/config/CanTp_Cfg.c` 为样板。
- 配置里只放真正会影响行为的参数。协议上必须有、但对行为没有选择余地的量（例如连续帧之间的最小间隔 N_Cs）由实现保证，不进配置。

## 参考与重写

所有模块只依据公开标准（ISO 15765-2、ISO 13400、AUTOSAR SWS 等）实现。其他实现——版权人自己的早期代码、芯片厂商、商业 AUTOSAR 供应商、开源项目——只用来在边界情况下做行为对照（功能寻址的多帧怎么处理、STmin 保留值怎么解释、流控等待溢出几次算失败等），看各方做法，取最合理的，然后按本仓的设计重新写。不复制、不改写、不“照着重写”。

## 关键技术选择

| 问题 | 选择 | 理由 |
| --- | --- | --- |
| 操作系统 | 本仓提供 `Osal` 适配层，对接 AUTOSAR OS、FreeRTOS 或裸机调度循环 | 模块只依赖任务、互斥、定时器几个原语，重写 OS 没有收益 |
| TCP/IP 引擎 | lwIP | TCP 的重传、拥塞控制、窗口管理重写代价与风险过高；lwIP 成熟、可静态分配内存、许可宽松 |
| TcpIp 模块 | 本仓按 AUTOSAR SWS TcpIp 自己实现，把 lwIP 包起来 | 接口稳定且薄，自己写可以保证可读性和与 SoAd 的配合 |
| 诊断 | Dcm 同时提供服务端（ECU 侧 UDS）和客户端（测试、刷写工具、网关转发） | 客户端是刷写和测试链路的基础 |
| 以太网测试 | 按 OPEN Alliance TC8 的用例组织 `EthIf`、`TcpIp` 的主机单元测试 | 行业通用的验收口径，可直接对照 |

## 仓库划分

FBL 与协议栈放同一个仓库，源码在 `src/boot/`。FBL 本身是独立的应用，但它复用 Can、CanIf、PduR、CanTp、Fls、Crc、Dcm 的刷写子集；分开仓库会让这些模块的接口改动在两处同步，收益不足以抵消成本。

## 验证平台

第一块验证硬件是手头的激光雷达控制器（TI AM261x 加 FPGA）：CAN 和以太网可以在真实总线上跑通；LIN 在这块板上没有收发器，先用主机仿真和 CAN/LIN 分析仪验证，再找带 LIN 的板子做实机验证。

## 质量目标

- MISRA C:2012 零偏离。
- 单元测试达到语句覆盖和分支覆盖 100%，核心算法达到修正条件判定覆盖（MC/DC）。
- 每个模块有需求条目、设计说明和测试记录，可按 ISO 26262 的要求整理成安全档案。
