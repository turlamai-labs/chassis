# Changelog

本文件记录版本级的变更，格式参照 Keep a Changelog。

## [Unreleased]

### Added

- `EthTSyn`（AUTOSAR SWS EthTSyn 的子集，报文按 IEEE 802.1AS，`src/net/EthTSyn`）：车载以太网时间同步——Sync/Follow_Up（一步与两步法、修正字段、序号与源一致性）经链路延迟校正后用 `StbM_BusSetGlobalTime` 同步全局时间基；Pdelay_Req/Resp/Resp_Follow_Up 测链路延迟（((t2 − t1) + (t3 − t4)) / 2），超时沿用上次延迟；发送与接收时间戳端口由项目实现，`ports/host/EthTSyn_Host.c` 是主机参考实现；PTP 报文经 `EthIf` 按 EtherType 0x88F7 分发，测试配置的 `EthIf_Cfg` 加入该分发项。主机测试 `test/test_ethtsyn.c`（10 个用例，真实 `EthIf`、主机以太网驱动与 `StbM`），配置样例 `test/config/EthTSyn_Cfg.*` 手写（casting 的 EthTSyn 表另立）。Closes #44。

- `WdgM`（AUTOSAR SWS WdgM 的子集，`src/core/WdgM`）：看门狗管理——被监控实体按参考周期统计存活指示并与期望及余量比较，全局状态 OK/FAILED/EXPIRED，失败的周期缩短截止时间、正确的周期恢复，截止时间为零时通知并停止触发；RESET/SUSPEND/OFF 模式（SUSPEND 只触发不监控，OFF 不触发），关闭存活监控的 SE 用 `WdgM_UpdateDeadline` 显式确认；看门狗经端口 `WdgM_WdgTrigger`/`WdgM_WdgSetMode` 由项目实现，`ports/host/WdgM_Host.c` 是主机参考实现。主机测试 `test/test_wdgm.c`（12 个用例），配置样例 `test/config/WdgM_Cfg.*` 手写（casting 的 WdgM 表另立）。

- `FiM`（AUTOSAR SWS FiM 的子集，`src/core/FiM`）：功能抑制——功能到 Dem 事件的链接与状态位抑制掩码，`FiM_MainFunction` 用 `Dem_GetEventStatus` 评估并通知状态变化，读不到状态时安全侧抑制；初始化要求 Dem 已初始化并验证事件存在。主机测试 `test/test_fim.c`（8 个用例），用真实的 `Dem`，配置样例 `test/config/FiM_Cfg.*` 手写（casting 的 FiM 表另立）。Closes #42。

- `CanNm`（AUTOSAR SWS NM 的 CanNm 子集，`src/bus/CanNm`）：CAN 网络管理——BUS_SLEEP / REPEAT_MESSAGE / NETWORK_MESSAGE / WAIT_BUS_SLEEP 状态机，`CanNm_NetworkRequest` 发立即 NM 报文、`CanNm_PassiveStartUp` 被动唤醒、`CanNm_NetworkRelease` 释放后等待 NM 超时，等待总线休眠期间收到的报文延长等待，重复报文请求（CBV 位与 `CanNm_RepeatMessageRequest`）重新宣告；用户数据、节点标识、状态读取与拷贝服务；NM 报文经 `PduR` 走 `CanIf`，`PduR` 新增 `cannm-tx` 源、`cannm` 目标与 `PduR_CanNmTransmit`。主机测试 `test/test_cannm.c`（16 个用例），配置样例 `test/config/CanNm_Cfg.*` 手写（casting 的 CanNm 表另立）。Closes #40。

- `StbM`（AUTOSAR SWS StbM 的子集，`src/core/StbM`）：在一个计数器之上维持纯、全局、本地三种时间基，时间 = 基准时间 + (当前计数 − 基准计数) × 标称增量；`StbM_BusSetGlobalTime` 第一次或偏差超限时跳变、限内偏差折算成计数器的速率校正（ppm，钳位），同步超时后置回 `STBM_NEVER_SYNC` 并通知；偏移、差异、评分与状态服务；计数器端口由项目实现，`ports/host/StbM_Host.c` 是主机参考实现。主机测试 `test/test_stbm.c`（10 个用例），配置样例 `test/config/StbM_Cfg.*` 手写（casting 的 StbM 表另立）。Closes #38。

