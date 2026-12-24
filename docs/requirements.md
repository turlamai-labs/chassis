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
| SRS_CanTp_00001 | 栈按 ISO 15765-2 提供单帧和多帧的发送与接收，支持标准和扩展寻址 | `test_cantp.c` |
| SRS_CanTp_00002 | 发送：`CanTp_Transmit` 按长度发出单帧或首帧，首帧之后按接收方的流控帧（块大小、STmin）发送连续帧，每帧都等待 CAN 接口的确认 | `multi_frame_transmission_respects_block_size_and_stmin` |
| SRS_CanTp_00003 | 接收：首帧到达时向上层申请缓冲区，申请不到时回复 OVFL 并丢弃；缓冲区分块消费，每块结束发 CTS 流控帧 | `multi_frame_reception_sends_flow_control_per_block`、`upper_layer_overflow_answers_with_flow_control_overflow` |
| SRS_CanTp_00004 | 功能寻址的 N-SDU 只接收单帧，多帧首帧被忽略 | `functional_first_frame_is_ignored`、`functional_single_frame_is_delivered` |
| SRS_CanTp_00005 | 定时：发送侧监视 N_As（帧确认）和 N_Bs（等待流控），接收侧监视 N_Cr（等待连续帧）；任一超时都向上层报告 E_NOT_OK | `nbs_timeout_aborts_transmission`、`ncr_timeout_aborts_reception` |
| SRS_CanTp_00006 | 序列号错误的连续帧使接收失败并回复 OVFL；接收方连续发 WAIT 超过配置次数时发送失败 | `wrong_sequence_number_aborts_reception_with_overflow`、`flow_control_wait_twice_then_overflow_aborts_transmission` |
| SRS_CanTp_00007 | 接收过程中可通过 `CanTp_ChangeParameter` 修改下一个流控帧的块大小和 STmin；可用 `CanTp_CancelTransmitRequest`、`CanTp_CancelReceiveRequest` 取消进行中的传输 | `change_parameter_applies_to_next_flow_control_frame`、`cancel_transmit_stops_without_confirmation` |
| SRS_CanTp_00008 | 模块按 `CANTP_DEV_ERROR_DETECT` 报告开发错误：未初始化、标识符无效、空指针 | `invalid_identifier_reports_development_error`、`service_before_init_reports_uninit` |
