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