- `Com`（AUTOSAR SWS Com，`src/bus/Com`）：信号按 DBC 编号打包/解包（小端 LSB 起始、大端 MSB 起始的锯齿编号，跨字节、短位宽符号扩展、FLOAT32/64），更新位，传输属性（TRIGGERED / TRIGGERED_WITHOUT_REPETITION / TRIGGERED_ON_CHANGE / PENDING / NONE），发送模式 NONE/PERIODIC/DIRECT/MIXED 与重复次数、重复周期、最小延迟，`Com_IpduGroupStart/Stop`，接收超时监控与失效值通知，`Com_TriggerTransmit` 拷贝服务；下层拒绝时保留发送请求。`PduR` 新增 `com-tx` 源、`com` 目标与 `PduR_ComTransmit`。主机测试 `test/test_com.c`（13 个用例），配置样例 `test/config/Com_Cfg.*` 手写（casting 的 Com 表另立）。Closes #36。
- `Os`：确定性调度——由系统定时器中断推进的计数器、调度表（长度 + 按节拍升序的到期点）、到期点激活任务、主函数按优先级执行待执行的激活；WCET 超时、迟到、丢失三类时序违规计数并交给配置的回调；`Os_NextScheduleTable` 在周期末切换表，`Os_StartScheduleTableSync` 在绝对节拍同步启动；开发错误经 Det 报告。`test/config/Os_Cfg.*` 为样板配置，主机测试 `test/test_os.c`（11 个用例）。Closes #33。
- `DoIP`（ISO 13400-2:2019 服务端，`src/net/DoIP`）：UDP 车辆识别与声明、TCP 连接状态机（初始不活动、一般不活动、存活检查）、按连接重组与通用否定应答、路由激活（标准表 25 的应答码，拒绝时关闭套接字）、诊断报文先发正确认再经 `PduR` 交给 `Dcm`、`Dcm` 的应答经 `PduR_DcmTransmit` 由 `DoIP_Transmit` 在连接上发回、电源模式与实体状态。`PduR` 新增 `doip-rx`/`doip-tx` 源与 `doip` 目标及 `PduR_DoIP*` 路由函数；`SoAd` 连接组新增关闭回调 `SoAdConnClosed`。主机测试 `test/test_doip.c` 与 `Dcm` 测试同一程序，配置样例在 `test/config/doip`（手写，待 `casting` 生成）。
- `EthIf`（AUTOSAR SWS Eth Interface）：控制器模式与发送状态、链路和物理地址服务、带 VLAN 标签插入（发送）与就地剥离（接收）的发送缓冲区、按 EtherType 向配置的用户分发接收帧、发送确认回调；主机测试 `test/test_ethif.c`，配置样例在 `test/config/ethif`（手写，待 `casting` 生成）。
- `TcpIp`（AUTOSAR SWS TcpIp）：套接字抽象，协议栈做成可插拔引擎（`TcpIp_EngineType`，对应 SWS 的 TCP/IP Stack adaptation 边界），引擎事件在 `TcpIp_MainFunction` 上报并转给 `SoAd`；服务 `Init`、`IpConfig`、`GetState`、`GetLocalAddr`、`Socket`、`Bind`、`Listen`、`Connect`、`JoinMulticast`、`Send`、`SendTo`、`Close`，接收只推送；`ports/host/TcpIp_Loopback.c` 是主机参考引擎，测试侧用 `TcpIp_Loop_Tester*` 连接、收发和关闭。
- `SoAd`（AUTOSAR SWS SoAd）：套接字连接组（TCP 监听组持一个监听套接字和若干已接受连接，客户端组与 UDP 组一条），`SoAd_IfTransmit`、`SoAd_TpTransmit`、`SoAd_Connect`、`SoAd_Close`、`SoAd_GetRemoteAddr`，接收和发送确认走组回调，UDP 应答回到发送方；主机测试 `test/test_tcpip.c`，配置样例在 `test/config/tcpip`（手写，待 `casting` 生成）。
- `Bridge`：MCU 与同一 ECU 内 SoC 之间的片间链路。统一信封（起点 `B5 5A C3 3C`、版本、标志、通道、长度、序号、同步时间戳、CRC32 IEEE 802.3），整条 SOME/IP 报文或原始数据块作为负载；静态路由表；接收环按字节重新同步，坏帧只丢一个字节；序号只计数不丢帧；可选 E2E 钩子；七类计数。`ports/host/Bridge_Udp.c` 为开发主机上的 UDP 参考传输。与 powertrain 的 `Bridge`（#54）共用信封和 `Bridge_Types.h`，两仓以同一条黄金帧验证。Closes #23

