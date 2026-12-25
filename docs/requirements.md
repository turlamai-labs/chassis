# Requirements

需求条目按模块编号：`SRS_<Module>_<五位序号>`。代码里的 `@srs` 引用这里的编号。

| 编号 | 需求 | 验证方式 |
| --- | --- | --- |
| SRS_Crc_00001 | 栈提供 CRC-8（SAE J1850）、CRC-16（CCITT-FALSE）和 CRC-32（BZIP2）计算 | 测试 `test_crc.c` |
| SRS_Crc_00002 | CRC-8 可分段计算，分段结果与一次计算一致 | `crc8_continuation_equals_single_pass` |
| SRS_Crc_00003 | CRC-16 可分段计算，分段结果与一次计算一致 | `crc16_continuation_equals_single_pass` |
| SRS_Crc_00004 | CRC-32 可分段计算，分段结果与一次计算一致 | `crc32_continuation_equals_single_pass` |
| SRS_Det_00001 | 栈提供开发错误记录，保存最近一次错误 | `test_det.c` |
| SRS_Det_00002 | 模块通过 `Det_ReportError` 报告开发错误 | `report_stores_all_fields` |
| SRS_Det_00003 | 可读取最近一次开发错误；未报告过时记录无效 | `clear_marks_record_invalid` |
| SRS_Det_00004 | 可清除记录 | `clear_marks_record_invalid` |
| SRS_Can_00001 | `Can` 驱动接口：`Can_Init` 按配置初始化全部控制器（初始化后为停止状态），`Can_DeInit` 使驱动回到未初始化状态并停止全部控制器；`ports/host/Can_Host.c` 是按本接口写的主机参考驱动 | `test_canif.c`、`test_cantp.c` 经主机驱动运行 |
| SRS_Can_00002 | 控制器模式：`Can_SetControllerMode` 只允许停止→启动、停止→睡眠、任一→停止三种切换，其余报告 `CAN_E_TRANSITION`；`Can_GetControllerMode` 读回当前模式 | `stopped_controller_refuses_frame`、`sleep_is_requested_through_stopped` |
| SRS_Can_00003 | 控制器状态：`Can_GetControllerErrorState`、`Can_GetControllerTxErrorCounter`、`Can_GetControllerRxErrorCounter` 返回驱动记录的错误状态和收发错误计数 | `error_state_is_forwarded_to_state_manager` |
| SRS_Can_00004 | 波特率：`Can_SetBaudrate` 只在控制器停止时切换位时间，`Can_GetBaudrate` 读回当前波特率 | 主机驱动按配置记录，台架阶段验证 |
| SRS_Can_00005 | 发送：`Can_Write` 按硬件发送句柄把帧复制进所属控制器的发送队列，队列满返回 `CAN_BUSY`；`Can_MainFunction_ProcessEndNotification` 交给硬件已发出的帧 | `started_controller_takes_frame_with_configured_handle`、`busy_driver_refuses_frame_without_error` |
| SRS_CanIf_00001 | `CanIf_Init` 按配置初始化接口，配置的控制器数与 `CANIF_CONTROLLER_COUNT` 不符时报告 `CANIF_E_INIT_FAILED` 并保留原配置 | `configuration_with_wrong_controller_count_is_refused` |
| SRS_CanIf_00002 | 模式：`CanIf_SetControllerMode` 跟踪控制器模式，睡眠只能经停止状态离开；`CanIf_GetControllerMode` 读回；驱动报告模式变化时 `CanIf_ControllerModeIndication` 更新模式并通知 `CanSm` | `mode_indication_is_forwarded_and_kept`、`sleep_is_requested_through_stopped`、`invalid_mode_and_controller_report_errors` |
| SRS_CanIf_00003 | 控制器状态：`CanIf_GetControllerErrorState`、`CanIf_GetControllerTxErrorCounter`、`CanIf_GetControllerRxErrorCounter` 转发驱动读到的值 | `error_state_is_forwarded_to_state_manager` |
| SRS_CanIf_00004 | 发送：`CanIf_Transmit` 按发送 PDU 的配置找到控制器、发送句柄和 CAN 标识符，控制器已启动时交给 `Can_Write`，否则返回 `E_NOT_OK`；`CanIf_TxConfirmation` 把确认经 `PduR` 交给上层 | `started_controller_takes_frame_with_configured_handle`、`stopped_controller_refuses_frame`、`confirmations_are_forwarded_to_router` |
| SRS_CanIf_00005 | 接收：`CanIf_RxIndication` 按控制器、接收句柄和带掩码的 CAN 标识符查找接收 PDU，找到后经 `PduR` 交给上层，找不到报告 `CANIF_E_INVALID_RXPDUID` | `received_request_frame_reaches_upper_layer`、`received_frame_without_route_is_dropped_with_error`、`frame_on_wrong_handle_is_dropped` |
| SRS_CanIf_00006 | 总线关闭与错误状态：`CanIf_ControllerBusOff` 把控制器置为停止状态并通知 `CanSm_ControllerBusOff`；`CanIf_ControllerErrorStateNotification` 把错误状态通知 `CanSm` | `bus_off_stops_controller_and_informs_state_manager`、`bus_off_of_unknown_controller_reports_error` |
| SRS_PduR_00001 | `PduR_Init` 接收一张以（来源模块、源 PDU 标识）为键的路由表，键重复或配置为空时报告开发错误并保留原表 | `table_with_duplicate_key_is_refused`、`null_configuration_is_refused` |
| SRS_PduR_00002 | `PduR_DcmTransmit` 把诊断管理器要发送的 PDU 按路由交给目的模块（当前为 `CanTp_Transmit`），无路由时报告 `PDUR_E_INVALID_ID` | `answer_of_the_manager_reaches_the_bus`、`transmit_without_route_reports_error` |
| SRS_PduR_00003 | CAN 接口侧：`PduR_CanIfRxIndication`、`PduR_CanIfTxConfirmation` 把 CAN 接口的接收指示和发送确认按路由转给目的模块 | `request_frame_is_routed_to_transport_layer`、`functional_request_uses_its_own_route`、`indication_without_route_reports_error` |
| SRS_PduR_00004 | 接收的 N-SDU：`PduR_CanTpStartOfReception`、`PduR_CanTpCopyRxData`、`PduR_CanTpRxIndication` 向 `Dcm` 申请缓冲区、分块拷贝并报告接收结束 | `request_frame_is_routed_to_transport_layer`、`test_cantp.c` 全部接收用例 |
| SRS_PduR_00005 | 发送的 N-SDU：`PduR_CanTpCopyTxData` 从 `Dcm` 拉取发送数据，`PduR_CanTpTxConfirmation` 向 `Dcm` 报告发送结果 | `answer_of_the_manager_reaches_the_bus`、`test_cantp.c` 全部发送用例 |
| SRS_Dcm_00001 | `Dcm_Init` 按配置初始化会话（默认会话、安全等级 0）、协议行与缓冲区；未初始化时所有服务报告 `DCM_E_UNINIT` | `service_before_init_reports_uninit` |
| SRS_Dcm_00002 | 接收：`Dcm_StartOfReception` 为请求提供接收缓冲区，缓冲区占用时返回 `BUFREQ_E_BUSY`；`Dcm_CopyRxData` 拷贝数据，`Dcm_TpRxIndication` 在接收成功后把请求交给服务层处理 | `buffer_busy_during_reception`、`request_is_processed_after_reception` |
| SRS_Dcm_00003 | 发送：`Dcm_MainFunction` 在 P2 时间内把应答经 `PduR_DcmTransmit` 发出，`Dcm_CopyTxData` 提供数据，`Dcm_TxConfirmation` 释放发送缓冲区；无路由时报告 `DCM_E_TX_FAILED` 并释放缓冲区 | `answer_is_sent_within_p2`、`confirmation_releases_tx_buffer` |
| SRS_Dcm_00004 | 服务表：请求的 SID 不在表中回 0x11，在表中但当前会话不允许回 0x7F + 0x7E，安全等级不够回 0x7F + 0x33，长度错误回 0x13 | `unknown_service_is_rejected`、`service_in_wrong_session_is_rejected`、`service_without_security_is_rejected`、`wrong_length_is_rejected` |
| SRS_Dcm_00005 | 0x10 会话控制：切换默认、编程、扩展三种会话，非法子功能回 0x12；切换后安全等级回到 0，P2/P2* 按新会话配置；编程会话切换通知应用回调 | `diagnostic_session_control_switches_sessions` |
| SRS_Dcm_00006 | 0x11 ECU 复位：非默认会话下经应用回调复位，复位前先发肯定应答；非法子功能回 0x12 | `ecu_reset_calls_callback_after_answer` |
| SRS_Dcm_00007 | 0x27 安全访问：请求种子、校验密钥，密钥正确后升到配置的安全等级；连续错误计数超过配置次数后锁定（回 0x36），会话切换或复位清除计数 | `security_access_unlocks_level`、`wrong_key_is_rejected` |
| SRS_Dcm_00008 | 0x22 读数据：按 DID 表查编号，找到后调用读回调；不在表中回 0x31，会话或安全不够回 0x33 | `read_data_by_id_calls_callback`、`unknown_did_is_rejected` |
| SRS_Dcm_00009 | 0x3E testerPresent：子功能为 0 时应答，为 0x80 时不应答（抑制肯定应答）；保持当前会话 | `tester_present_with_suppressed_answer` |
| SRS_Dcm_00010 | 0x14 清除 DTC：清除 `Dem` 的 DTC 状态，非法组回 0x31 | `clear_diagnostic_information_calls_dem` |
| SRS_Dcm_00011 | 应答路由：功能寻址收到的请求只对会话控制和 testerPresent 应答，其余服务不应答；应答走协议行配置的发送 PDU | `functional_request_answers_only_session_control` |
| SRS_Dcm_00012 | 开发错误按 `DCM_DEV_ERROR_DETECT` 报告：未初始化、无效标识、空指针、配置不符 | `invalid_id_reports_development_error` |
| SRS_Dcm_00013 | 0x34 请求下载：只支持子功能 0 与未压缩、未加密的数据格式，地址与长度各 1/2/4 字节；经应用回调（范围检查与擦除）通过后应答最大块长度，该长度等于最小物理协议行接收缓冲减 2 再减保护字段；数据格式不支持回 0x31，长度不符回 0x13，回调拒绝回 0x33 | `request_download_rejects_what_it_can_not_do`、`download_blocks_follow_the_sequence` |
| SRS_Dcm_00014 | 0x36 传输数据：块序号从 1 起递增、0xFF 后回 0；无下载回 0x24，序号错回 0x73，空块或超最大块回 0x13，超过宣布长度回 0x31；数据经应用回调写入 | `download_blocks_follow_the_sequence`、`download_refuses_a_block_with_a_wrong_mac_and_tolerates_a_retry` |
| SRS_Dcm_00015 | 0x37 请求传输退出：只接受正好 2 字节的请求；回调决定结果，成功后下载结束；无下载回 0x24 | `transfer_exit_requires_every_announced_byte` |
| SRS_Dcm_00016 | 下载按块保护：每个 0x36 块带 CMAC（长度 1..16，取密钥槽做 AES-CMAC，比较前 N 字节）或 ECDSA 签名（64 字节，验签密钥槽），保护对象是 SHA-256(4 字节大端地址 ‖ 块序号 ‖ 数据)；校验失败回 0x33，数据不写入 | `download_refuses_a_block_with_a_wrong_mac_and_tolerates_a_retry`、`signature_protected_download_verifies_every_block`、`download_writes_a_signed_image_that_secure_boot_accepts` |
| SRS_Dcm_00017 | 下载状态：`Dcm_Init` 校验保护参数（保护方式、CMAC 长度、有保护时密钥槽非零、物理接收缓冲够放头部与保护字段），不合法报告 `DCM_E_INIT_FAILED`；会话切换终止下载 | `download_protection_is_checked_at_init`、`session_change_aborts_the_download` |
| SRS_Dcm_00018 | 0x29 身份认证 0x01：请求的证书必须正好是一个 `SecCert` 证书、算法指示为 0；证书经信任锚验签、在有效期内（时间来自 `Dcm_Cbk_GetTime`）、角色为测试者后，把证书里的公钥导入 `DcmAuthTesterKeyId`，生成 32 字节随机挑战，应答算法指示、挑战长度与挑战；长度错回 0x13，算法不支持回 0x31，证书不符或过期回 0x31，无时间、导入或随机数失败回 0x22 | `authentication_grants_the_level_with_a_certificate_and_a_proof`、`authentication_rejects_a_certificate_that_does_not_fit` |
| SRS_Dcm_00019 | 0x29 身份认证 0x03：证明是对 SHA-256("CHASPOO" ‖ 挑战) 的 64 字节 ECDSA 签名，用导入的公钥验签，通过后授予 `DcmAuthLevel`；挑战只能用一次，无论成败都关闭；证明错回 0x33，累计达到 `DcmSecurityAttemptsMax` 后回 0x36；无挑战回 0x24 | `authentication_challenge_is_single_use`、`authentication_locks_after_too_many_bad_proofs` |
| SRS_Dcm_00020 | 0x29 其他子功能：0x00 取消认证把安全等级降回 0 并清除挑战与测试者密钥（抑制位可抑制应答）；0x02、0x04 及以上回 0x12；会话切换关闭挑战；`Dcm_Init` 校验开启 0x29 时信任锚槽与测试者槽非零且不同，否则报告 `DCM_E_INIT_FAILED` | `de_authentication_drops_the_level_and_the_challenge`、`authentication_rejects_unknown_sub_functions`、`authentication_checks_its_configuration_at_init` |
| SRS_Dem_00001 | `Dem_Init` 按配置的事件表初始化状态字节，每个事件初始化为“本操作周期未测试、上次清除后未测试”（0x50）；未初始化时所有服务报告 `DEM_E_UNINIT`；`Dem_DeInit` 回到未初始化状态 | `init_marks_every_event_untested`、`services_before_init_report_uninit` |
| SRS_Dem_00002 | 事件报告：FAILED 置位 testFailed、testFailedThisOperationCycle、pendingDTC、confirmedDTC、testFailedSinceLastClear 并清两个未测试位；PASSED 清 testFailed 和两个未测试位 | `failed_report_sets_failure_bits`、`passed_report_clears_test_failed`、`passed_report_of_healthy_event_clears_untested_bits` |
| SRS_Dem_00003 | 操作周期：周期开始时清 testFailedThisOperationCycle 并重新置位 testNotCompletedThisOperationCycle，其余位保持 | `operation_cycle_clears_cycle_bits` |
| SRS_Dem_00004 | 清除 DTC：`Dem_ClearDTC(0xFFFFFF)` 清全部事件的状态字节；否则按组（高两字节相等且组掩码命中）清除，无匹配回 `E_NOT_OK` | `clear_all_clears_every_event`、`clear_by_group_clears_matching_events_only`、`clear_without_match_fails`、`unknown_event_is_rejected`、`null_pointer_is_rejected`、`unknown_operation_cycle_is_rejected` |
| SRS_Dem_00005 | 状态查询：`Dem_GetDTCStatusAvailability` 返回支持的位（失败位与未测试位），`Dem_GetNumberOfDTCByStatusMask` 与 `Dem_GetDTCByStatusMask` 按状态掩码计数和按序号读取；掩码 0 匹配全部事件 | `availability_reports_kept_bits`、`count_by_status_mask_counts_matching_events`、`read_by_status_mask_walks_matching_events` |
| SRS_Fls_00001 | `Fls_Write` 只能清位：写到的字节与原来按位与；写后回读，内容与请求不符时作业结果 `MEMIF_JOB_FAILED` | `fls_programming_clears_bits_only` |
| SRS_Fls_00002 | `Fls_Erase` 把与地址区间重叠的整个扇区复位为 0xFF；范围越界、长度为 0 或超过最大写长度回 `E_NOT_OK` | `fls_erase_resets_whole_sectors`、`fls_rejects_ranges_outside_the_area` |
| SRS_Fee_00001 | `Fee_Init` 扫描所有扇区，按扇区头序列号找活动扇区，从最旧到最新遍历记录重建索引；没有任何扇区头时格式化：第一扇区为活动扇区，其余擦除 | `fee_init_formats_an_erased_region`、`fee_index_is_rebuilt_after_restart` |
| SRS_Fee_00002 | `Fee_Write` 把记录（头页 + 数据，按页对齐）追加到活动扇区；同一块以最新记录为准；字节与已有记录相同时不写 | `fee_write_then_read_returns_the_bytes`、`fee_newest_record_wins`、`fee_same_bytes_are_not_written_again` |
| SRS_Fee_00003 | 活动扇区放不下记录时回收：擦除下一扇区、写递增序列号、把索引里所有有效记录复制过去、其余扇区擦除，新扇区成为活动扇区 | `fee_full_sector_moves_the_live_blocks` |
| SRS_Fee_00004 | `Fee_Read` 校验记录头里的数据 CRC，不符或块无有效记录时作业结果 `MEMIF_BLOCK_INCONSISTENT`；`Fee_InvalidateBlock` 清记录状态字节，`Fee_EraseImmediateBlock` 只清索引 | `fee_corrupted_data_is_reported`、`fee_invalidate_makes_the_block_inconsistent` |
| SRS_NvM_00001 | `NvM_WriteBlock`/`NvM_ReadBlock` 入队并置 `NVM_REQ_PENDING`，`NvM_MainFunction` 先执行一个写再执行一个读；写入 RAM 块或给定缓冲，读出到 RAM 块或给定缓冲 | `nvm_write_then_read_through_the_ram_blocks`、`nvm_write_uses_the_ram_block_when_no_buffer_is_given` |
| SRS_NvM_00002 | 描述符配置了冗余 Fee 块时写两份，读时主副本不一致就读冗余副本 | `nvm_redundant_block_covers_a_corrupted_copy` |
| SRS_NvM_00003 | 启动后从未写过的块读到不一致数据时，有初值就复制初值并报 `NVM_REQ_OK`；没有初值报 `NVM_REQ_INTEGRITY_FAILED`；只读块拒绝写 | `nvm_initial_values_at_the_first_start`、`nvm_read_only_block_refuses_writes` |
| SRS_NvM_00004 | `NvM_CancelJobs` 清空队列并置 `NVM_REQ_CANCELED`；`NvM_InvalidateNvBlock` 使主、冗余两个 Fee 块失效；未初始化时所有服务报告 `NVM_E_UNINIT`；作业结束时调用配置的回调 | `nvm_cancel_jobs_and_invalidate`、`nvm_services_before_init_report_uninit` |
| SRS_Crypto_00001 | `Crypto_Init` 绑定引擎并清空全部密钥槽；未初始化时所有服务报告 `CRYPTO_E_UNINIT`；引擎工作区大于 `CRYPTO_ENGINE_CONTEXT_SIZE` 报告 `CRYPTO_E_NOT_SUPPORTED` | `init_rejects_a_missing_or_oversized_engine`、`services_before_init_report_uninit` |
| SRS_Crypto_00002 | 密钥槽：导入（长度 1..`CRYPTO_KEY_LENGTH_MAX`、用途位非零、槽空闲）、生成（引擎随机数）、复制（源槽须有 `CRYPTO_KEY_USAGE_EXPORT` 位）、导出（须有 `CRYPTO_KEY_USAGE_EXPORT` 位）、擦除、查询；每次导入、复制、生成或擦除使该槽的代数加一，代数在 `Crypto_DeInit` 后保留 | `key_import_enforces_slot_and_length_rules`、`key_copy_and_export_rules`、`key_erase_frees_slot_and_counts_generations`、`random_and_generated_keys` |
| SRS_Crypto_00003 | 对称操作按用途位检查密钥：加解密用 `CRYPTO_KEY_USAGE_ENCRYPT`/`CRYPTO_KEY_USAGE_DECRYPT`，MAC 生成与校验分别用 `CRYPTO_KEY_USAGE_MAC_GENERATE`/`CRYPTO_KEY_USAGE_MAC_VERIFY`；密钥长度不符或用途位缺失报告 `CRYPTO_E_KEY_NOT_ALLOWED` | `operations_check_slot_presence_and_usage` |
| SRS_Crypto_00004 | AES-128-CBC（SP 800-38A）、AES-CMAC（RFC 4493）、AES-128-GCM（NIST GCM 测试向量，含附加认证数据）、SHA-256（FIPS 180-4）、HMAC-SHA-256（RFC 4231）结果与公开测试向量一致；SHA-256 可分三段计算 | `aes_cbc_matches_sp800_38a`、`cmac_generate_and_verify_with_truncated_tag`、`gcm_round_trip_with_aad_and_bad_tag`、`sha256_single_and_multi_part`、`hmac_matches_rfc4231_case2` |
| SRS_Crypto_00005 | CMAC 与 HMAC 可按 1..全长截断：生成时写出前 `TagLength` 字节，校验时只比较这些字节，比较为恒定时间；不符报告 `CRYPTO_E_VERIFY_FAILED`；GCM 解密校验 16 字节标签 | `cmac_generate_and_verify_with_truncated_tag`、`gcm_round_trip_with_aad_and_bad_tag` |
| SRS_Crypto_00006 | 同一时刻只运行一个分段哈希：`Crypto_HashStart` 二次调用、哈希进行中的 `Crypto_Sha256`、未开始时的 `Crypto_HashUpdate`/`Crypto_HashFinish` 报告 `CRYPTO_E_BUSY` | `sha256_single_and_multi_part` |
| SRS_Crypto_00007 | `Crypto_KeyDerive` 以 HMAC-SHA-256（主密钥，Info）的前 L 字节派生新密钥：主密钥须有 `CRYPTO_KEY_USAGE_DERIVE` 位，派生密钥不得带 `CRYPTO_KEY_USAGE_EXPORT` 位，目标槽须空闲，结果只取决于主密钥与 Info | `key_derive_is_deterministic_and_bound_to_the_master` |
| SRS_Crypto_00008 | 引擎缺少某个算法时对应服务报告 `CRYPTO_E_NOT_SUPPORTED`，引擎返回失败报告 `CRYPTO_E_ENGINE_FAILED` | `engine_without_an_algorithm_reports_not_supported` |
| SRS_Crypto_00009 | ECDSA P-256：`Crypto_EcdsaSign` 以私钥（须有 `CRYPTO_KEY_USAGE_SIGNATURE_GENERATE` 位）对 32 字节摘要签名，`Crypto_EcdsaVerify` 以公钥（须有 `CRYPTO_KEY_USAGE_SIGNATURE_VERIFY` 位）校验，签名为 r‖s 各 32 字节；摘要按 FIPS 186-4 取左 256 位；参考引擎接受 RFC 6979 A.2.5 的签名，签名后校验通过，改动摘要或签名任一位校验失败并报告 `CRYPTO_E_VERIFY_FAILED`；私钥长度不是 32 字节、公钥长度不是 64 字节或公钥不在曲线上时服务失败 | `ecdsa_verify_accepts_the_rfc6979_vector_and_rejects_changes`、`ecdsa_sign_and_verify_round_trip` |
| SRS_SecCert_00001 | `SecCert_Verify` 校验证书格式（魔数 `CHASCERT`、版本 1、头长 96、保留标志为 0）、有效期（含两端）与信任锚对 SHA-256(头) 的 ECDSA 签名，全部通过才返回证书里的公钥；空指针、过期、任一字节改动、用非信任锚的槽验签都拒绝 | `certificate_round_trip`、`certificate_outside_its_window_is_rejected`、`changed_certificate_is_rejected`、`certificate_of_another_anchor_or_role_is_recognised` |
| SRS_SecCert_00002 | `SecCert_BuildHeader` 与 `SecCert_Sign` 供工具和测试签发证书：角色（测试者 1、下级 CA 2）、序列号、有效期与公钥写入固定头，签名写在头后；`SecCert_GetRole` 读角色，调用方决定接受哪种角色 | `certificate_round_trip`、`certificate_of_another_anchor_or_role_is_recognised` |
| SRS_SecOC_00001 | `SecOC_Init` 检查配置（新鲜值长度 1..4、认证信息长度为 4..16 的偶数、收发表无重复标识、缓冲区容纳最长报文），不合法报告 `SECOC_E_INIT_FAILED` 并保持未初始化；初始化把发送计数清零、接收状态置为未校验 | `configuration_rules_are_checked_at_init` |
| SRS_SecOC_00002 | 发送：`SecOC_IfTransmit` 在认证 PDU 后附加新鲜值的低字节和截断的 AES-CMAC；MAC 的输入是数据标识、完整新鲜值和认证 PDU；每个 PDU 的计数在每次发送后加一；报文超过配置长度报告 `SECOC_E_INVALID_LENGTH`，密钥服务失败报告 `SECOC_E_CRYPTO_FAILURE`；受保护 PDU 经 `PduR_SecOCTransmit` 交给总线接口 | `transmit_builds_the_secured_pdu` |
| SRS_SecOC_00003 | 接收：`SecOC_RxIndication` 只把收到的受保护 PDU 拷贝进该 PDU 的缓冲区（每个 PDU 一个，第二个未校验的报文丢弃），长度不足或超长直接判为失败；`SecOC_MainFunction` 重建完整新鲜值并校验 | `receive_verifies_and_forwards_the_authentic_pdu`、`second_frame_before_the_verification_is_dropped`、`malformed_frames_fail_without_a_verification` |
| SRS_SecOC_00004 | 校验：接收方以上一次接受的新鲜值为基准重建完整值，低于或等于上一次接受值的报文、被篡改的报文、用其他密钥保护的报文都判为失败并丢弃；认证信息恒定时间比较；通过校验的认证 PDU 经 `PduR_SecOCIfRxIndication` 交给路由表指定的模块 | `replay_tamper_and_other_key_are_rejected` |
| SRS_SecOC_00005 | `SecOC_VerificationStatus` 返回某个接收 PDU 的最近一次校验结果（未校验、成功、失败）；未初始化、空指针、未知标识报告开发错误 | `services_report_development_errors` |
| SRS_PduR_00006 | `PduR_SecOCTransmit` 与 `PduR_SecOCIfRxIndication` 按（来源、标识）路由受保护 PDU 与认证 PDU；CAN 接口的接收指示与发送确认按路由交给 `SecOC_RxIndication`、`SecOC_TxConfirmation` | `test_secoc.c` |
| SRS_PduR_00007 | `PduR_ComTransmit` 按（来源、标识）路由信号层的 I-PDU 到 `CanIf`、`CanTp` 或 `SecOC`；CAN 接口的接收指示与发送确认、`SecOC` 的认证 PDU 可按路由交给 `Com_RxIndication`、`Com_TxConfirmation`；`PduR_CanNmTransmit` 路由网络管理的 NM 报文到 `CanIf`，接收指示与发送确认可交给 `CanNm_RxIndication`、`CanNm_TxConfirmation` | `test_com.c`、`test_cannm.c` |
| SRS_Com_00001 | `Com_Init` 检查配置（I-PDU 数、信号数、组数不超过 `Com_Cfg.h` 的上限；发送 I-PDU 的组号、长度、周期合法；每个信号完整落在它的 I-PDU 内、位宽不超过类型宽度、浮点位宽等于类型宽度、更新位在 I-PDU 内），不合法报告 `COM_E_PARAM` 并保持未初始化；初始化把每个信号置为初值并按初值生成每个发送镜像 | `init_packs_the_initial_values`、`services_report_their_development_errors` |
| SRS_Com_00002 | 打包：小端信号从起始位（LSB 编号）向上按位写入，可跨字节；大端信号从起始位（MSB 编号）按 DBC 的锯齿编号写入，最高值位在起始位；接收解包按同一规则读回 | `little_endian_signals_are_packed_bit_by_bit`、`big_endian_signals_are_packed_like_the_dbc`、`received_signals_are_unpacked_and_the_indication_is_called` |
| SRS_Com_00003 | 带符号信号位宽短于类型宽度时，接收侧按信号最高位符号扩展 | `received_signals_are_unpacked_and_the_indication_is_called` |
| SRS_Com_00004 | 更新位：发送侧值被写过即置位、随发送清除；接收侧只采纳更新位为 1 的信号 | `update_bit_is_set_until_the_next_transmission`、`received_signals_are_unpacked_and_the_indication_is_called` |
| SRS_Com_00005 | 发送模式：PERIODIC 按周期发送，`Com_IpduGroupStart` 的 Initialize 为 TRUE 时立即发第一帧、FALSE 时一个周期后发；DIRECT 只在触发时发送并按重复次数、重复周期和最小延迟重复；`Com_IpduGroupStop` 后不再发送，触发返回 `COM_SERVICE_NOT_AVAILABLE` | `periodic_ipdu_sends_every_period_after_the_group_starts`、`group_stop_ends_the_periodic_transmission`、`direct_ipdu_sends_on_trigger_and_repeats_after_the_minimum_delay` |
| SRS_Com_00006 | 传输属性：TRIGGERED 与 TRIGGERED_ON_CHANGE（值变化时）启动直接发送并带重复，TRIGGERED_WITHOUT_REPETITION 只发一次，PENDING 不启动发送；组未启动时只更新值 | `trigger_without_repetition_sends_once`、`pending_signal_does_not_start_a_transmission` |
| SRS_Com_00007 | 发送经 `PduR_ComTransmit`；下层拒绝时保留发送请求、下一节拍重试，每个 I-PDU 的成功与失败计数加一 | `refused_transmission_is_counted_not_reported` |
| SRS_Com_00008 | 超时监控：接收信号可配置超时节拍，从第一次接收起计时，`Com_MainFunctionRx` 到零调用 `Com_SignalTimeoutNotification`，配置了失效值则置值并调用 `Com_InvalidationNotification`；再次接收重新计时 | `timeout_sets_the_invalidation_value_and_notifies` |
| SRS_Com_00009 | `Com_TriggerTransmit` 把 I-PDU 的当前镜像拷进调用方的缓冲区，缓冲区短于 I-PDU 报告 `COM_E_PARAM_POINTER`；接收 I-PDU 的指示回调在信号更新后调用 | `init_packs_the_initial_values`、`services_report_their_development_errors`、`received_signals_are_unpacked_and_the_indication_is_called` |
| SRS_Com_00010 | 开发错误：未初始化报告 `COM_E_UNINIT`，信号号或 I-PDU 标识越界报告 `COM_E_PARAM`，空指针或缓冲区过短报告 `COM_E_PARAM_POINTER`；对发送信号调用 `Com_ReceiveSignal`（或反之）返回 `COM_SERVICE_NOT_AVAILABLE` | `services_report_their_development_errors`、`little_endian_signals_are_packed_bit_by_bit` |
| SRS_IdsM_00001 | `IdsM_Init` 检查配置（五张表的计数与状态数组一致、每条规则的上限和窗口不为零、同一张表里没有重复的对象），不合法报告 `IDSM_E_INIT_FAILED` 并保持未初始化；初始化清零全部计数器 | `configuration_rules_are_checked_at_init` |
| SRS_IdsM_00002 | 总线：`CanIf` 在控制器 bus-off 后调用 `IdsM_BusOffNotification`，在收到没有接收 PDU 的帧时调用 `IdsM_UnexpectedFrame`；事件的限定值分别是控制器号和 CAN 标识 | `bus_off_storm_raises_an_event_per_limit`、`unexpected_frames_carry_the_identifier` |
| SRS_IdsM_00003 | 限流：`CanIf` 每收到一帧调用 `IdsM_RxIndication`，监视该接收 PDU 的规则计数，事件的限定值是接收 PDU 标识 | `frames_of_a_pdu_raise_a_rate_event` |
| SRS_IdsM_00004 | 诊断滥用：`Dcm` 在比对 0x27 的密钥后调用 `IdsM_SecurityAccess`，只有被拒绝的密钥计数，事件的限定值是安全等级 | `rejected_keys_raise_an_event_and_accepted_keys_do_not_count` |
| SRS_IdsM_00005 | 报文安全：`SecOC` 在每次校验后调用 `IdsM_SecOCResult`，只有校验失败的报文计数，事件的限定值是 SecOC 接收 PDU 标识 | `rejected_secured_pdus_raise_an_event` |
| SRS_IdsM_00006 | 窗口：每条规则在窗口内允许 `IdsMMaxCount` 次事件，达到上限时产生一个事件并重新开始一个窗口；`IdsM_MainFunction` 每调用一次窗口前进一格，安静的窗口清零计数器；未初始化时传感器静默忽略，`IdsM_MainFunction` 报告 `IDSM_E_UNINIT` | `bus_off_storm_raises_an_event_per_limit`、`sensors_are_ignored_before_init` |
| SRS_IdsM_00007 | 事件格式与 `powertrain` 的 `IdsM` 相同：种类、规则序号、计数、限定值；事件交给配置里的项目反应函数，并由 `IdsM_GetLastEvent` 读取最近一次事件；没有事件、未初始化、空指针返回 `E_NOT_OK` 并报告相应的开发错误 | `services_report_development_errors` |
| SRS_Fbl_00001 | `Fbl_Init` 检查配置（槽数 1..`FBL_SLOT_COUNT`、槽大小非零、入口在槽内、槽互不重叠、验签密钥号非零、两个回调非空），不合法报告 `FBL_E_INIT_FAILED` 并保持未初始化；初始化把每个槽置为未验证 | `init_rejects_impossible_configurations` |
| SRS_Fbl_00002 | `Fbl_VerifyImage` 按 256 字节分块读出镜像头、负载与签名，对头和负载做 SHA-256 后用配置的密钥验签，结果和状态记在槽里；重复调用以最后一次为准；`Fbl_GetImageState` 与 `Fbl_GetVerifyResult` 返回该槽最近一次的结果 | `valid_image_is_verified_and_started`、`changed_payload_byte_is_rejected`、`changed_header_field_is_rejected`、`erased_slot_is_empty` |
| SRS_Fbl_00003 | 头部检查在任何字节被哈希之前完成：魔数 `CHASIMG`、格式版本 1、头长度 64、镜像长度在头长与槽大小之间且为 8 的倍数；不满足时分别报告 `FBL_VERIFY_NO_HEADER` 或 `FBL_VERIFY_BAD_LENGTH`，槽的前 16 字节全为 0xFF 时报告 `FBL_VERIFY_EMPTY_SLOT` | `length_outside_the_slot_is_rejected`、`erased_slot_is_empty` |
| SRS_Fbl_00004 | 完整性与防回滚：头部的完整标志未置位报告 `FBL_VERIFY_INCOMPLETE`；头部的安全版本低于配置回调给出的最小版本报告 `FBL_VERIFY_ROLLBACK`；安全版本是签名覆盖的一部分，改动它使验签失败（`FBL_VERIFY_SIGNATURE_REJECTED`） | `incomplete_image_is_rejected`、`changed_header_field_is_rejected` |
| SRS_Fbl_00005 | `Fbl_StartApplication` 只在槽的最近一次验证成功后调用配置的启动回调，其他状态返回 `FBL_E_NOT_VERIFIED`；验证失败的镜像不能启动 | `valid_image_is_verified_and_started`、`second_slot_starts_when_the_first_is_damaged` |
| SRS_Fbl_00006 | `Fbl_Prog_Init` 绑定配置（目标槽存在、擦除块非零）；`Fbl_Prog_RequestDownload` 只接受落在目标槽内、从擦除块开始的范围，经 `Fls_Erase` 擦除后打开下载；`Fbl_Prog_TransferData` 只写“已写字节之后”的地址且不超宣布长度；`Fbl_Prog_RequestTransferExit` 要求宣布的字节全部写完；无下载回 0x24，范围错回 0x31，`Fls` 失败回 0x72 | `prog_init_rejects_unusable_configurations`、`download_stays_inside_the_target_slot`、`download_erases_writes_and_exits_completely` |
| SRS_Fbl_00007 | 编程依赖检查例程 0xFF01：只接受启动且无选项，结果由项目回调决定，不通过回 0x22；停止、请求结果、未知例程回 0x31，带选项回 0x13 | `routines_reject_what_they_do_not_do` |
| SRS_Fbl_00008 | 存储检查例程 0xFF02：对目标槽运行 `Fbl_VerifyImage`，应答 1 字节结果（0 为通过，否则为 `Fbl_VerifyResultType`）；通过后读取镜像的安全版本并经项目回调持久化为防回滚计数，之后的验签按新计数拒绝旧镜像；计数提交失败回 0x72 | `memory_check_verifies_the_download_and_raises_the_counter`、`memory_check_reports_a_damaged_download` |
| SRS_CanTp_00001 | 栈按 ISO 15765-2 提供单帧和多帧的发送与接收，支持标准和扩展寻址 | `test_cantp.c` |
| SRS_CanTp_00002 | 发送：`CanTp_Transmit` 按长度发出单帧或首帧，首帧之后按接收方的流控帧（块大小、STmin）发送连续帧，每帧都等待 CAN 接口的确认 | `multi_frame_transmission_respects_block_size_and_stmin` |
| SRS_CanTp_00003 | 接收：首帧到达时向上层申请缓冲区，申请不到时回复 OVFL 并丢弃；缓冲区分块消费，每块结束发 CTS 流控帧 | `multi_frame_reception_sends_flow_control_per_block`、`upper_layer_overflow_answers_with_flow_control_overflow` |
| SRS_CanTp_00004 | 功能寻址的 N-SDU 只接收单帧，多帧首帧被忽略 | `functional_first_frame_is_ignored`、`functional_single_frame_is_delivered` |
| SRS_CanTp_00005 | 定时：发送侧监视 N_As（帧确认）和 N_Bs（等待流控），接收侧监视 N_Cr（等待连续帧）；任一超时都向上层报告 E_NOT_OK | `nbs_timeout_aborts_transmission`、`ncr_timeout_aborts_reception` |
| SRS_CanTp_00006 | 序列号错误的连续帧使接收失败并回复 OVFL；接收方连续发 WAIT 超过配置次数时发送失败 | `wrong_sequence_number_aborts_reception_with_overflow`、`flow_control_wait_twice_then_overflow_aborts_transmission` |
| SRS_CanTp_00007 | 接收过程中可通过 `CanTp_ChangeParameter` 修改下一个流控帧的块大小和 STmin；可用 `CanTp_CancelTransmitRequest`、`CanTp_CancelReceiveRequest` 取消进行中的传输 | `change_parameter_applies_to_next_flow_control_frame`、`cancel_transmit_stops_without_confirmation` |
| SRS_Bridge_00001 | 片间链路：MCU 与 SoC 之间按统一的信封传输整条 SOME/IP 报文和原始数据块，信封为 20 字节头 + 负载 + CRC32；头部的起点固定为 `B5 5A C3 3C`，版本 1，标志位（E2E 尾部、原始数据），通道（服务号或原始数据通道号），负载长度，序号和时间戳；CRC32 为 IEEE 802.3 变体，覆盖版本到负载末尾，大端存放。两端的信封与 `Bridge_Types.h`、`Bridge.h` 一致 | `transmit_builds_the_documented_frame` |
| SRS_Bridge_00002 | 模块以 `Bridge_Init` 绑定配置：写回调、轮询读回调（可空）、时间回调（可空）、上层接收回调和静态路由表；配置不合法（写回调或接收回调为空、路由数与路由表不符）报告 `BRIDGE_E_CONFIG` 并保持未初始化 | `development_errors_are_reported` |
| SRS_Bridge_00003 | 生命周期：`Bridge_Init` 置零计数器、序号从 0 起、接收器进入寻找起点状态，重复初始化报告 `BRIDGE_E_REINIT`；`Bridge_DeInit` 解除配置 | `development_errors_are_reported` |
| SRS_Bridge_00004 | 发送：`Bridge_Transmit` 只接受路由表中的通道，长度 1..`BRIDGE_PAYLOAD_MAX`，否则分别报告 `BRIDGE_E_PARAM_SERVICE`、`BRIDGE_E_PARAM_LENGTH`；帧的序号逐帧加一并在 0xFFFF 回绕，时间戳取时间回调（无则 0）；传输写回调拒绝时返回 `E_NOT_OK` 且不计入已发帧数 | `transmit_builds_the_documented_frame`、`sequence_grows_with_every_frame` |
| SRS_Bridge_00005 | 路由：路由表的每一项是通道号和方向（对端提供 / 本端提供）；发送时通道必须在表中，接收时不在表中的帧计入 `FramesRejected` 且不交给上层 | `unrouted_channel_is_refused_on_both_sides` |
| SRS_Bridge_00006 | 接收：`Bridge_Receive` 把传输送来的字节放入接收环（可一次一帧、也可逐字节），从环头解析；帧前的非起点字节跳过；`Bridge_MainFunction` 轮询读回调直到无数据 | `receive_delivers_one_frame_whole_and_byte_by_byte`、`noise_before_a_frame_is_skipped`、`polled_transport_feeds_the_receiver` |
| SRS_Bridge_00007 | 校验：版本、标志位、负载长度不合法或 CRC32 不符的帧计入 `FramesCorrupted`，解析器从该帧起点之后一个字节继续寻找，紧随其后的合法帧仍被接收 | `malformed_header_is_counted`、`corrupted_crc_costs_one_byte_and_the_next_frame_is_found` |
| SRS_Bridge_00008 | 序号：接收方记录期望的下一个序号，序号不连续的帧计入 `FramesOutOfSequence` 但照常交付；序号在 0xFFFF 回绕 | `out_of_sequence_frames_are_counted_not_dropped` |
| SRS_Bridge_00009 | E2E：`Bridge_SetProtection` 安装一对保护/校验钩子（成对，否则报告 `BRIDGE_E_PARAM_POINTER`）；发送时钩子把尾部追加到负载之后并置 E2E 标志，接收时校验失败的帧计入 `FramesUnprotected` 且不交付 | `protection_appends_and_checks_a_trailer` |
| SRS_Bridge_00010 | 统计与异常：`Bridge_GetStatistics` 返回已发、已收、损坏、乱序、溢出字节、被拒通道、保护失败七类计数；接收环放不下的字节计入 `BytesOverflown` 并丢弃环内不完整的内容 | `full_receive_buffer_drops_what_it_holds` |"))
| SRS_Os_00001 | 配置：任务表（函数体、优先级、WCET 节拍数、最大待执行数）和调度表（长度、按节拍升序的到期点）由 casting 生成；到期点的节拍在 1 到表长之间且严格递增，任务号在任务表内 | `init_rejects_a_broken_configuration` |
| SRS_Os_00002 | 初始化：`Os_Init` 校验配置，任一项不成立（空指针、无任务体、最大待执行数为零、表长为零、到期点为空、节拍越界或未排序、任务号越界）返回 E_NOT_OK 并报告 `OS_E_PARAM_CONFIG`；通过后计数器为零、所有表 STOPPED、无待执行激活；`Os_DeInit` 后所有服务返回 E_NOT_OK，中断和主函数不做任何事 | `init_rejects_a_broken_configuration`、`development_errors_are_reported` |
| SRS_Os_00003 | 计数器：`Os_IncrementCounter` 每次使计数器加一；`Os_GetCounterValue` 读出计数器 | `counter_and_timing_reads` |
| SRS_Os_00004 | 激活：`Os_ActivateTask` 和到期点都使任务的待执行数加一，第一次从零起记下激活时的计数器值；待执行数已达上限的激活丢失并计入 `LostActivations`，同时报告一次 `OS_TIMING_LOST` | `activations_beyond_the_maximum_are_lost` |
| SRS_Os_00005 | 到期点：运行中的表每经过一个节拍，与该节拍相等的到期点激活各自的任务；表走到长度时计一个周期并回到节拍零 | `expiry_points_activate_their_tasks`、`table_repeats_after_its_duration` |
| SRS_Os_00006 | 表切换：`Os_NextScheduleTable` 把当前表置为 WAITING、下一张表置为 NEXT；当前表走完本周期后变为 STOPPED、下一张表从节拍零开始；同一张表或未运行/未停止的表返回 E_NOT_OK | `next_table_takes_over_at_the_end_of_the_cycle`、`stop_and_status_services` |
| SRS_Os_00007 | 执行顺序：`Os_MainFunction` 执行所有待执行的激活，优先级高者先执行，同一任务按到达顺序，每个激活执行一次 | `pending_tasks_run_by_priority` |
| SRS_Os_00008 | 时序监控：每次执行用计数器量出占用节拍，超过任务的 WCET（为 0 不检查）计一次超时并报告 `OS_TIMING_OVERRUN`；激活到开始执行的延迟超过配置限值计一次迟到并报告 `OS_TIMING_LATE`；`Os_GetTaskTiming` 读出执行数、最长占用、超时、迟到、丢失五项计数 | `overrun_and_late_runs_are_reported`、`counter_and_timing_reads` |
| SRS_Os_00009 | 启动：`Os_StartScheduleTable` 从下一节拍起开始；`Os_StartScheduleTableSync` 等计数器到达给定的绝对节拍才开始；表已运行（含 WAITING/NEXT）时返回 E_NOT_OK | `sync_start_waits_for_the_start_tick`、`stop_and_status_services` |
| SRS_Os_00010 | 停止与状态：`Os_StopScheduleTable` 把表置为 STOPPED，若它在等待下一张表，下一张表一并置为 STOPPED；`Os_GetScheduleTableStatus` 返回 STOPPED/RUNNING/WAITING/NEXT | `stop_and_status_services` |
| SRS_Os_00011 | 开发错误：未初始化报告 `OS_E_UNINIT`，空指针报告 `OS_E_PARAM_POINTER`，任务号或表号越界报告 `OS_E_PARAM_TASK`/`OS_E_PARAM_TABLE`，状态不允许报告 `OS_E_STATE`，均返回 E_NOT_OK | `development_errors_are_reported` |
| SRS_StbM_00001 | 时间基：一个时间基由计数器号、标称增量（纳秒/计数）、初始时间、同步偏差限值、速率校正上限、同步超时节拍、评分和通知回调配置；时间 = 基准时间 + (当前计数 − 基准计数) × 标称增量；计数器端口由项目实现 | `init_starts_every_time_base_at_its_initial_time` |
| SRS_StbM_00002 | 初始化：`StbM_Init` 检查配置（标识等于下标、增量不为零、初始纳秒小于一秒、全局时间基的速率校正上限为正、时间基数不超过 `STBM_TIME_BASE_MAX` 且表指针非空），不合法报告 `STBM_E_INIT_FAILED` 并保持未初始化；初始化把每个时间基绑定到当前计数、清零偏移与速率校正、全局时间基置为 `STBM_NEVER_SYNC` | `init_rejects_inconsistent_configurations`、`first_synchronisation_jumps_and_reports_sync` |
| SRS_StbM_00003 | 读时间：`StbM_GetCurrentTime` 返回时间基的当前时间与最后一次同步的用户数据（没有同步时为 0），本地时间基加上偏移；`StbM_GetCurrentTimeRaw` 返回不带偏移的时间 | `init_starts_every_time_base_at_its_initial_time`、`local_time_base_adds_its_offset` |
| SRS_StbM_00004 | 差异：`StbM_GetCurrentTimeDiff` 返回两个时间值之差（有符号 64 位纳秒，先减后算），不依赖时间基 | `difference_and_rating_services` |
| SRS_StbM_00005 | 同步：`StbM_BusSetGlobalTime` 只接受全局时间基；未同步过或偏差大于 `StbMSyncDeviationInNs` 时跳变（基准重新绑定、速率校正清零、状态置为 `STBM_SYNC` 并通知），否则按偏差 / 自上次同步起的计数时间算速率校正（ppm），钳位到 `StbMRateCorrectionMax`，不跳变也不通知 | `first_synchronisation_jumps_and_reports_sync`、`small_deviation_becomes_a_rate_correction`、`large_deviation_jumps_the_time`、`only_global_time_bases_are_synchronised` |
| SRS_StbM_00006 | 超时：每次同步装载超时（调用方给 0 时用配置值），`StbM_MainFunction` 每节拍减一，到零把全局时间基置为 `STBM_NEVER_SYNC`、速率校正清零并通知；未同步时不重复通知 | `sync_timeout_clears_the_state_and_notifies` |
| SRS_StbM_00007 | 偏移：`StbM_SetOffset`/`StbM_GetOffset` 只作用于本地时间基，其他类型返回 E_NOT_OK | `local_time_base_adds_its_offset` |
| SRS_StbM_00008 | 评分与状态：`StbM_GetTimeBaseRating` 返回配置的评分；`StbM_GetTimeBaseStatus` 返回同步状态（纯时间基恒为 `STBM_NEVER_SYNC`）与评分 | `difference_and_rating_services`、`first_synchronisation_jumps_and_reports_sync` |
| SRS_StbM_00010 | 计数器端口：`StbM_CountGet` 读当前计数，`StbM_CountSetRateCorrection` 设置以 ppm 表示的速率校正，`StbM_CountGetRateCorrection` 读回；计数器号越界或空指针返回 E_NOT_OK；端口由项目的计数器驱动实现，速率校正在计数器上叠加于标称增量 | `small_deviation_becomes_a_rate_correction`、`large_deviation_jumps_the_time` |
| SRS_CanNm_00001 | 通道与报文：每个通道配置 CAN 接口的发送/接收 PDU 标识、本节点标识、用户数据长度（0～6）、NM 超时、重复报文时间、等待总线休眠时间、报文周期、立即报文个数与周期和三个通知；NM 报文 = CBV（1 字节）+ 源节点标识（1 字节）+ 用户数据，经 `PduR` 由 `CanIf` 收发 | `init_leaves_the_channel_asleep`、`user_data_and_node_identifiers_travel_with_the_pdus` |
| SRS_CanNm_00002 | 初始化：`CanNm_Init` 检查配置（标识等于下标、用户数据长度不超过 6、四个定时器不为零、有立即报文时立即周期不为零、通道数非零且不超过上限），不合法报告 `CANNM_E_INIT_FAILED` 并保持未初始化；初始化把每个通道置为 BUS_SLEEP、通信模式总线休眠 | `init_rejects_inconsistent_configurations`、`init_leaves_the_channel_asleep` |
| SRS_CanNm_00003 | 唤醒：`CanNm_NetworkRequest` 与 `CanNm_PassiveStartUp` 在 BUS_SLEEP/WAIT_BUS_SLEEP 进入 REPEAT_MESSAGE，通知网络启动；`NetworkRequest` 先发配置个数的立即 NM 报文，`PassiveStartUp` 等到第一个报文周期；在 REPEAT_MESSAGE/NETWORK_MESSAGE 中再请求只保持请求标志 | `network_request_announces_itself_at_once`、`passive_start_up_waits_for_the_first_cycle`、`network_request_wakes_a_released_node_again` |
| SRS_CanNm_00004 | 释放：`CanNm_NetworkRelease` 清请求标志，节点停止发送 NM 报文，留在当前状态监听，直到 NM 超时到期 | `release_waits_for_the_others_then_sleeps` |
| SRS_CanNm_00005 | 状态机：REPEAT_MESSAGE 持续 `CanNmRepeatMessageTime` 后进入 NETWORK_MESSAGE 并通知网络模式；重复报文期间 CBV 带重复报文请求位；`CanNm_RepeatMessageRequest` 或收到带请求位的报文回到/延长 REPEAT_MESSAGE；WAIT_BUS_SLEEP 持续 `CanNmWaitBusSleepTime` 后进入 BUS_SLEEP，通信模式总线休眠并通知总线休眠；被请求的节点不会因 NM 超时而休眠 | `repeat_message_hands_over_to_network_message`、`repeat_message_request_is_answered`、`a_requested_node_keeps_the_bus_awake`、`received_frames_in_wait_bus_sleep_keep_the_bus_awake` |
| SRS_CanNm_00006 | NM 超时：收到 NM 报文或自己的 NM 报文被确认时重启 `CanNmTimeoutTime`；到期时 `CanNm_MainFunction` 报告 `CANNM_E_NETWORK_TIMEOUT` 并进入 WAIT_BUS_SLEEP；WAIT_BUS_SLEEP 中收到 NM 报文重启等待时间，被请求的节点则回到 REPEAT_MESSAGE | `release_waits_for_the_others_then_sleeps`、`received_frames_in_wait_bus_sleep_keep_the_bus_awake` |
| SRS_CanNm_00007 | 接收：`CanNm_RxIndication` 按接收 PDU 标识找通道，记录源节点标识和用户数据；报文短于配置长度报告 `CANNM_E_INVALID_PDU`，标识不在配置内报告 `CANNM_E_PARAM_CHANNEL`；BUS_SLEEP 中收到报告 `CANNM_E_NET_START_IND`，状态不变 | `user_data_and_node_identifiers_travel_with_the_pdus`、`invalid_pdus_and_identifiers_are_reported`、`frame_while_asleep_is_reported` |
| SRS_CanNm_00008 | 状态读取：`CanNm_GetState` 返回通道的状态与通信模式 | `init_leaves_the_channel_asleep`、`services_report_their_development_errors` |
| SRS_CanNm_00009 | 用户数据与节点标识：`CanNm_SetUserData` 设置随后发出的用户数据，`CanNm_GetUserData` 读最近收到的；`CanNm_GetNodeIdentifier`/`CanNm_GetLocalNodeIdentifier` 读最近收到的与本节点的源节点标识 | `user_data_and_node_identifiers_travel_with_the_pdus` |
| SRS_CanNm_00010 | 拷贝服务：`CanNm_GetPduData` 读当前 NM 报文（含当时状态对应的 CBV）；`CanNm_Transmit` 把 NM 报文拷进路由给的缓冲区，缓冲区更长时长度改为配置长度，更短时只拷能放下的字节 | `user_data_and_node_identifiers_travel_with_the_pdus`、`transmit_copies_the_pdu_into_the_router_buffer` |
| SRS_WdgM_00001 | 被监控实体：每个 SE 配置标识、存活监控开关、每个参考周期期望的存活指示数、最小/最大余量、参考周期（节拍）和检查点个数；任务用 `WdgM_CheckpointReached(seId, checkpointId)` 报告存活 | `an_alive_entity_keeps_the_state_ok`、`checkpoint_and_deadline_errors_are_reported` |
| SRS_WdgM_00002 | 存活监控：每个参考周期统计指示数，落在 [期望 − 最小余量, 期望 + 最大余量] 之外为 INCORRECT，之内为 CORRECT；关闭存活监控的 SE 永远 CORRECT | `too_few_checkpoints_fail_the_entity_and_expire_the_deadline`、`too_many_checkpoints_fail_the_entity`、`an_alive_entity_keeps_the_state_ok` |
| SRS_WdgM_00003 | 全局状态与截止时间：全部 CORRECT → OK 且截止时间恢复初值；任一 INCORRECT → FAILED 且截止时间减去该 SE 的参考周期；截止时间每节拍减一，降到零 → EXPIRED，调用 `WdgMExpiredNotification` 并停止触发；正确周期恢复 OK 与初值 | `too_few_checkpoints_fail_the_entity_and_expire_the_deadline`、`too_many_checkpoints_fail_the_entity` |
| SRS_WdgM_00004 | 触发：RESET 模式下 `WdgM_MainFunction` 每节拍触发看门狗（端口 `WdgM_WdgTrigger`），状态为 EXPIRED 或模式为 OFF 时不触发 | `an_alive_entity_keeps_the_state_ok`、`off_mode_stops_the_trigger`、`too_few_checkpoints_fail_the_entity_and_expire_the_deadline` |
| SRS_WdgM_00005 | 模式：RESET 正常监控；SUSPEND 只触发不监控（检查点被接受但不计数）；OFF 不触发不监控；切换到 RESET/SUSPEND 时监控重新开始；`WdgM_SetMode` 经端口 `WdgM_WdgSetMode` 设置，端口拒绝时保持原模式并返回 E_NOT_OK；`WdgM_GetMode` 读回 | `suspend_mode_triggers_without_supervision`、`off_mode_stops_the_trigger`、`mode_errors_are_reported` |
| SRS_WdgM_00006 | 显式确认：`WdgM_UpdateDeadline(seId)` 把截止时间恢复为初值，只接受关闭存活监控的 SE | `update_deadline_confirms_an_entity_without_alive_supervision`、`checkpoint_and_deadline_errors_are_reported` |
| SRS_WdgM_00007 | 初始化与去初始化：`WdgM_Init` 检查配置（标识等于下标、参考周期与检查点数不为零、最小余量不超过期望且不超过最大余量、截止时间初值不为零、实体数非零且不超过上限、初始模式在枚举内），不合法报告 `WDGM_E_INIT_FAILED` 并保持未初始化；初始化设置初始模式、全局状态 OK、截止时间初值；`WdgM_DeInit` 把看门狗切到 OFF | `init_rejects_inconsistent_configurations`、`init_sets_the_initial_mode_and_starts_the_supervision`、`deinit_switches_the_watchdog_off` |
| SRS_WdgM_00008 | 开发错误：未初始化报告 `WDGM_E_UNINIT`，SE 号越界报告 `WDGM_E_PARAM_SE`，检查点号越界报告 `WDGM_E_PARAM_CHECKPOINT`，空指针报告 `WDGM_E_PARAM_POINTER`，模式非法报告 `WDGM_E_PARAM_MODE`，重复设置报告 `WDGM_E_MODE_ALREADY_SET`，均返回 E_NOT_OK；`WdgM_GetGlobalState` 返回 OK/FAILED/EXPIRED | `services_before_init_report_uninit`、`mode_errors_are_reported`、`checkpoint_and_deadline_errors_are_reported` |
| SRS_FiM_00001 | 功能与链接：每个功能配置标识和若干条到 Dem 事件的链接，每条链接带抑制掩码（事件状态位）；`FiM_MainFunction` 逐功能读链接事件的 `Dem_GetEventStatus`，任一状态位与掩码有交集则功能 INHIBITED，否则 RELEASED | `a_failed_event_inhibits_its_function_and_notifies_once`、`only_the_configured_status_bits_inhibit` |
| SRS_FiM_00002 | 掩码语义：抑制掩码是 `Dem_Types.h` 的事件状态位，只有与掩码有交集的状态位才抑制 | `only_the_configured_status_bits_inhibit` |
| SRS_FiM_00003 | 安全侧：读不到事件状态（Dem 未初始化或事件无效）时功能 INHIBITED 并报告 `FIM_E_EVENT_STATUS` | `an_unreadable_event_status_inhibits_every_function` |
| SRS_FiM_00004 | 通知：功能状态变化时调用配置的 `FiMNotification(functionId, state)`（可为 NULL），状态不变不通知 | `a_failed_event_inhibits_its_function_and_notifies_once` |
| SRS_FiM_00005 | 状态读取：`FiM_GetFunctionInhibitionStatus` 返回主函数最近一次评估的状态；初始化后各功能为 RELEASED 直到第一次主函数 | `init_releases_every_function`、`the_read_service_checks_its_parameters` |
| SRS_FiM_00006 | 初始化与去初始化：`FiM_Init` 要求 Dem 已初始化并验证每条链接的事件存在，检查标识等于下标、事件数不为零、事件表非空、掩码不为零、功能数非零且不超过上限，不合法报告 `FIM_E_INIT_FAILED` 并保持未初始化；`FiM_DeInit` 后各服务报告 `FIM_E_UNINIT` | `init_rejects_inconsistent_configurations`、`deinit_reports_uninit_and_a_new_init_starts_released` |
| SRS_FiM_00007 | 开发错误：未初始化报告 `FIM_E_UNINIT`，空指针报告 `FIM_E_PARAM_POINTER`，功能号越界报告 `FIM_E_PARAM_FID`，均返回 E_NOT_OK | `services_before_init_report_uninit`、`the_read_service_checks_its_parameters` |
| SRS_EthTSyn_00001 | 时间域：每个时间域配置以太网控制器（等于下标）、PTP 域号、本节点时钟标识与端口号、`StbM` 全局时间基、同步超时（节拍）、Pdelay 间隔与超时（节拍，间隔 0 不测量）；PTP 报文经 `EthIf` 按 EtherType 0x88F7 分发到 `EthTSyn_RxIndication`，Pdelay_Req 由 `EthIf_Transmit` 发出 | `init_rejects_inconsistent_configurations`、`foreign_domains_and_other_masters_are_ignored` |
| SRS_EthTSyn_00002 | 同步：一步 Sync 取报文原点时间；两步 Sync 记下修正字段、序号与源端口标识，由序号与源一致的 Follow_Up 提供精确原点时间，不一致的 Follow_Up 丢弃且作废所记 Sync；同步时间 = 原点 + Sync 修正 + Follow_Up 修正 + 链路延迟，经 `StbM_BusSetGlobalTime` 交给时间基（序号作用户数据），状态 WAIT_FOR_SYNC → SYNC | `a_two_step_sync_synchronizes_the_time_base`、`foreign_domains_and_other_masters_are_ignored` |
| SRS_EthTSyn_00003 | 链路延迟：主函数按间隔发 Pdelay_Req，发送时间 t1 取自发送时间戳端口（取不到报告 `ETHTSYN_E_TIMESTAMP` 并不等应答）；Pdelay_Resp 带对端接收时间 t2 与请求方端口标识，本端接收时间 t4 取自接收时间戳端口；Pdelay_Resp_Follow_Up 带对端发送时间 t3；延迟 = ((t2 − t1) + (t3 − t4)) / 2；端口标识不是本节点的不计 | `the_link_delay_is_measured_and_added_to_the_sync`、`a_response_for_another_node_is_ignored` |
| SRS_EthTSyn_00004 | 超时：等待应答超过配置节拍数则放弃本次测量并沿用上一次的延迟，迟到的应答被忽略 | `a_pdelay_timeout_keeps_the_last_delay_and_ignores_late_answers` |
| SRS_EthTSyn_00005 | 过滤：PTP 域号不是本域、次版本不是 0 的报文忽略 | `foreign_domains_and_other_masters_are_ignored` |
| SRS_EthTSyn_00006 | 初始化：要求 EthIf 与 StbM 已初始化；检查控制器号等于下标、时间基存在、测量间隔非零时超时非零、时间域数非零且不超过上限，不合法报告 `ETHTSYN_E_INIT_FAILED` 并保持未初始化；`EthTSyn_DeInit` 后报告 `ETHTSYN_E_UNINIT`；`EthTSyn_GetState` 读时间域状态 | `init_rejects_inconsistent_configurations`、`deinit_reports_uninit` |
| SRS_EthTSyn_00007 | 开发错误：未初始化 `ETHTSYN_E_UNINIT`，无时间域的控制器 `ETHTSYN_E_PARAM_CTRL`，空指针 `ETHTSYN_E_PARAM_POINTER`，帧短于报文或 EtherType 不符 `ETHTSYN_E_INVALID_PDU`，发送失败 `ETHTSYN_E_TX_FAILED`，时间戳端口无结果 `ETHTSYN_E_TIMESTAMP` | `services_before_init_report_uninit`、`invalid_frames_and_parameters_are_reported`、`a_missing_timestamp_is_reported` |


| SRS_StbM_00009 | 开发错误：未初始化报告 `STBM_E_UNINIT`，时间基号越界或类型不符报告 `STBM_E_PARAM`，空指针报告 `STBM_E_PARAM_POINTER`，均返回 E_NOT_OK | `services_report_their_development_errors`、`services_before_init_report_uninit` |
