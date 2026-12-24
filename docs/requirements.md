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
| SRS_CanTp_00001 | 栈按 ISO 15765-2 提供单帧和多帧的发送与接收，支持标准和扩展寻址 | `test_cantp.c` |
| SRS_CanTp_00002 | 发送：`CanTp_Transmit` 按长度发出单帧或首帧，首帧之后按接收方的流控帧（块大小、STmin）发送连续帧，每帧都等待 CAN 接口的确认 | `multi_frame_transmission_respects_block_size_and_stmin` |
| SRS_CanTp_00003 | 接收：首帧到达时向上层申请缓冲区，申请不到时回复 OVFL 并丢弃；缓冲区分块消费，每块结束发 CTS 流控帧 | `multi_frame_reception_sends_flow_control_per_block`、`upper_layer_overflow_answers_with_flow_control_overflow` |
| SRS_CanTp_00004 | 功能寻址的 N-SDU 只接收单帧，多帧首帧被忽略 | `functional_first_frame_is_ignored`、`functional_single_frame_is_delivered` |
| SRS_CanTp_00005 | 定时：发送侧监视 N_As（帧确认）和 N_Bs（等待流控），接收侧监视 N_Cr（等待连续帧）；任一超时都向上层报告 E_NOT_OK | `nbs_timeout_aborts_transmission`、`ncr_timeout_aborts_reception` |
| SRS_CanTp_00006 | 序列号错误的连续帧使接收失败并回复 OVFL；接收方连续发 WAIT 超过配置次数时发送失败 | `wrong_sequence_number_aborts_reception_with_overflow`、`flow_control_wait_twice_then_overflow_aborts_transmission` |
| SRS_CanTp_00007 | 接收过程中可通过 `CanTp_ChangeParameter` 修改下一个流控帧的块大小和 STmin；可用 `CanTp_CancelTransmitRequest`、`CanTp_CancelReceiveRequest` 取消进行中的传输 | `change_parameter_applies_to_next_flow_control_frame`、`cancel_transmit_stops_without_confirmation` |
| SRS_CanTp_00008 | 模块按 `CANTP_DEV_ERROR_DETECT` 报告开发错误：未初始化、标识符无效、空指针 | `invalid_identifier_reports_development_error`、`service_before_init_reports_uninit` |