- `Dcm` `0x27` 非对称变体（ISO 14229-1:2020）：0x07 `requestProofOfOwnership` 回算法标识和随机挑战，0x08 `proofOfOwnershipZero` 携带 `SecCert` 证书和对 SHA-256(`CHASPOO` || 挑战 || 证书) 的 ECDSA 签名，证书经信任锚验证后用其公钥验签，通过即授予 `DcmAuthLevel`。挑战一次即废，失败按错误密钥计入 `DcmSecurityAttemptsMax`，支持抑制正响应；`DcmAuthLevel` 为 0 时回 0x12。

### Changed

- 仓库迁到 `turlamai-labs` 组织并公开（Apache-2.0），文档与 CI 里的仓库地址同步更新；CI 检出另一仓库时优先用 `CROSS_REPO_READ_TOKEN`，没有则用工作流自带的令牌（两个仓库均已公开）。
- `EthTSyn` 的以太网类型在 8 位内截断，消除 MSVC 的截断警告 C4310（在该编译器下为错误）。
- 许可改为 Apache-2.0：`LICENSE` 为许可全文，文件头的版权行改为许可声明，README 的许可说明同步修改。
- `Bridge` 的标志掩码在 32 位内取反后再截断，消除 MSVC 的截断警告 C4310；`Bridge` 的主机 UDP 传输及其测试改为只在 POSIX 主机上构建（MSVC 没有 `poll`），Windows 主机测试跳过这组用例。
- `test_cantp.c` 的块大小用例、`test_bridge.c` 的最大长度用例、`test_fbl.c` 的镜像烧写改为只读取缓冲区内的字节，消除 ASan 报告的三处越界读；主机测试在 gcc + ASan/UBSan 下全部通过。Closes #26。
- 主机测试的整套配置（`Can`、`CanIf`、`CanTp`、`PduR`、`Dcm`、`Dem`、`Fls`、`Fee`、`NvM`、`Crypto`、`SecOC`、`IdsM`）改为 `casting` 由 `test/config/chassis-test.rkt` 生成的输出，不再手写；`dcm.rkt`、`dem.rkt` 并入这一个文件。配置点名的 RAM 块、任务回调和反应回调改由 `test/stubs/NvM_Test_Cbk.[ch]`、`test/stubs/IdsM_Test_Cbk.h` 声明，`test_mem.c`、`test_idsm.c` 改用生成的名字（`IDSM_BUS_OFF_RULE_STORM` 等）。`tools/joint-build.rkt` 改为重新生成、与入库文件逐一比对、再用生成结果构建和测试；CI 新增 `joint-build` 作业（需要 `casting` 的只读令牌 `CROSS_REPO_READ_TOKEN`）。
- `Dem` 清状态位时在字节宽度内取反（`DEM_WITHOUT`），消除 MSVC 的截断警告 C4310。
- MSVC 下主机测试定义 `_CRT_SECURE_NO_WARNINGS`。
- 主机测试的 `Dcm_Cfg.c`、`Dcm_Cfg.h` 改为 `casting`（0.6.2）由 `test/config/dcm.rkt` 生成的输出，不再手写（该文件现已并入 `chassis-test.rkt`）。

### Added

