# Changelog

本文件记录版本级的变更，格式参照 Keep a Changelog。

## [Unreleased]

### Added

- 仓库基础：专有许可、编码与注释规范、注释规范自动检查、CI（gcc 和 clang 两种编译器编译并运行单元测试）。
- `Std_Types`：平台无关的整型、布尔类型和返回值类型。
- `MemMap`：内存段宏的默认（空）映射。
- `Crc`：CRC-8（SAE J1850）、CRC-16（CCITT-FALSE）、CRC-32（BZIP2），支持分段计算。
- `Det`：开发错误记录，保存最近一次错误。