- `Dcm` 身份认证（0x29）：0x01 验证测试者证书并回答随机挑战，0x03 验证对挑战的签名后授予 `DcmAuthLevel`，0x00 取消认证；挑战只能用一次，证明失败累计到 `DcmSecurityAttemptsMax` 后锁定。配置 `DcmAuthCaKeyId`、`DcmAuthTesterKeyId`、`DcmAuthLevel` 由 `casting` 0.14.0 生成，时间来自新回调 `Dcm_Cbk_GetTime`。
- `SecCert`（`src/security/SecCert`）：160 字节的紧凑证书（96 字节头 + 信任锚的 ECDSA 签名），`SecCert_Verify` 检查格式、有效期与签名并返回公钥，`SecCert_BuildHeader` 与 `SecCert_Sign` 供工具签发。主机测试在 `test_crypto.c`。
### Added


- `Fbl_Prog`（`src/boot/Fbl/Fbl_Prog.c`）：FBL 的编程侧，实现 `Dcm_Cbk.h` 的三个下载回调（下载只落在目标槽内、从擦除块开始，经 `Fls` 擦除与写入，块必须紧跟已写字节，退出要求宣布的字节全部写完）和两个编程例程：0xFF01 编程依赖检查交给项目回调，0xFF02 存储检查对目标槽运行 `Fbl_VerifyImage` 并应答 1 字节结果，通过后把镜像的安全版本经项目回调持久化为防回滚计数。`Fbl_GetSlotRange`、`Fbl_GetSecurityVersion` 新增。主机测试 `test_fbl.c`。
### Added


- `Dcm` 安全下载（0x34 请求下载、0x36 传输数据、0x37 请求传输退出）：范围检查与擦除、写入、结束三个动作由 `Dcm_Cbk.h` 的回调交给项目；每个 0x36 块带保护字段，配置 `DcmDownloadProtection` 选 `NONE`、`CMAC`（长度 1..16，默认 8）或 `SIGNATURE`（64 字节 ECDSA），保护对象是 SHA-256(4 字节大端地址 ‖ 块序号 ‖ 数据)，校验失败回 0x33 且不写入；最大块长度由最小的物理协议行接收缓冲算出；会话切换终止下载。主机测试 `test_dcm.c` 含“签名下载后 `Fbl_VerifyImage` 通过”的端到端用例。配置项由 `casting` 0.13.0 生成。
- `FBL` 引导加载程序（`src/boot/Fbl`）：应用镜像 = 64 字节头 + 负载 + 64 字节 ECDSA P-256 签名（r‖s），签名覆盖 SHA-256(头‖负载)；`Fbl_Init` 校验槽配置，`Fbl_VerifyImage` 先查头（魔数、格式版本、长度在槽内、完整标志、安全版本不低于项目回调给出的最小版本）再分块哈希并经 `Crypto_EcdsaVerify` 验签，结果记在槽里（`Fbl_GetImageState`、`Fbl_GetVerifyResult`），`Fbl_StartApplication` 只启动验证通过的槽，第一个槽损坏时回退到第二个槽。镜像格式见 `docs/architecture.md`。主机测试 `test_fbl.c`。
- `Crypto` 的 ECDSA P-256（`Crypto_EcdsaSign`、`Crypto_EcdsaVerify`，SID 0x13/0x14）：私钥 32 字节、公钥 64 字节（x‖y）、签名 64 字节（r‖s），用途位 `CRYPTO_KEY_USAGE_SIGNATURE_GENERATE`/`CRYPTO_KEY_USAGE_SIGNATURE_VERIFY`，验签失败报告 `CRYPTO_E_VERIFY_FAILED`。主机参考引擎 `ports/host/Crypto_Sw_P256.c`（Montgomery 域乘法、Jacobian 坐标、Fermat 求逆、nonce 取自 `Crypto_Sw_Random`），按 RFC 6979 A.2.5 的向量测试。
- `IdsM` 入侵检测管理器（`src/security/IdsM`）：五张规则表（控制器 bus-off、非预期帧、接收 PDU 限流、0x27 密钥失败、SecOC 校验失败），每条规则写一个窗口内允许的次数和窗口长度（以 `IdsM_MainFunction` 计）；达到上限产生一个事件并重新开始窗口，安静的窗口清零。事件格式（种类、规则、计数、限定值）与 `powertrain` 的 `IdsM` 相同，交给配置里的项目反应函数，`IdsM_GetLastEvent` 读取最近一次事件。`CanIf`（bus-off、无接收 PDU 的帧、每帧接收）、`Dcm`（0x27 密钥比对）、`SecOC`（校验结果）已接入传感器；未初始化时传感器静默忽略。主机测试 `test_idsm.c`。
- `Crypto` 密码服务（`src/security/Crypto`）：服务层管密钥槽与规则，算法由可替换的引擎函数表提供（AES-128-CBC/CMAC/GCM、SHA-256 一次与分段、HMAC-SHA-256、随机数）；密钥槽的六个操作（导入、生成、复制、导出、擦除、查询）、用途位、恒定时间的截断标签比较、`Crypto_KeyDerive`（HMAC-SHA-256 派生）、代数计数；开发错误经 `Det` 报告。接口与 `powertrain` 的 AP 侧约定相同。主机参考引擎 `ports/host/Crypto_Sw.c`（纯 C，按 FIPS-197、FIPS 180-4、SP 800-38A、RFC 4493、RFC 4231、NIST GCM 向量测试），常量表由 `tools/crypto-tables.rkt` 重算核对并进入 CI。主机测试 `test_crypto.c`。


- 存储链：`Fls` 驱动接口（读、写、比较、擦除、取消，作业结果）与主机参考实现 `Fls_Host.c`；`Fee`（扇区头、记录头含数据 CRC16、追加写、同值不写、满扇区回收、断电后扫描重建索引、失效与立即擦除）；`NvM`（每块一写一读的队列、`NvM_MainFunction`、冗余 Fee 块、初值、只读块、取消、失效、作业回调、开发错误）。主机测试 `test_mem.c`。

- 主机测试的 `Dem_Cfg.c`、`Dem_Cfg.h` 是 `casting`（0.8.0）由 `test/config/dem.rkt` 生成的输出，不再手写。
- `Dem` 事件管理器：每个配置事件一个 ISO 14229-1 状态字节，事件报告（`Dem_SetEventStatus`）、操作周期（`Dem_OperationCycleStart`）、清除 DTC（`Dem_ClearDTC`，支持按组）、状态查询（可用位、按掩码计数、按掩码逐条读取）、`Dem_Init`/`Dem_DeInit`；开发错误按 `DEM_DEV_ERROR_DETECT` 报告。`Dcm` 的 0x19 与 0x14 由 `Dem` 提供数据，测试桩不再自备 DTC 表。

- `Dcm` 服务端第二批服务：0x28 通信控制、0x2E 按 ID 写数据、0x31 例程控制、0x19 读 DTC（按状态掩码计数与列表）、0x2F IO 控制；数据标识增加写会话掩码、写安全掩码与写回调（`Dcm_DidRowType`），新回调在 `Dcm_Cbk.h`。
- `Dcm` 服务端第一批服务：0x10 会话控制、0x11 ECU 复位、0x22 按 ID 读数据、0x27 安全访问、0x3E testerPresent、0x14 清除 DTC；`Dcm_Dsl`（会话、安全等级、S3、缓冲区、经 `PduR` 的收发）与 `Dcm_Dsp`（服务表分发、会话与安全位掩码、功能寻址过滤、子功能抑制）分层；应用回调在 `Dcm_Cbk.h`，处理函数在 `Dcm_Services.h` 由配置绑定。
- 主机测试 `test_dcm.c`：请求以 CAN 帧注入主机驱动，经 CanIf、PduR、CanTp 到 `Dcm`，应答从主机驱动读回；独立的测试程序 `chassis_dcm_test`（与 `Dcm_Stub` 不能同在一个程序里）。`tools/joint-build.rkt` 在 `PATH` 里找 `racket`，找不到再用启动 Racket 的可执行文件。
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